"""Unit tests for the Linux ZIP handler. Uses tiny generated fixtures, never an engine."""
import json
import os
from pathlib import Path
import stat
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
import zipfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
from install_engine import EDITOR, BUILD, VERSION, install_linux, find_zip
from unreal import engine_root

class InstallTest(unittest.TestCase):
    def setUp(self):
        folder=TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.temp=Path(folder.name)
        self.zip=self.temp/'Downloads'/'Linux_Unreal_Engine_5.6.1.zip'
        self.zip.parent.mkdir()
        self.dest=self.temp/'UE 5.6.1'
        self.fake_home=patch.dict(os.environ,HOME=str(self.temp))
        self.fake_home.start()
        self.addCleanup(self.fake_home.stop)
        # Our fixture is just a few bytes. Keep its capacity check independent
        # of a machine that may already have both the ZIP and UE installed.
        storage=patch('install_engine.shutil.disk_usage')
        storage.start().return_value.free=128*1024**3
        self.addCleanup(storage.stop)

    def fixture(self,root='',link='UnrealEditor',escape=False):
        with zipfile.ZipFile(self.zip,'w',compression=zipfile.ZIP_DEFLATED) as z:
            z.writestr(root+EDITOR,b'\x7fELFtestfixture')
            z.writestr(root+BUILD,b'#!/bin/sh\nexit 1')
            z.writestr(root+VERSION,json.dumps(dict(MajorVersion=5,MinorVersion=6,PatchVersion=1)))
            z.writestr(root+EDITOR+'.debug',b'optional')
            z.writestr(root+EDITOR+'.sym',b'trace')
            symlink=zipfile.ZipInfo(root+'Engine/Binaries/Linux/testlink')
            symlink.create_system=3
            symlink.external_attr=(stat.S_IFLNK|0o777)<<16
            z.writestr(symlink,link)
            if escape:z.writestr(root+'../outside-folder',b'no')

    def test_default(self):
        self.fixture('UE_5.6/')
        self.assertEqual(find_zip(),self.zip)
        path=install_linux()
        self.assertEqual(path,self.temp/'.local/opt/UE_5.6.1')
        self.assertEqual(path,engine_root(path/EDITOR))
        self.assertEqual(path,engine_root(path/'Engine'))
        self.assertTrue(os.access(path/EDITOR,os.X_OK))
        self.assertTrue(os.access(path/BUILD,os.X_OK))
        self.assertEqual((path/EDITOR).read_bytes(),(path/EDITOR).with_name('testlink').read_bytes())
        self.assertTrue((path/(EDITOR+'.sym')).exists())
        self.assertFalse((path/(EDITOR+'.debug')).exists())
        self.assertTrue(self.zip.is_file())
        with self.assertRaises(FileExistsError):install_linux()

    def test_symbols_and_space_in_path(self):
        self.fixture()
        self.assertEqual(install_linux(self.zip,self.dest,True),self.dest)
        self.assertTrue((self.dest/(EDITOR+'.debug')).exists())

    def test_escaping_entry(self):
        self.fixture(escape=True)
        with self.assertRaises(ValueError):install_linux(self.zip,self.dest)
        self.assertFalse(self.dest.exists())

    def test_escaping_link(self):
        self.fixture(link='../../../../outside')
        with self.assertRaises(ValueError):install_linux(self.zip,self.dest)
        self.assertFalse(self.dest.exists())

    def test_corrupt(self):
        self.zip.write_bytes(b'partial')
        self.assertIsNone(find_zip())
        with self.assertRaises(RuntimeError):install_linux(self.zip,self.dest)

    def test_no_space(self):
        self.fixture()
        with patch('shutil.disk_usage') as mock:
            mock.return_value.free=3
            with self.assertRaises(OSError):install_linux(self.zip,self.dest)
        self.assertFalse(self.dest.exists())

if __name__=='__main__':unittest.main()
