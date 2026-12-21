"""Recover completed editor assets from an interrupted, importer-owned level."""
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil

def signature(root):
    path=root/'Raw/Islands'
    h=sha256()
    for file in sorted(path.rglob('*')):
        if file.suffix.lower() in ('.fbx','.json','.png'):
            h.update(str(file.relative_to(path)).encode())
            h.update(file.read_bytes())
    return h.hexdigest()

def recover(root,previous):
    # The original tree has already gone into PreviousImports. Restore only
    # individual complete packages written by the active import. Never reuse a
    # half-populated .umap, a changed package, or a path supplied by an editor.
    status=root/'Saved/TidelineImport'
    cache=status/'AlMaryah.assets'
    ready=status/'AlMaryah.resume'
    ready.unlink(missing_ok=True)
    if not cache.exists():return
    old=previous/cache.name
    cache.rename(old)
    try:
        info=json.loads(old.read_text())
        if info['source']!=signature(root):return
        assets=info['assets']
        for key,record in assets.items():
            if not re.fullmatch(r'(Textures|Materials|Meshes)/[A-Za-z0-9_]+',key):return
            path=previous/'AlMaryah'/(key+'.uasset')
            if not path.resolve().is_relative_to(previous.resolve()):return
            if sha256(path.read_bytes()).hexdigest()!=record[0]:return
    except (OSError,KeyError,ValueError,TypeError,IndexError):
        return
    if not assets:return
    for key in assets:
        path=Path('AlMaryah')/(key+'.uasset')
        dest=root/'Content'/path
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(previous/path,dest)
    shutil.copy2(old,cache)
    ready.write_text('ok')
    print('Recovered',len(assets),'completed island packages from',previous,flush=True)

class CityCache:
    def __init__(self,root):
        self.folder=root/'Content/AlMaryah'
        self.status=root/'Saved/TidelineImport'
        self.file=self.status/'AlMaryah.assets'
        self.resume=(self.status/'AlMaryah.resume').is_file()
        if self.resume:
            self.data=json.loads(self.file.read_text())
        else:
            self.data={'source':signature(root),'assets':{}}
    def known(self,key):
        return self.data['assets'].get(key)
    def saved(self,key,*meta):
        package=self.folder/(key+'.uasset')
        self.data['assets'][key]=[sha256(package.read_bytes()).hexdigest(),*meta]
        tmp=self.file.with_suffix('.saving')
        tmp.write_text(json.dumps(self.data))
        tmp.replace(self.file)
    def complete(self):
        self.file.unlink(missing_ok=True)
        (self.status/'AlMaryah.resume').unlink(missing_ok=True)
