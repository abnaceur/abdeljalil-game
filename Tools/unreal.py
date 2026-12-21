"""Build and run the native Tideline project with an installed Unreal Engine 5 editor.

Run from any directory. Python is needed only for preparing editor content and
orchestrating the build. The packaged game has no Python dependency.
"""
import argparse
import configparser
import gzip
from datetime import datetime
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
PROJECT=ROOT/'Tideline.uproject'
STATUS=ROOT/'Saved/TidelineImport'
WIN=sys.platform=='win32'
HOST='Win64' if WIN else 'Linux'
EDITOR=Path('Engine/Binaries')/HOST/('UnrealEditor.exe' if WIN else 'UnrealEditor')
BUILD=Path('Engine/Build/BatchFiles')/('Build.bat' if WIN else 'Linux/Build.sh')
UAT=Path('Engine/Build/BatchFiles')/('RunUAT.bat' if WIN else 'RunUAT.sh')
MAP='/Game/AlMaryah/L_AlMaryah'
STAGES={'Formula':['Formula'],'AbdeljalilRealistic':['AbdeljalilRealistic'],'Sparring':['Sparring'],'Abdeljalil':['Abdeljalil'],'Fleet':['Fleet','Interface'],'Collection':['Collection'],'Nora':['Nora'],'AlMaryah':['AlMaryah'],'Boulevard':['Boulevard']}

def candidates():
    for var in ('UE_ROOT','UE5_ROOT','UNREAL_ENGINE_ROOT'):
        if os.environ.get(var):yield Path(os.environ[var])
    in_path=shutil.which(EDITOR.name)
    if in_path:yield Path(in_path)
    home=Path.home()
    if WIN:
        installs=Path(os.environ.get('ProgramData',r'C:\ProgramData'))/'Epic/UnrealEngineLauncher/LauncherInstalled.dat'
        if installs.exists():
            entries=json.loads(installs.read_text(encoding='utf-8-sig'))['InstallationList']
            for item in entries:
                if item['AppName'].startswith('UE_5'):yield Path(item['InstallLocation'])
    else:
        config=configparser.RawConfigParser()
        config.read(home/'.config/Epic/UnrealEngine/Install.ini')
        if config.has_section('Installations'):
            for _,path in config.items('Installations'):yield Path(path)
    for base in (home/'.local/opt',home,home/'Downloads',home/'project',Path('/opt'),Path('/usr/local'),Path('/usr/local/share'),Path('C:/Program Files/Epic Games')):
        if not base.is_dir():continue
        for pattern in ('UE_5.6*','UnrealEngine*','Linux_Unreal*','UE5*','UE_5.*','ue5*'):
            for path in sorted(base.glob(pattern),reverse=True):
                if path.is_dir():yield path

def engine_root(given=None):
    options=[]
    for candidate in ([Path(given)] if given else candidates()):
        path=candidate.expanduser().resolve()
        if path.is_file() and path.name==EDITOR.name:path=path.parents[3]
        if path.name=='Engine':path=path.parent
        if not(path/EDITOR).is_file() or not(path/BUILD).is_file():continue
        version=path/'Engine/Build/Build.version'
        if version.is_file():
            data=json.loads(version.read_text(encoding='utf-8-sig'))
            if data.get('MajorVersion')!=5:continue
            if data.get('MinorVersion')==6:return path
        options.append(path)
    return options[0] if options else None

def run(args,env=None,timeout=None):
    values=[str(x) for x in args]
    print('  '+subprocess.list2cmdline(values),flush=True)
    subprocess.run(values,cwd=ROOT,check=True,env=env,timeout=timeout)

