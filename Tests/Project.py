"""Extract the offline project and verify it without relying on local import receipts."""
import argparse
import os
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
from zipfile import ZipFile

ROOT=Path(__file__).resolve().parents[1]
PROJECT=Path(os.getenv('TIDELINE_RELEASE_DIR',ROOT/'Releases')).expanduser().resolve()/'Tideline-UE5.6-Project.zip'

def test(build):
    with PROJECT.open('rb') as stream:
        checksum=hashlib.file_digest(stream,'sha256').hexdigest()
    expected=PROJECT.with_suffix('.zip.sha256').read_text().strip()
    if checksum+'  '+PROJECT.name!=expected:raise ValueError('Project checksum mismatch')
    scratch=Path(os.getenv('TIDELINE_SCRATCH',ROOT/'.work'))
    scratch.mkdir(parents=True,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch,prefix='Extracted project ') as directory:
        root=Path(directory)
        project=root/'Tideline'
        with ZipFile(PROJECT) as archive:
            names=set()
            for item in archive.infolist():
                path=Path(item.filename)
                if (not path.is_relative_to('Tideline') or '..' in path.parts or path in names
                    or {'Binaries','Intermediate','Saved','DerivedDataCache','__pycache__','.work'}.intersection(path.parts)):
                    raise ValueError('Invalid project path '+item.filename)
                names.add(path)
                if path.suffix=='.sh' and not (item.external_attr>>16)&0o100:
                    raise ValueError('Shell script cannot be executed '+item.filename)
            archive.extractall(root)
        # zipfile does not copy execute bits, even if they were present in the archive.
        for file in project.rglob('*.sh'):file.chmod(0o755)
        subprocess.run([project/'Unreal.sh','check'],cwd=root,check=True)
        script="""import sys
sys.path.insert(0,'Tools')
import unreal
assert not unreal.missing(), unreal.missing()[:5]
assert len(list((unreal.ROOT/'Content/AlMaryah').glob('LS_*.uasset')))==6
assert len(list((unreal.ROOT/'Content/AlMaryah/Meshes').glob('SM_AM_*.uasset')))==895
assert len(list((unreal.ROOT/'Content/Islands/Meshes').rglob('SM_EI_*.uasset')))==4122
from zipfile import ZipFile
with ZipFile(unreal.ROOT/'Raw/Expansion/Geometry.zip') as source:
    assert sum(n.endswith('.bin') for n in source.namelist())==4122
    assert sum(n.endswith('.png') for n in source.namelist())==43
    assert source.testzip() is None
assert (unreal.ROOT/'Linux/Data/Districts.td').open('rb').read(4)==b'TDR1'
assert (unreal.ROOT/'Linux/Data/Formula.td').open('rb').read(4)==b'TDF2'
assert len(list((unreal.ROOT/'Raw/Formula').glob('SM_Formula_*.fbx')))==8
assert len(list((unreal.ROOT/'Content/Formula').glob('SM_Formula_*.uasset')))==8
assert (unreal.ROOT/'Source/Tideline/Core/MarinaLine.inl').is_file()
assert (unreal.ROOT/'Play-Marina.sh').is_file()
assert (unreal.ROOT/'Tests/Marina.cpp').is_file()
assert (unreal.ROOT/'Tools/circuit.py').is_file()
assert (unreal.ROOT/'Tools/formula.py').is_file()
assert (unreal.ROOT/'Content/Interface/T_Islands.uasset').is_file()
assert (unreal.ROOT/'Content/IslandPlay/BP_IslandGameMode.uasset').is_file()
assert not list(unreal.ROOT.rglob('Tideline.tds*'))
print('Complete pre-imported content in', len(list(unreal.expected_assets())), 'required packages.')
"""
        subprocess.run([sys.executable,'-c',script],cwd=project,check=True)
        if build:
            subprocess.run([project/'Unreal.sh','verify'],cwd=root,check=True)
            proof=project/'Saved/TidelineImport/smoke.passed'
            assert 'Passed in UE' in proof.read_text(encoding='utf-8-sig')
            assert not list(project.rglob('Tideline.tds'))
    print('Verified extracted project archive and source inputs.')

if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build',action='store_true',help='Rebuild the module and test the map in the extracted folder')
    test(ap.parse_args().build)
