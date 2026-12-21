"""Check the standalone launcher in a temporary home, with both editions."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]

def verify(unreal,layout):
    with tempfile.TemporaryDirectory(prefix='Tideline launch ') as temp:
        root=Path(temp)
        launcher=root/'Play-Marina.sh'
        shutil.copy2(ROOT/launcher.name,launcher)
        home=root/'Private home'
        home.mkdir()
        state=home/'My saves'
        if unreal:
            binary={'project':'Releases/Unreal/Linux/Play-Unreal.sh',
                    'bundle':'Tideline-Unreal/Play-Unreal.sh','standalone':'Play-Unreal.sh'}[layout]
            suffix='Unreal/Saved/SaveGames'
            original=home/'.config/Epic/Tideline/Saved/SaveGames'
            mode=[] if layout=='standalone' else ['--unreal']
            extra=['-SaveToUserDir','-UserDir='+str(state/'tideline-marina-1.5/Unreal')]
        else:
            binary='Tideline-Companion/Play.sh' if layout=='bundle' else 'Play.sh'
            suffix='OpenGL'
            original=state/'tideline'
            mode=[]
            extra=['--profile',str(state/'tideline-marina-1.5/OpenGL/Tideline.tds')]
        exe=root/binary
        exe.parent.mkdir(parents=True,exist_ok=True)
        exe.write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
        exe.chmod(0o755)
        env=dict(os.environ,HOME=str(home),XDG_STATE_HOME=str(state))
        old=state/'tideline-islands-1.4'/suffix
        out=state/'tideline-marina-1.5'/suffix
        original.mkdir(parents=True)
        old.mkdir(parents=True)
        main='Tideline.tds'
        backup=main+'.backup'
        for path,content in ((original,b'regular'),(old,b'islands')):
            (path/main).write_bytes(content)
            (path/backup).write_bytes(content+b' backup')
        def launch():
            result=subprocess.run([launcher,*mode,'sample argument'],cwd=home,env=env,text=True,capture_output=True,check=True)
            assert result.stdout.splitlines()==extra+['sample argument']
        launch()
        if unreal and layout=='standalone':
            mode=['--unreal']
            launch()
        assert (out/main).read_bytes()==b'islands' and (out/backup).read_bytes()==b'islands backup'
        (out/main).write_bytes(b'points')
        launch()
        assert (out/main).read_bytes()==b'points'
        assert (old/main).read_bytes()==b'islands' and (original/main).read_bytes()==b'regular'
        (out/main).unlink()
        launch()
        assert not (out/main).exists() and (out/backup).read_bytes()==b'islands backup'
        (out/backup).unlink()
        (old/main).unlink()
        launch()
        assert not (out/main).exists() and (out/backup).read_bytes()==b'islands backup'
        (old/backup).unlink()
        (out/backup).unlink()
        launch()
        assert (out/main).read_bytes()==b'regular' and (out/backup).read_bytes()==b'regular backup'
        for option in ['--profile','-UserDir=/tmp','-SaveToUserDir']:
            result=subprocess.run([launcher,*mode,option],env=env,cwd=home,capture_output=True)
            assert result.returncode==2

if __name__=='__main__':
    for native in [True,False]:
        for layout in ['project','bundle','standalone']:verify(native,layout)
    print('OpenGL and Unreal launcher paths, saves, backup recovery and isolation passed.')