def graphics():
    """Prefer discrete Vulkan for the editor, respecting explicit driver choices."""
    if WIN:return
    mode=os.getenv('TD_GPU','auto')
    if mode=='auto':
        if os.getenv('VK_DRIVER_FILES') or os.getenv('VK_ICD_FILENAMES') or not shutil.which('nvidia-smi'):return
        try:
            left=int(subprocess.check_output(['nvidia-smi','-i','0','--query-gpu=memory.free',
                     '--format=csv,noheader,nounits'],stderr=subprocess.DEVNULL,timeout=4))
        except (OSError,ValueError,subprocess.SubprocessError):return
        if left<2200:print(f'NVIDIA has {left} MiB available. Close other GPU applications if needed.',flush=True)
        mode='nvidia'
    if mode=='nvidia':
        os.environ.update(__NV_PRIME_RENDER_OFFLOAD='1',__VK_LAYER_NV_optimus='NVIDIA_only')
    elif mode=='integrated':
        for key in ('__NV_PRIME_RENDER_OFFLOAD','__VK_LAYER_NV_optimus'):os.environ.pop(key,None)
    else:return
    vendor='intel' if mode=='integrated' else 'nvidia'
    for suffix in ('.json','.x86_64.json'):
        icd=Path('/usr/share/vulkan/icd.d')/(vendor+'_icd'+suffix)
        if icd.is_file():
            os.environ.update(VK_DRIVER_FILES=str(icd),VK_ICD_FILENAMES=str(icd))
            print(f'Using {vendor.upper()} Vulkan for this launch.',flush=True)
            return

def editor_shortcut(engine):
    if WIN:raise RuntimeError('The project shortcut is for Linux desktops.')
    launch=ROOT/'Unreal.sh'
    icon=engine/'Engine/Source/Runtime/Launch/Resources/Linux/UnrealEngine.png'
    if not icon.is_file():icon=ROOT/'Docs/Tideline.svg'
    if any(c in str(launch)+str(icon) for c in ['\n','\r','%', '"','`','$','\\']):
        raise ValueError('The project or engine path contains unsupported desktop entry characters.')
    folder=Path.home()/'.local/share/applications'
    folder.mkdir(parents=True,exist_ok=True)
    entry=folder/'org.tideline.Editor.desktop'
    tag='X-Tideline-Project='+str(ROOT)
    if entry.is_symlink() or (entry.exists() and tag not in entry.read_text().splitlines()):
        raise RuntimeError('Keeping the existing editor shortcut at '+str(entry))
    text=f"""[Desktop Entry]
Type=Application
Name=Unreal Editor — Tideline
GenericName=Game project editor
Comment=Edit Abu Dhabi Islands, Abdeljalil and Nora in Unreal Engine
Exec="{launch}" editor
Icon={icon}
Terminal=false
StartupNotify=true
Categories=Development;IDE;
Keywords=Abdeljalil;Tideline;Unreal Engine;
{tag}
"""
    import tempfile
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        path=Path(tmp)/entry.name
        path.write_text(text)
        if shutil.which('desktop-file-validate'):subprocess.run(['desktop-file-validate',path],check=True)
        path.replace(entry)
    print('Installed',entry)

