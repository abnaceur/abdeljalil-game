"""Extract an actual Linux release, install it to a clean home and start the installed game."""
import argparse
from hashlib import sha256
import os
import json
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def run(native):
    kind='Unreal' if native else 'Companion'
    package='Tideline-'+kind
    source=Path(os.getenv('TIDELINE_RELEASE_DIR',ROOT/'Releases')).expanduser().resolve()/(package+'-Linux-x86_64.tar.gz')
    digest=sha256()
    with source.open('rb') as stream:
        while block:=stream.read(1024*1024):digest.update(block)
    expected=source.with_suffix(source.suffix+'.sha256').read_text().strip()
    if digest.hexdigest()+'  '+source.name!=expected:raise ValueError('Checksum mismatch')
    scratch=Path(os.getenv('TIDELINE_SCRATCH',ROOT/'.work'))
    scratch.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as temp:
        root=Path(temp)
        home=root/'player'
        prefix=home/'Local applications'
        home.mkdir()
        env=dict(os.environ,HOME=str(home),XDG_CONFIG_HOME=str(home/'.config'),XDG_STATE_HOME=str(home/'.state'),
                 XDG_CACHE_HOME=str(home/'.cache'),TD_GPU='integrated',SDL_AUDIODRIVER='dummy')
        with tarfile.open(source) as archive:archive.extractall(root,filter='data')
        src=root/package
        cmd=[sys.executable,src/'Install.py'] if native else [src/'Install.sh']
        subprocess.run(cmd+['--prefix',prefix],check=True,cwd=home,env=env)
        binary=prefix/'bin'/('tideline-unreal' if native else 'tideline')
        if not binary.resolve().is_relative_to(prefix) or not os.access(binary,os.X_OK):
            raise ValueError('Invalid installed launcher')
        for folder in (src,binary.resolve().parent):
            assert os.access(folder/'Play-Marina.sh',os.X_OK),'Missing profile launcher'
        guide=binary.resolve().parent/'Docs/Tideline-Guide.pdf'
        assert guide.read_bytes().startswith(b'%PDF-'),'Missing player guide'
        docs=guide.parent
        chart=json.loads((docs/'Map/Map.json').read_bytes())
        assert len(chart['places'])==34 and len(chart['routes'])==11
        assert (docs/'Map'/chart['texture']).is_file()
        for name in ('Entrances.md','Play.md','Waterfront-Credits.md'):
            for link in re.findall(r'\]\(([^)]+)\)',(docs/name).read_text()):
                if not link.startswith(('http://','https://','#')):
                    assert (docs/link).is_file(),f'Missing link {link} in {name}'
        assert len(json.loads((docs.parent/'Raw/Islands/Entrances.json').read_bytes())['entries'])==13
        exp=docs.parent/'Raw/Expansion'
        assert (exp/'Geodata/ways.json.gz').is_file() and (exp/'References.md').is_file()
        assert (exp/'Noto-LICENSE.txt').is_file()
        assert (exp/'Yas_Circuit.csv').is_file()
        assert 'Marina Circuit Tournament' in (docs/'Play.md').read_text()
        if not native:assert (docs.parent/'Linux/Data/Formula.td').open('rb').read(4)==b'TDF2'
        radio=(guide.parent/'Radio.txt').read_text(encoding='utf-8')
        assert all(song in radio for song in ('Freeway Fumes','All Night Road','Hot Roadway','Causeway','Island Breeze'))
        if shutil.which('xdg-open'):
            entry=next((prefix/'share/applications').glob('*.desktop'))
            assert 'Abu Dhabi Islands' in entry.read_text()
            assert 'Exec=xdg-open "'+str(guide)+'"' in entry.read_text()
        if native:
            args=['-TideSmoke','-NoP4','-NoSound','-NoSplash','-NoCrashReports','-NullRHI',
                  '-Unattended','-SaveToUserDir','-UserDir='+str(home/'user')]
        else:
            args=['--verify','--size','960x540']
        subprocess.run([binary,*args],cwd=home,env=env,timeout=420,check=True)
        if native:
            receipts=list(home.rglob('smoke.passed'))
            if len(receipts)!=1 or 'Passed in UE' not in receipts[0].read_text(encoding='utf-8-sig'):
                raise ValueError('Missing native verification receipt')
            print(receipts[0].read_text(encoding='utf-8-sig'))
        if list(home.rglob('Tideline.tds')):raise ValueError('A test session created a player profile')
    print(kind,'archive hash, extraction, installation and local play check passed.')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--unreal',action='store_true',help='Check the packaged Unreal release')
    run(parser.parse_args().unreal)
