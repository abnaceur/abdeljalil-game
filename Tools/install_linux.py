"""Install the runnable Linux edition and application menu shortcut for this user."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
MARKER='.tideline-install'
NAME='Tideline local installation v1'
APP_ID='org.tideline.Game'
DESKTOP=f"""{APP_ID}.desktop"""

def player_files():
    yield 'Play-Marina.sh'
    yield 'Docs/Tideline.svg'
    for notice in sorted((ROOT/'Docs').glob('*.txt')):
        yield notice.relative_to(ROOT).as_posix()
    for guide in ('Docs/Play.md','Docs/Boulevard.md','Docs/Entrances.md','Docs/Tideline-Guide.pdf',
                  'Docs/Waterfront-Credits.md','Docs/Waterfront-Controls.png'):
        if (ROOT/guide).is_file():yield guide
    for item in sorted((ROOT/'Docs/Map').rglob('*')):
        if item.is_file() and item.suffix in ('.txt','.json','.geojson','.js','.png'):
            yield item.relative_to(ROOT).as_posix()
    for item in sorted((ROOT/'Raw/Islands').rglob('*')):
        if item.is_file() and item.suffix in ('.json','.csv'):
            yield item.relative_to(ROOT).as_posix()
    for item in sorted((ROOT/'Raw/Expansion').rglob('*')):
        if item.is_file() and item.suffix in ('.md','.txt','.csv','.json','.gz','.npz'):
            yield item.relative_to(ROOT).as_posix()

def game_files():
    yield 'Play.sh'
    yield 'Linux/Tideline'
    yield from player_files()
    for directory in ['Linux/Shaders','Linux/Data','Content/DriveData']:
        for item in sorted((ROOT/directory).rglob('*')):
            if item.is_file():yield item.relative_to(ROOT).as_posix()

def install(prefix):
    program=prefix/'opt/tideline'
    bin_link=prefix/'bin/tideline'
    launcher=prefix/'share/applications'/DESKTOP
    exe=program/'Play.sh'
    if program.is_symlink() or (program.exists() and
        (not (program/MARKER).is_file() or (program/MARKER).read_text()!=NAME)):
        raise ValueError('A different installation exists at '+str(program))
    if bin_link.is_symlink():
        if bin_link.readlink()!=exe:raise ValueError('Another application uses '+str(bin_link))
    elif bin_link.exists():raise ValueError('Another application uses '+str(bin_link))
    if launcher.is_symlink() or (launcher.exists() and 'X-Tideline=1' not in launcher.read_text()):
        raise ValueError('A different shortcut exists at '+str(launcher))
    for p in (program,launcher,bin_link):
        p.parent.mkdir(parents=True,exist_ok=True)
    if program.resolve()==ROOT:raise ValueError('Run the installer from the extracted game folder')
    if any(c in str(program) for c in ['\n','\r','%', '"','`','$','\\']):
        raise ValueError('The install location contains characters incompatible with a desktop shortcut')
    with tempfile.TemporaryDirectory(prefix='tideline-',dir=program.parent) as tmp:
        folder=Path(tmp)/'staged'
        for file in game_files():
            dst=folder/file
            dst.parent.mkdir(parents=True,exist_ok=True)
            shutil.copy2(ROOT/file,dst)
        for binary in ['Play.sh','Linux/Tideline']:(folder/binary).chmod(0o755)
        required={'Linux/Data':('City.td','Districts.td','Abdeljalil.td','Nora.td','Fleet.td','Collection.td','Formula.td','UI.td',
                                'Boulevard.td','BoulevardMaps.td','BoulevardLight.td'),
                  'Content/DriveData':('Islands.td','Sound.td','Type.td','Walks.td','Faces.td'),
                  'Linux/Shaders':('crowd.vert','empty.frag','finish.frag','fx.frag','fx.vert','scenery.frag',
                                   'screen.vert','sky.frag','ui.frag','ui.vert','world.frag','world.vert')}
        for directory,names in required.items():
            for name in names:
                file=folder/directory/name
                if not file.is_file() or not file.stat().st_size:raise ValueError('Missing '+directory+'/'+name)
        (folder/MARKER).write_text(NAME)
        data=f"""[Desktop Entry]
Type=Application
Name=Tideline — Abu Dhabi Islands (OpenGL)
GenericName=Open-world driving game
Comment=Explore the Waterfront, Saadiyat and Yas Island with Abdeljalil and Nora
Exec="{exe}"
Icon={program}/Docs/Tideline.svg
Terminal=false
StartupNotify=false
Categories=Game;ActionGame;Simulation;
Keywords=Abdeljalil;Nora;driving;racing;Abu Dhabi;Waterfront;Mina Zayed;42 Abu Dhabi;Saadiyat;Yas;
X-Tideline=1
"""
        if (folder/'Docs/Tideline-Guide.pdf').is_file() and shutil.which('xdg-open'):
            data+=f"""Actions=Guide;

[Desktop Action Guide]
Name=Open controls and island maps
Exec=xdg-open "{program}/Docs/Tideline-Guide.pdf"
"""
        desktop=Path(tmp)/DESKTOP
        desktop.write_text(data)
        if shutil.which('desktop-file-validate'):
            subprocess.run(['desktop-file-validate',desktop],check=True)
        last=Path(tmp)/'previous'
        if program.exists():program.rename(last)
        created=False
        try:
            folder.rename(program)
            if not bin_link.is_symlink():bin_link.symlink_to(exe);created=True
            shutil.copy2(desktop,launcher)
        except BaseException:
            if created:bin_link.unlink(missing_ok=True)
            if program.exists():program.rename(folder)
            if last.exists():last.rename(program)
            raise
    print('Installed Tideline in',program)
    print('Open Tideline in the application menu or run',bin_link)

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--prefix',type=Path,default=Path.home()/'.local')
    try:install(parser.parse_args().prefix.expanduser().absolute())
    except (OSError,ValueError,subprocess.SubprocessError) as e:
        print('Install failed:',e,file=sys.stderr)
        sys.exit(1)