def source_checks():
    for file,header in [('Islands',b'TDI6'),('Sound',b'TDS1'),('Type',b'TDT1'),('Walks',b'TDW1'),('Faces',b'TDF2')]:
        with (ROOT/'Content/DriveData'/(file+'.td')).open('rb') as stream:
            if stream.read(4)!=header:raise RuntimeError('Invalid gameplay data '+file)
    if not PROJECT.is_file():raise RuntimeError('Missing Tideline.uproject')
    street=ROOT/'Raw/Boulevard'
    block=json.loads((street/'Block.json').read_text())
    if len(block['meshes'])!=20:raise RuntimeError('Incomplete boulevard sections')
    for mesh in block['meshes']:
        if not (street/'Meshes'/(mesh+'.fbx')).is_file():raise RuntimeError('Missing boulevard mesh '+mesh)
    for texture in block['textures']:
        if not (street/'Textures'/texture).is_file():raise RuntimeError('Missing boulevard texture '+texture)
    run([sys.executable,ROOT/'Raw/Islands/Build_AlMaryah.py'])
    from hashlib import sha256
    folder=ROOT/'Raw/Abdeljalil'
    spec=json.loads((folder/'Unreal/Character.json').read_text())
    for name,expected in spec['sha256'].items():
        if sha256((folder/name).read_bytes()).hexdigest()!=expected:
            raise RuntimeError('Character asset did not match its supplied manifest: '+name)
    if len(list((ROOT/'Raw/Vehicles').glob('SM_*.fbx')))!=17:raise RuntimeError('Missing fleet meshes')
    if len(list((ROOT/'Raw/Collection').glob('SM_*.fbx')))!=33:raise RuntimeError('Missing collection meshes')
    for name in ('BC','ORM','E'):
        if not (ROOT/'Raw/Collection'/('T_Collection_'+name+'.png')).exists():raise RuntimeError('Missing collection texture '+name)
    for name in ('Dials','Chart','Islands'):
        if not (ROOT/'Raw/Interface'/('T_'+name+'.png')).exists():raise RuntimeError('Missing T_'+name)
    if not (folder/'Driver/A_Abdeljalil_Drive.fbx').exists():raise RuntimeError("Missing seated animation")
    folder=ROOT/'Raw/AbdeljalilRealistic'
    spec=json.loads((folder/'Unreal/Character.json').read_text())
    for name,expected in spec['sha256'].items():
        if sha256((folder/name).read_bytes()).hexdigest()!=expected:
            raise RuntimeError('Realistic character source did not match manifest: '+name)
    for name in ('Cockpit','Guard','Jab','Cross','Kick','Cover','Recoil','Recover'):
        if not (folder/'Sparring'/('A_AJR_'+name+'.fbx')).exists():raise RuntimeError('Missing extra animation '+name)
    nora=ROOT/'Raw/Nora'
    companion=json.loads((nora/'Character.json').read_text())
    if len(companion['sha256'])!=33 or set(companion['clips'])!={'Idle','Walk','Run','Wave','Passenger'}:
        raise RuntimeError('Incomplete companion mesh, textures or animation set')
    for name,expected in companion['sha256'].items():
        if sha256((nora/name).read_bytes()).hexdigest()!=expected:
            raise RuntimeError('Nora source did not match manifest: '+name)
    if len(list((ROOT/'Raw/Formula').glob('SM_Formula_*.fbx')))!=8:
        raise RuntimeError('Missing Formula car assets')
    for texture in ('BC','ORM','E'):
        if not (ROOT/'Raw/Formula'/('T_Formula_'+texture+'.png')).is_file():
            raise RuntimeError('Missing Formula car texture')
    radio=ROOT/'Raw/Radio'
    records=(radio/'SHA256SUMS').read_text().splitlines()
    if len(records)!=3:raise RuntimeError("Expected three radio recordings")
    for line in records:
        checksum,name=line.split('  ',1)
        if sha256((radio/name).read_bytes()).hexdigest()!=checksum:
            raise RuntimeError('Radio source did not match manifest: '+name)
    for kind,version in [('Faces',b'TDF2'),('Islands',b'TDI6'),('Walks',b'TDW1'),('Sound',b'TDS1'),('Type',b'TDT1')]:
        with (ROOT/'Content/DriveData'/(kind+'.td')).open('rb') as data:
            if data.read(4)!=version:raise RuntimeError('Wrong game data version for '+kind)
    print('Checked five runtime banks and three original radio recordings.')
    print(f"Verified {len(spec['clips'])} supplied animations plus eight driving and sparring clips, {len(spec['lods'])} skeletal LODs, fleet and UI inputs.")

