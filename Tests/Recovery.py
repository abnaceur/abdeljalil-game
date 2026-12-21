"""The importer should keep edits and skip only packages verified after a failed stage."""
from hashlib import sha256
import json
from pathlib import Path
from shutil import copyfile
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'Tools'))
import unreal
from island_cache import CityCache

class Recovery(unittest.TestCase):
    def setUp(self):
        directory=TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root=Path(directory.name)
        self.status=self.root/'Saved/TidelineImport'
        self.status.mkdir(parents=True)
        for key,value in [('ROOT',self.root),('STATUS',self.status)]:
            context=patch.object(unreal,key,value)
            context.start()
            self.addCleanup(context.stop)
        self.input=self.root/'Raw/Islands/World.json'
        self.input.parent.mkdir(parents=True)
        self.input.write_text('{"assets":{},"materials":{}}')
        layout=Path('Raw/Expansion/Districts.json.gz')
        (self.root/layout).parent.mkdir(parents=True)
        copyfile(Path(__file__).resolve().parents[1]/layout,self.root/layout)
        block=Path('Raw/Boulevard/Block.json')
        (self.root/block).parent.mkdir(parents=True)
        copyfile(Path(__file__).resolve().parents[1]/block,self.root/block)
        manifest=self.root/'Raw/AbdeljalilRealistic/Unreal/Character.json'
        manifest.parent.mkdir(parents=True)
        manifest.write_text('{"sha256":{"Animation/Idle.fbx":"example"}}')
        companion=self.root/'Raw/Nora/Character.json'
        companion.parent.mkdir(parents=True)
        companion.write_text('{"materials":["Denim"],"sha256":{"Animation/A_NR_Idle.fbx":"example"}}')
        self.city=self.root/'Content/AlMaryah'
        self.key='Meshes/SM_AM_Sidewalk'
        self.file=self.city/(self.key+'.uasset')
        self.file.parent.mkdir(parents=True)
        self.file.write_bytes(b'completed package')
        (self.status/'AlMaryah.pending').write_text('["AlMaryah"]')
        self.map=self.city/'L_AlMaryah.umap'
        self.map.write_bytes(b'unfinished level')
        self.cache=CityCache(self.root)
        self.cache.saved(self.key,False,True)
    def restore(self):
        self.assertIn('AlMaryah (incomplete)',unreal.missing())
        unreal.preserve_partial()
        old=next((self.root/'Saved/PreviousImports').iterdir())
        self.assertTrue((old/'AlMaryah/L_AlMaryah.umap').is_file())
        self.assertFalse(self.map.exists())
        self.assertFalse((self.status/'AlMaryah.pending').is_file())
        return CityCache(self.root)
    def test_resume_verified_files(self):
        (self.city/'Meshes/changed.uasset').write_bytes(b'do not reuse')
        recovered=self.restore()
        self.assertTrue(recovered.resume)
        self.assertEqual(recovered.known(self.key),[sha256(self.file.read_bytes()).hexdigest(),False,True])
        self.assertFalse((self.city/'Meshes/changed.uasset').exists())
        recovered.complete()
        self.assertFalse(CityCache(self.root).resume)
    def test_changed_input(self):
        self.input.write_text('{"assets":{}, "materials":{}}')
        self.assertFalse(self.restore().resume)
        self.assertFalse(self.file.exists())
    def test_changed_package(self):
        self.file.write_bytes(b'edited')
        self.assertFalse(self.restore().resume)
        self.assertFalse(self.file.exists())
    def test_invalid_receipt(self):
        receipt=json.loads(self.cache.file.read_text())
        receipt['assets']['Meshes/../../unrelated']=['',False,False]
        self.cache.file.write_text(json.dumps(receipt))
        self.assertFalse(self.restore().resume)
        self.assertFalse(self.file.exists())
    def test_missing_waterfront_keeps_editor_work(self):
        # An FBX rebuild would lose the native visitor mode and the camera cuts.
        with self.assertRaisesRegex(RuntimeError,'Restore the missing Waterfront content'):
            unreal.prepare(self.root,None)
        self.assertEqual(self.map.read_bytes(),b'unfinished level')
        self.assertEqual(self.file.read_bytes(),b'completed package')
        self.assertTrue((self.status/'AlMaryah.pending').is_file())
    def test_done_is_preserved(self):
        (self.status/'AlMaryah.done').write_text('ok')
        unreal.preserve_partial()
        self.assertTrue(self.map.is_file())
        self.assertTrue(self.file.is_file())
    def test_boulevard_retry_keeps_completed_city(self):
        (self.status/'AlMaryah.done').write_text('ok')
        (self.status/'Boulevard.pending').write_text('["Boulevard"]')
        section=self.root/'Content/Boulevard/SM_MB_Deck_1.uasset'
        section.parent.mkdir()
        section.write_bytes(b'partial street')
        self.assertIn('Boulevard (incomplete)',unreal.missing())
        unreal.preserve_partial()
        old=next((self.root/'Saved/PreviousImports').iterdir())
        self.assertEqual((old/'Boulevard'/section.name).read_bytes(),b'partial street')
        self.assertIn('Boulevard/'+section.name,unreal.missing())
        self.assertNotIn('Boulevard (incomplete)',unreal.missing())
        self.assertEqual(self.file.read_bytes(),b'completed package')
        self.assertTrue(self.map.is_file())

if __name__=='__main__':
    unittest.main()
