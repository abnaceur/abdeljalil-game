"""Install Epic's official installed Linux build without sudo or a launcher.

Download the Linux editor from https://www.unrealengine.com/linux in your own
signed-in browser. No account data is read or stored by this installer.
"""
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import stat
import sys
import tempfile
import zipfile

EDITOR='Engine/Binaries/Linux/UnrealEditor'
BUILD='Engine/Build/BatchFiles/Linux/Build.sh'
VERSION='Engine/Build/Build.version'
GIB=1024**3
RESERVE=9*GIB

def find_zip():
    folder=Path.home()/'Downloads'
    if not folder.is_dir():return None
    choices=[p for p in folder.iterdir() if p.is_file() and p.suffix.lower()=='.zip'
             and ('unreal' in p.stem.lower() or p.stem.lower().startswith(('ue_5','ue5','linux_ue')))]
    choices.sort(key=lambda p:('5.6' in p.name,p.stat().st_mtime),reverse=True)
    for p in choices:
        try:
            with zipfile.ZipFile(p) as archive:
                if any(item.filename.endswith(EDITOR) for item in archive.infolist()):return p
        except (OSError,zipfile.BadZipFile):
            continue
    return None

def relative(name,base):
    if not name.startswith(base):return None
    name=name[len(base):]
    if not name:return None
    path=PurePosixPath(name)
    if not path.parts or path.is_absolute() or '..' in path.parts or '\\' in name:
        raise ValueError('Unsafe path inside engine archive: '+name)
    return path

def install_linux(archive_path=None,directory=None,with_symbols=False):
    if sys.platform!='linux':raise RuntimeError('This installer requires Linux. On Windows use the Epic Games Launcher.')
    path=Path(archive_path).expanduser().resolve() if archive_path else find_zip()
    if path is None:
        raise RuntimeError("I couldn't find a finished Linux Unreal Engine ZIP in ~/Downloads. "
                           "Download the Linux 5.6.1 build from https://www.unrealengine.com/linux "
                           "in your own Epic account, then rerun ./Unreal.sh install or pass --zip PATH.")
    print('Checking',path,flush=True)
    try:
        with zipfile.ZipFile(path) as archive:
            entries=[x.filename for x in archive.infolist() if x.filename==EDITOR or x.filename.endswith('/'+EDITOR)]
            if len(entries)!=1:raise ValueError('Expected exactly one Linux editor in the archive')
            base=entries[0][:-len(EDITOR)]
            relative(base+EDITOR,'')
            version=json.loads(archive.read(base+VERSION).decode('utf-8-sig'))
            if version['MajorVersion']!=5:raise ValueError('Unreal Engine 5 is required')
            release=f"5.{int(version['MinorVersion'])}.{int(version.get('PatchVersion',0))}"
            if archive.getinfo(base+BUILD).is_dir():raise ValueError('Missing engine build script')
            dest=(Path(directory).expanduser() if directory else Path.home()/'.local/opt'/('UE_'+release)).absolute()
            if dest.exists() or dest.is_symlink():raise FileExistsError('Refusing to replace '+str(dest)+'. Pass a new --install-to directory.')
            dest.parent.mkdir(parents=True,exist_ok=True)
            total=0
            selected=[]
            for entry in archive.infolist():
                rel=relative(entry.filename,base)
                if not rel:continue
                if not with_symbols and rel.suffix.lower() in ('.debug','.pdb'):continue
                selected.append((entry,rel))
                total+=entry.file_size+4096
            free=shutil.disk_usage(dest.parent).free
            print(f'UE {release} • {len(selected):,} entries • {total/GIB:.1f} GiB estimated • {free/GIB:.1f} GiB available',flush=True)
            if free<total+RESERVE:raise OSError(f'Need {(total+RESERVE-free)/GIB:.1f} more GiB, including room for the project and shader cache.')
            with tempfile.TemporaryDirectory(prefix='.unpacking-ue-',dir=dest.parent) as temp:
                target=Path(temp)/'engine'
                target.mkdir()
                links=[]
                count=0
                reported=0
                for entry,rel in selected:
                    out=target/rel
                    mode=entry.external_attr>>16
                    if entry.is_dir():
                        out.mkdir(parents=True,exist_ok=True)
                        continue
                    out.parent.mkdir(parents=True,exist_ok=True)
                    if stat.S_ISLNK(mode):
                        if entry.file_size>4096:raise ValueError('Invalid symbolic link')
                        link=archive.read(entry).decode()
                        if not link or os.path.isabs(link):raise ValueError('Invalid symlink at '+str(rel))
                        links.append((out,link))
                    else:
                        with archive.open(entry) as src,out.open('xb') as result:
                            header=src.read(16)
                            result.write(header)
                            shutil.copyfileobj(src,result,1024*1024)
                        if mode&0o111 or rel.suffix=='.sh' or header.startswith((b'#!',b'\x7fELF')):
                            out.chmod(0o755)
                    count+=entry.file_size+4096
                    if count-reported>=GIB:
                        print(f'Installed {count/GIB:.1f} / {total/GIB:.1f} GiB',flush=True)
                        reported=count
                # Install links last. No writes can traverse an archive symlink.
                for out,link in links:out.symlink_to(link)
                for out,_ in links:
                    if not out.resolve().is_relative_to(target.resolve()):
                        raise ValueError('A symbolic link escapes the engine directory: '+str(out))
                if not (target/EDITOR).is_file() or not (target/BUILD).is_file():
                    raise ValueError('Incomplete editor archive')
                if dest.exists() or dest.is_symlink():raise FileExistsError('Installation destination is no longer empty')
                target.rename(dest)
            print('Installed Unreal Engine',release,'in',dest,flush=True)
            return dest
    except (KeyError,zipfile.BadZipFile,NotImplementedError) as error:
        raise RuntimeError('Unusable Unreal Linux ZIP: '+str(error)) from error