def expected_assets():
    yield 'AlMaryah/L_AlMaryah.umap'
    block=json.loads((ROOT/'Raw/Boulevard/Block.json').read_text())
    for name in block['meshes']:yield 'Boulevard/'+name+'.uasset'
    for name in block['textures']:yield 'Boulevard/'+Path(name).stem+'.uasset'
    for name in block['materials']+block['vehicle_materials']:yield 'Boulevard/M_MB_'+name+'.uasset'
    with gzip.open(ROOT/'Raw/Expansion/Districts.json.gz','rb') as f:
        districts=json.load(f)
    if len(districts['placements'])!=94 or districts['counts']['meshes']!=4122:
        raise RuntimeError('Incomplete district manifest')
    yield from districts['assets']
    for name in ('LS_Reem_to_42','LS_IslandTour','LS_Campus42','LS_EntranceWalks','LS_Street_to_Courtyard','LS_Desk_042'):
        yield 'AlMaryah/'+name+'.uasset'
    for name in ('BP_CoastalLight','BP_IslandGameMode','BP_IslandGuide','BP_IslandVisitor','BP_SlidingEntrance',
                 'BP_WaterfrontDirector','MPC_Waterfront','T_Campus','T_Controls','T_Locator','T_Waterfront'):
        yield 'IslandPlay/'+name+'.uasset'
    world=json.loads((ROOT/'Raw/Islands/World.json').read_text(encoding='utf-8'))
    for name,record in world['assets'].items():
        yield 'AlMaryah/Meshes/'+name+'.uasset'
    for name in world['materials']:
        yield 'AlMaryah/Materials/'+name+'.uasset'
    textures={spec[k] for spec in world['materials'].values() for k in ('base','norm','orm','glow') if k in spec}
    for name in sorted(textures):
        yield 'AlMaryah/Textures/'+Path(name).stem+'.uasset'
    yield 'AbdeljalilRealistic/Mesh/SK_AbdeljalilReal.uasset'
    yield 'AbdeljalilRealistic/Mesh/SK_AbdeljalilReal_Skeleton.uasset'
    yield 'Nora/Mesh/SK_Nora.uasset'
    yield 'Nora/Mesh/SK_Nora_Skeleton.uasset'
    yield 'Nora/SM_NoraSeat.uasset'
    companion=json.loads((ROOT/'Raw/Nora/Character.json').read_text())
    for key in companion['materials']:yield 'Nora/Materials/M_NR_'+key+'.uasset'
    for name in companion['sha256']:
        if name.startswith(('Textures/','Animation/')):
            yield 'Nora/'+str(Path(name).with_suffix('.uasset'))
    for key in ('Brogues','Cloth','Eyes','Face','Findings','Groom','Skin','Tailoring'):
        yield 'AbdeljalilRealistic/Materials/M_AJR_'+key+'.uasset'
    spec=json.loads((ROOT/'Raw/AbdeljalilRealistic/Unreal/Character.json').read_text())
    for filename in spec['sha256']:
        if filename.startswith(('Textures/','Animation/')):
            yield 'AbdeljalilRealistic/'+str(Path(filename).with_suffix('.uasset'))
    for name in ('Cockpit','Guard','Jab','Cross','Kick','Cover','Recoil','Recover'):
        yield 'Sparring/A_AJR_'+name+'.uasset'
    yield 'Abdeljalil/Mesh/SK_Abdeljalil.uasset'
    yield 'Abdeljalil/Mesh/SK_Abdeljalil_Skeleton.uasset'
    yield 'Abdeljalil/Materials/M_Abdeljalil.uasset'
    for key in ('BC','ORM','N'):
        yield 'Abdeljalil/Textures/T_Abdeljalil_'+key+'.uasset'
    for key in ('BC','ORM','E'):
        yield 'Fleet/T_Fleet_'+key+'.uasset'
        yield 'Collection/T_Collection_'+key+'.uasset'
        yield 'Formula/T_Formula_'+key+'.uasset'
    yield 'Formula/M_Formula.uasset'
    for key in ('0_Body','0_Far','1_Body','1_Far','2_Body','2_Far','Front','Rear'):
        yield 'Formula/SM_Formula_'+key+'.uasset'
    yield 'Collection/M_Collection.uasset'
    yield 'Fleet/M_Fleet.uasset'
    yield 'Fleet/M_RoadFX.uasset'
    yield 'Fleet/M_Promenade.uasset'
    yield 'Fleet/M_TintedGlass.uasset'
    yield 'Abdeljalil/Animation/A_Abdeljalil_Drive.uasset'
    for folder,dest,pattern in [('Vehicles','Fleet','SM*.fbx'),('Collection','Collection','SM*.fbx'),('Interface','Interface','T*.png'),
                                ('Abdeljalil/Animation','Abdeljalil/Animation','*.fbx')]:
        for p in (ROOT/'Raw'/folder).glob(pattern):yield dest+'/'+p.stem+'.uasset'

