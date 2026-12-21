"""Install the cooked Linux game and a desktop launcher without elevated access."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT=Path(__file__).resolve().parents[1]
STAMP='Tideline UE installation v1'
MARK='.tideline-ue-install'
SHORTCUT='org.tideline.Unreal.desktop'

def locate(folder):
    game=folder/'Tideline.sh'
    if game.exists():return folder
    choices=list(folder.glob('*/Tideline.sh'))
    if len(choices)!=1:raise ValueError('Expected one packaged Linux game under '+str(folder))
    return choices[0].parent

def prepare(directory):
    import install_linux
    for file in install_linux.player_files():
        dst=directory/file
        dst.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(ROOT/file,dst)
    shutil.copy2(ROOT/'Tools/Play-Unreal.sh',directory/'Play-Unreal.sh')
    shutil.copy2(ROOT/'Tools/install_native.py',directory/'Install.py')
    for exe in ('Tideline.sh','Play-Unreal.sh'):
        (directory/exe).chmod(0o755)
    return directory

def game_files(game):
    for path in sorted(game.rglob('*')):
        if path.is_dir():continue
        item=path.relative_to(game)
        if 'Saved' in item.parts or item.suffix in ('.sym','.pdb','.debug','.log') or item.name==MARK:continue
        if path.is_symlink() and not path.resolve().is_relative_to(game.resolve()):raise ValueError('Out-of-tree link '+str(path))
        yield item

def install(src,prefix):
    folder=prefix/'opt/tideline-unreal'
    binary=prefix/'bin/tideline-unreal'
    shortcut=prefix/'share/applications'/SHORTCUT
    exe=folder/'Play-Unreal.sh'
    if not (src/'Play-Unreal.sh').is_file() or not (src/'Tideline.sh').is_file() or not list((src/'Tideline/Content/Paks').glob('*.pak')):
        raise ValueError('The packaged game is incomplete')
    if src.resolve()==folder.resolve():raise ValueError('Run this installer from a separate release folder')
    if any(c in str(folder) for c in ['\n','\r','%', '"','`','$','\\']):raise ValueError('Unsupported shortcut path')
    if folder.is_symlink() or (folder.exists() and
        (not (folder/MARK).is_file() or (folder/MARK).read_text()!=STAMP)):
        raise ValueError('Preserving existing installation at '+str(folder))
    if binary.is_symlink():
        if binary.readlink()!=exe:raise ValueError('Another application uses '+str(binary))
    elif binary.exists():raise ValueError('Another application uses '+str(binary))
    if shortcut.is_symlink() or (shortcut.exists() and 'X-Tideline-Unreal=1' not in shortcut.read_text()):
        raise ValueError('A different launcher exists at '+str(shortcut))
    for file in (folder,binary,shortcut):file.parent.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=folder.parent,prefix='.install-tideline-ue-') as temp:
        root=Path(temp)/'game'
        for file in game_files(src):
            (root/file).parent.mkdir(exist_ok=True,parents=True)
            shutil.copy2(src/file,root/file)
        # Older non-shipping builds keep progress next to their executable.
        previous=folder/'Tideline/Saved'
        if previous.exists():shutil.copytree(previous,root/'Tideline/Saved',symlinks=True)
        (root/MARK).write_text(STAMP)
        desk=Path(temp)/SHORTCUT
        data=f"""[Desktop Entry]
Type=Application
Name=Tideline — Abu Dhabi Islands (Unreal Engine)
GenericName=Open-world driving game
Comment=Explore the Waterfront, Saadiyat and Yas Island with Abdeljalil and Nora in Unreal Engine 5
Exec="{exe}"
Icon={folder}/Docs/Tideline.svg
Terminal=false
StartupNotify=false
Categories=Game;ActionGame;Simulation;
Keywords=Abdeljalil;Nora;driving;racing;Abu Dhabi;Waterfront;Mina Zayed;42 Abu Dhabi;Saadiyat;Yas;Unreal;
X-Tideline-Unreal=1
"""
        if (root/'Docs/Tideline-Guide.pdf').is_file() and shutil.which('xdg-open'):
            data+=f"""Actions=Guide;

[Desktop Action Guide]
Name=Open controls and island maps
Exec=xdg-open "{folder}/Docs/Tideline-Guide.pdf"
"""
        desk.write_text(data)
        if shutil.which('desktop-file-validate'):subprocess.run(['desktop-file-validate',desk],check=True)
        backup=Path(temp)/'old'
        if folder.exists():folder.rename(backup)
        created=False
        try:
            root.rename(folder)
            if not binary.is_symlink():binary.symlink_to(exe);created=True
            shutil.copy2(desk,shortcut)
        except BaseException:
            if created:binary.unlink(missing_ok=True)
            if folder.exists():folder.rename(root)
            if backup.exists():backup.rename(folder)
            raise
    print('Installed Tideline for Unreal Engine in',folder)
    print('Play using',binary)

if __name__=='__main__':
    standalone=Path(__file__).name=='Install.py'
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game',type=Path,default=Path(__file__).resolve().parent if standalone else ROOT/'Releases/Unreal')
    parser.add_argument('--prefix',type=Path,default=Path.home()/'.local')
    parser.add_argument('--prepare-only',action='store_true')
    args=parser.parse_args()
    try:
        directory=locate(args.game.expanduser().resolve())
        if not standalone:prepare(directory)
        if not args.prepare_only:install(directory,args.prefix.expanduser().absolute())
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        print('Install failed:',error,file=sys.stderr)
        sys.exit(1)
