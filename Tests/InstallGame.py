"""Exercise the packaged Linux launcher and update path in a disposable prefix."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
import install_native as native

class NativeGameInstall(unittest.TestCase):
    def setUp(self):
        stage=tempfile.TemporaryDirectory()
        self.addCleanup(stage.cleanup)
        self.src=Path(stage.name)/'Archives'/'Linux'
        self.prefix=Path(stage.name)/'User applications'
        self.install=self.prefix/'opt/tideline-unreal'
        self.start=self.prefix/'bin/tideline-unreal'
        paks=self.src/'Tideline/Content/Paks'
        paks.mkdir(parents=True)
        (paks/'test.pak').write_bytes(b'Game content fixture.')
        (self.src/'Tideline.sh').write_text('#!/bin/sh\nprintf "%s\\n" "$@"\n')
        self.assertEqual(native.locate(self.src.parent),self.src)
        native.prepare(self.src)

    def test_launch_and_update(self):
        script=self.src/'Install.py'
        subprocess.run([sys.executable,script,'--prefix',self.prefix],check=True)
        self.assertEqual(self.start.resolve(),self.install/'Play-Unreal.sh')
        result=subprocess.check_output([self.start,'-Windowed','-ResX=876'],env=dict(os.environ,TD_GPU='default'),text=True)
        self.assertEqual(result.splitlines(),['-sm5','-NoCrashReports','-NoSplash','-vulkanpresentmode=2','-Windowed','-ResX=876'])
        save=self.install/'Tideline/Saved/SaveGames/Tideline.tds'
        save.parent.mkdir(parents=True)
        save.write_bytes(b'Player profile')
        native.install(self.src,self.prefix)
        self.assertEqual(save.read_bytes(),b'Player profile')
        self.assertTrue((self.install/'Docs/Play.md').is_file())
        self.assertTrue((self.install/'Raw/Islands/Drives.json').is_file())

    def test_existing_folder(self):
        self.install.mkdir(parents=True)
        (self.install/'user-file').write_text('Keep this')
        with self.assertRaises(ValueError):native.install(self.src,self.prefix)
        self.assertEqual((self.install/'user-file').read_text(),'Keep this')

    def test_auto_gpu_and_override(self):
        # Exercise the actual shell logic, independent of whether CI has a GPU.
        binary=self.src/'Tideline/Binaries/Linux/Tideline-Linux-Shipping'
        binary.parent.mkdir(parents=True)
        binary.write_text('#!/bin/sh\necho "${__VK_LAYER_NV_optimus-default}"\necho "${VK_DRIVER_FILES-default}"\nprintf "%s\\n" "$@"\n')
        binary.chmod(0o755)
        smi=self.src/'nvidia-smi'
        smi.write_text('#!/bin/sh\necho 2381\n')
        smi.chmod(0o755)
        env=dict(os.environ,TD_GPU='auto',PATH=str(self.src)+os.pathsep+os.environ['PATH'])
        for var in ('VK_DRIVER_FILES','VK_ICD_FILENAMES','__VK_LAYER_NV_optimus','__NV_PRIME_RENDER_OFFLOAD'):
            env.pop(var,None)
        launch=self.src/'Play-Unreal.sh'
        default=subprocess.check_output([launch],text=True,env=env).splitlines()
        self.assertEqual(default[0],'NVIDIA_only')
        self.assertEqual(default[2:],['Tideline','-sm5','-NoCrashReports','-NoSplash','-vulkanpresentmode=2','-Windowed','-ResX=1280','-ResY=720'])
        chosen=subprocess.check_output([launch,'-ResX=1680','-ResY=945'],text=True,env=env).splitlines()
        self.assertEqual(chosen[2:],['Tideline','-sm5','-NoCrashReports','-NoSplash','-vulkanpresentmode=2','-ResX=1680','-ResY=945'])
        unlocked=subprocess.check_output([launch,'-vulkanpresentmode=0'],text=True,env=env).splitlines()
        self.assertEqual([arg for arg in unlocked if 'vulkanpresentmode=' in arg],['-vulkanpresentmode=0'])
        env['VK_DRIVER_FILES']='/my/gpu.json'
        custom=subprocess.check_output([launch,'-fullscreen'],text=True,env=env).splitlines()
        self.assertEqual(custom,['default','/my/gpu.json','Tideline','-sm5','-NoCrashReports','-NoSplash','-vulkanpresentmode=2','-fullscreen'])

    def test_existing_binary(self):
        self.start.parent.mkdir(parents=True)
        self.start.write_text('Another program')
        with self.assertRaises(ValueError):native.install(self.src,self.prefix)
        self.assertEqual(self.start.read_text(),'Another program')

    def test_link_outside(self):
        (self.src/'unrelated').symlink_to(Path(__file__).resolve())
        with self.assertRaises(ValueError):native.install(self.src,self.prefix)
        self.assertFalse(self.install.exists())

if __name__=='__main__':unittest.main()