def missing():
    # Unreal writes a blank .umap at level creation, before placing the city.
    # A pending stage takes precedence even if all expected files exist.
    incomplete=[key+' (incomplete)' for key in STAGES
                if (STATUS/(key+'.pending')).exists() and not (STATUS/(key+'.done')).exists()]
    return incomplete+[rel for rel in expected_assets() if not (ROOT/'Content'/rel).is_file()]

def preserve_partial():
    """Only move trees the importer marked as newly created immediately before a failed stage."""
    folder=ROOT/'Saved/PreviousImports'/datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    for key,paths in STAGES.items():
        pending=STATUS/(key+'.pending')
        if not pending.exists() or (STATUS/(key+'.done')).exists():continue
        if json.loads(pending.read_text())!=paths:raise RuntimeError('Unknown import status in '+str(pending))
        folder.mkdir(parents=True,exist_ok=True)
        for rel in paths:
            content=ROOT/'Content'/rel
            if content.is_symlink():raise RuntimeError('Will not move a symlink at '+str(content))
            if content.exists():content.rename(folder/rel)
        if key=='AlMaryah':
            from island_cache import recover
            recover(ROOT,folder)
        pending.rename(folder/pending.name)
        print('Preserved files from incomplete import under',folder)

def build(root):
    script=root/BUILD
    command=[script] if WIN else ['bash',script]
    jobs=max(1,int(os.environ.get('TIDELINE_JOBS',min(4,os.cpu_count() or 1))))
    run(command+['TidelineEditor',HOST,'Development','-Project='+str(PROJECT),'-WaitMutex','-NoHotReloadFromIDE',
                 f'-MaxParallelActions={jobs}'])

def prepare(root,args):
    needed=missing()
    if not needed:return
    # The native level includes Blueprint actors and six authored sequences.
    # A geometry-only FBX import cannot restore those assets.
    waterfront=[p for p in needed if p.startswith(('Islands/','AlMaryah/','IslandPlay/','AlMaryah ('))]
    if waterfront:
        raise RuntimeError('Restore the missing Waterfront content from the project ZIP before building. Missing '+
                           ', '.join(waterfront[:5]))
    STATUS.mkdir(parents=True,exist_ok=True)
    preserve_partial()
    done=STATUS/'complete'
    done.unlink(missing_ok=True)
    # Full editor is needed by level and mesh subsystems, even with a null RHI.
    command=[root/EDITOR,PROJECT,'/Engine/Maps/Entry','-ExecutePythonScript='+str(ROOT/'Tools/Import.py'),
             '-NoSplash','-NoP4','-Unattended','-NoCrashReports','-NoSound','-NoLoadingScreen','-NoAnalytics','-NoMessaging',
             '-stdout','-FullStdOutLogOutput',
             '-abslog='+str(ROOT/'Saved/Logs/ContentImport.log')]
    if not args.render_import:command.append('-NullRHI')
    elif not WIN:command.extend(['-RenderOffscreen','-sm5'])
    run(command)
    if not done.exists() or missing():
        raise RuntimeError('Incomplete native asset import. Check Saved/Logs/ContentImport.log. Missing '+', '.join(missing()[:5]))

def verify(root):
    STATUS.mkdir(parents=True,exist_ok=True)
    passed=STATUS/'smoke.passed'
    passed.unlink(missing_ok=True)
    run([root/EDITOR,PROJECT,MAP,'-game','-NoSplash','-NoP4','-Unattended','-NoCrashReports','-NoSound','-NullRHI','-TideSmoke',
         '-stdout','-FullStdOutLogOutput','-abslog='+str(ROOT/'Saved/Logs/TidelineSmoke.log')],timeout=600)
    if not passed.is_file():raise RuntimeError('The UE runtime check did not pass. See Saved/Logs/TidelineSmoke.log')
    print(passed.read_text(encoding='utf-8-sig'))

def capture(command,extra,options):
    """Keep previous images separate so an old PNG cannot pass the current run."""
    movie=options.action=='film'
    timing=options.action=='benchmark'
    output=(Path(options.captures).expanduser().resolve() if options.captures
            else ROOT/'Saved'/('TidelineBenchmark' if timing else 'TidelineFilm' if movie else 'TidelineTour'))
    if output.exists() and any(output.iterdir()):
        output=output/datetime.now().strftime('%Y%m%d-%H%M%S-%f')
    output.mkdir(parents=True,exist_ok=True)
    args=['-TideBenchmark' if timing else '-TideFilm' if movie else '-TideTour','-TideTourPath='+str(output),
          '-NoP4','-NoSplash','-Unattended','-NoCrashReports','-NoSound','-NoAnalytics','-NoMessaging',
          '-Windowed','-ResX=1280','-ResY=720','-stdout','-FullStdOutLogOutput',
          '-abslog='+str(output/'render.log')]
    if not WIN:args+=['-RenderOffscreen','-sm5']
    if timing:args+=['-NoVSync']
    run(command+args+extra)
    if timing:
        import csv,statistics
        with (output/'frames.csv').open(encoding='utf-8-sig') as handle:
            samples=list(csv.DictReader(handle))
        values=sorted(float(sample['ms']) for sample in samples)
        if len(values)<10 or values[0]<=0:raise RuntimeError('Incomplete timing run')
        print('Scenes',', '.join(sorted(set(row['scene'] for row in samples))))
        print(f'{len(values)} frames, {1000/statistics.mean(values):.1f} FPS, '
              f'median {statistics.median(values):.1f} ms, 95th percentile {values[int(.95*len(values))]:.1f} ms.')
        return
    if movie:
        from film import encode
        encode(output,options.output)
        return
    if not (output/'tour.passed').is_file():
        raise RuntimeError('The render tour did not finish. See '+str(output))
    import struct,re
    count=int((output/'tour.passed').read_text(encoding='utf-8-sig').split()[0])
    if count<21:raise RuntimeError('Unexpected number of test scenes')
    images=sorted(output.glob('*.png'))
    if len(images)!=count:raise RuntimeError(f'Expected {count} captures, found {len(images)} under {output}')
    for i,path in enumerate(images):
        with path.open('rb') as stream:header=stream.read(24)
        if (not re.match(f'{i:02d}-',path.name) or header[:8]!=b'\x89PNG\r\n\x1a\n' or
            min(struct.unpack('>II',header[16:]))<240 or path.stat().st_size<15000):
            raise RuntimeError('Invalid capture '+str(path))
    print(f'Captured {count} scenes in {output}')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',nargs='?',choices=['check','find','install','setup','verify','editor','play','package','tour','film','benchmark','shortcut'],default='play')
    parser.add_argument('--zip',help='Official Unreal Editor ZIP from Epic for ./Unreal.sh install on Linux')
    parser.add_argument('--install-to',help='New directory for the Linux engine (default ~/.local/opt/UE_5.x.y)')
    parser.add_argument('--symbols',action='store_true',help='Keep full .debug and .pdb files when installing')
    parser.add_argument('--engine',help='Unreal Engine installation root, Engine directory or UnrealEditor executable')
    parser.add_argument('--render-import',action='store_true',help='Use GPU rendering for the initial editor import')
    parser.add_argument('--shipping',action='store_true',help='Make a Shipping build instead of Development')
    parser.add_argument('--archive',default=str(ROOT/'Releases/Unreal'),help='Destination for packaged game')
    parser.add_argument('--captures',help='Screenshot destination for a render tour or film')
    parser.add_argument('--output',help='MP4 filename for the recorded film')
    parser.add_argument('--packaged',help='Run the tour on this packaged Tideline.sh or Tideline.exe')
    opts,extra=parser.parse_known_args()
    if extra and extra[0]=='--':extra=extra[1:]
    if opts.action in ('editor','play','tour','film','benchmark') or opts.render_import:graphics()
    if opts.action in ('tour','film','benchmark') and opts.packaged:
        capture([Path(opts.packaged).expanduser().resolve()],extra,opts)
        return 0
    if opts.action=='check':
        source_checks()
        return 0
    root=engine_root(opts.engine)
    if opts.action=='install':
        if not root or opts.zip:
            from install_engine import install_linux
            root=install_linux(opts.zip,opts.install_to,opts.symbols)
        opts.action='verify'
    if not root:
        print('A Linux or Windows Unreal Editor installation is needed for the native build.\n'
              'Set UE_ROOT to the directory containing Engine or pass --engine /path/to/UE_5.6.\n'
              'Epic Linux downloads: https://www.unrealengine.com/linux then run ./Unreal.sh install.\n'
              'The prebuilt Linux companion runs with ./Play.sh.',file=sys.stderr)
        return 2
    print('Found',root/EDITOR)
    if opts.action=='find':return 0
    if opts.action=='shortcut':
        editor_shortcut(root)
        return 0
    if missing():source_checks()
    build(root)
    prepare(root,opts)
    if opts.action in ('tour','film','benchmark'):
        capture([root/EDITOR,PROJECT,MAP,'-game'],extra,opts)
        return 0
    if opts.action=='setup':return 0
    if opts.action in ('verify','package'):verify(root)
    if opts.action in ('verify',):return 0
    if opts.action=='package':
        command=[root/UAT] if WIN else ['bash',root/UAT]
        config='Shipping' if opts.shipping else 'Development'
        target=Path(opts.archive).expanduser().resolve()
        run(command+['BuildCookRun','-project='+str(PROJECT),'-nop4','-utf8output','-unattended','-platform='+HOST,'-AdditionalCookerOptions=-NoCrashReports',
            '-clientconfig='+config,'-build','-cook','-map='+MAP,'-stage','-pak','-iostore','-archive',
            '-archivedirectory='+str(target),*extra])
        if not any(target.rglob('Tideline.exe' if WIN else 'Tideline.sh')):
            raise RuntimeError('No packaged launcher found under '+str(target))
        if not WIN:
            import install_native
            game=install_native.prepare(install_native.locate(target))
            print('Launch with',game/'Play-Unreal.sh')
        print('Game archived in',target)
        return 0
    command=[root/EDITOR,PROJECT,MAP,'-NoP4','-NoCrashReports']
    if not WIN:
        command.append('-sm5')
        if not any(a.lower().startswith('-vulkanpresentmode=') for a in extra):
            command.append('-vulkanpresentmode=2')
    if opts.action=='play':command+=['-game','-windowed','-ResX=1440','-ResY=810']
    run(command+extra)
    return 0

if __name__=='__main__':
    try:sys.exit(main())
    except (OSError,RuntimeError,ValueError,subprocess.SubprocessError) as err:
        print('Native build stopped:',err,file=sys.stderr)
        sys.exit(1)
