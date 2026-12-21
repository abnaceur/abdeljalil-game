"""Execute once in the full editor, including via -ExecutePythonScript. No runtime Python."""
from pathlib import Path
import importlib.util
import json
import traceback
import unreal as u

ROOT=Path(__file__).resolve().parents[1]
SRC=ROOT/'Raw'
STATUS=ROOT/'Saved'/'TidelineImport'
STATUS.mkdir(parents=True,exist_ok=True)
LIB=u.EditorAssetLibrary
GRAPH=u.MaterialEditingLibrary
TOOLS=u.AssetToolsHelpers.get_asset_tools()

def include(name,source):
    spec=importlib.util.spec_from_file_location(name,source)
    module=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module

city=include('maryah',SRC/'Islands'/'Build_AlMaryah.py')
real=include('real',SRC/'AbdeljalilRealistic'/'Unreal'/'Import_AbdeljalilReal.py')
aj=include('abdeljalil',SRC/'Abdeljalil'/'Unreal'/'Import_Abdeljalil.py')
put=city.put

def verify(path,cls=None):
    obj=LIB.load_asset(path)
    if not obj or (cls and not isinstance(obj,cls)):
        raise RuntimeError('Missing or incorrect object '+path)
    return obj

def save(obj):
    if not LIB.save_loaded_asset(obj,False):
        raise RuntimeError('Save failed for '+obj.get_path_name())

def fleet_material(bank="Fleet",src="Vehicles"):
    # Use one physically based graph across the fleet. Instances control body paint and lights.
    folder='/Game/'+bank
    mat=TOOLS.create_asset('M_'+bank,folder,u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Could not create M_'+bank)
    put(mat,two_sided=True,used_with_instanced_static_meshes=True)
    prop=u.MaterialProperty
    sampler=u.MaterialSamplerType
    def node(kind,x,y,**kwargs):
        result=GRAPH.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        if not result:raise RuntimeError('Cannot create '+kind)
        return put(result,**kwargs)
    def wire(start,end,pin):
        src,output=start if isinstance(start,tuple) else (start,'')
        if not GRAPH.connect_material_expressions(src,output,end,pin):
            raise RuntimeError('Cannot wire '+pin+' on '+str(end))
    def op(opname,x,y,a,b):
        v=node(opname,x,y)
        wire(a,v,'A');wire(b,v,'B')
        return v
    def output(n,p,pin=''):
        if not GRAPH.connect_material_property(n,pin,p):raise RuntimeError('Material output '+str(p))
    textures=[]
    for i,key in enumerate(('BC','ORM','E')):
        texture=city.import_one(TOOLS,SRC/src/('T_'+bank+'_'+key+'.png'),folder,u.Texture2D)
        put(texture,compression_settings=(u.TextureCompressionSettings.TC_MASKS if i else u.TextureCompressionSettings.TC_DEFAULT),srgb=i==0)
        save(texture)
        textures.append(node('TextureSample',-1740,-700+510*i,texture=texture,
                             sampler_type=sampler.SAMPLERTYPE_MASKS if i else sampler.SAMPLERTYPE_COLOR))
    color,mask,emission=textures
    paint=node('VectorParameter',-1540,-1024,parameter_name='Paint',default_value=u.LinearColor(1,.16,.034,1))
    tinted=op('Multiply',-1230,-770,color,paint)
    base=op('LinearInterpolate',-895,-475,color,tinted)
    wire((mask,'R'),base,'Alpha')
    output(base,prop.MP_BASE_COLOR)
    output(mask,prop.MP_ROUGHNESS,'G')
    output(mask,prop.MP_METALLIC,'B')
    brake=node('ScalarParameter',-1510,860,parameter_name='Brake',default_value=0.)
    lights=node('ScalarParameter',-1510,1040,parameter_name='Lights',default_value=0.)
    stop=op('Multiply',-1190,280,(emission,'R'),brake)
    beam=op('Multiply',-1190,565,(emission,'G'),lights)
    radiance=op('Add',-675,443,op('Add',-922,443,stop,beam),(emission,'B'))
    output(op('Multiply',-378,298,color,radiance),prop.MP_EMISSIVE_COLOR)
    GRAPH.recompile_material(mat)
    save(mat)
    return mat

def formula():
    mat=fleet_material('Formula','Formula')
    paths=sorted((SRC/'Formula').glob('SM_Formula_*.fbx'))
    if len(paths)!=8:raise RuntimeError('Missing Formula car meshes')
    for path in paths:
        mesh=city.import_one(TOOLS,path,'/Game/Formula',u.StaticMesh,True)
        if mesh.get_name()!=path.stem:raise RuntimeError('Incorrect name for '+str(path))
        mesh.set_material(0,mat)
        save(mesh)

def fleet_glass():
    glass=TOOLS.create_asset("M_TintedGlass","/Game/Fleet",u.Material,u.MaterialFactoryNew())
    put(glass,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,used_with_instanced_static_meshes=True,two_sided=False)
    prop=u.MaterialProperty
    for y,target,values in [(-320,prop.MP_BASE_COLOR,(.052,.1,.143)),(20,prop.MP_EMISSIVE_COLOR,(.005,.015,.026)),
                            (320,prop.MP_OPACITY,(.58,))]:
        if len(values)==1:
            node=put(GRAPH.create_material_expression(glass,u.MaterialExpressionConstant,-415,y),r=values[0])
        else:
            node=put(GRAPH.create_material_expression(glass,u.MaterialExpressionConstant3Vector,-415,y),
                     constant=u.LinearColor(*values,1.))
        if not GRAPH.connect_material_property(node,'',target):raise RuntimeError('Could not build window shading')
    GRAPH.recompile_material(glass)
    save(glass)
    return glass

def particles():
    fx=TOOLS.create_asset("M_RoadFX","/Game/Fleet",u.Material,u.MaterialFactoryNew())
    put(fx,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True)
    source=GRAPH.create_material_expression(fx,u.MaterialExpressionVertexColor,-350,30)
    for pin,out in [("",u.MaterialProperty.MP_EMISSIVE_COLOR),("A",u.MaterialProperty.MP_OPACITY)]:
        if not GRAPH.connect_material_property(source,pin,out):raise RuntimeError("Vertex colour input failed")
    GRAPH.recompile_material(fx)
    save(fx)

def fleet():
    particles()
    material=TOOLS.create_asset("M_Promenade","/Game/Fleet",u.Material,u.MaterialFactoryNew())
    put(material,two_sided=True)
    colors=GRAPH.create_material_expression(material,u.MaterialExpressionVertexColor,-360,-180)
    roughness=put(GRAPH.create_material_expression(material,u.MaterialExpressionConstant,-351,43),r=.79)
    for source,output in [(colors,u.MaterialProperty.MP_BASE_COLOR),(roughness,u.MaterialProperty.MP_ROUGHNESS)]:
        if not GRAPH.connect_material_property(source,'',output):raise RuntimeError("Pedestrian material input failed")
    GRAPH.recompile_material(material)
    save(material)
    mat=fleet_material()
    glass=fleet_glass()
    paths=sorted((SRC/'Vehicles').glob('SM_*.fbx'))
    assert len(paths)==17
    for path in paths:
        mesh=city.import_one(TOOLS,path,'/Game/Fleet',u.StaticMesh,True)
        if mesh.get_name()!=path.stem:raise RuntimeError('Unexpected vehicle asset name '+mesh.get_name())
        mesh.set_material(0,mat)
        if path.stem.endswith(('_Body','_Left','_Right')):
            if len(mesh.get_editor_property("static_materials"))<2:
                raise RuntimeError("Missing second material slot for "+path.stem)
            mesh.set_material(1,glass)
        save(mesh)
    for path in sorted((SRC/'Interface').glob('T_*.png')):
        img=city.import_one(TOOLS,path,'/Game/Interface',u.Texture2D)
        put(img,compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,srgb=True,
            never_stream=True,mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP)
        save(img)
    for tex in ('T_Dials','T_Chart','T_Islands'):verify('/Game/Interface/'+tex,u.Texture2D)

def collection():
    mat=fleet_material("Collection","Collection")
    glass=verify('/Game/Fleet/M_TintedGlass',u.Material)
    paths=sorted((SRC/'Collection').glob('SM_*.fbx'))
    if len(paths)!=33:raise RuntimeError("Missing Collection meshes")
    for path in paths:
        mesh=city.import_one(TOOLS,path,'/Game/Collection',u.StaticMesh,True)
        if mesh.get_name()!=path.stem:raise RuntimeError('Incorrect name for '+str(path))
        mesh.set_material(0,mat)
        if path.stem.startswith('SM_Entry_') or path.stem.endswith(('_Body','_Left','_Right')):
            if len(mesh.get_editor_property('static_materials'))<2:
                raise RuntimeError('Missing glass on '+path.stem)
            mesh.set_material(1,glass)
        save(mesh)

def sparring():
    skeleton=verify('/Game/AbdeljalilRealistic/Mesh/SK_AbdeljalilReal',u.SkeletalMesh).get_editor_property('skeleton')
    for path in sorted((SRC/'AbdeljalilRealistic'/'Sparring').glob('A_AJR_*.fbx')):
        options=real.fbx_options(skeleton)
        put(options,override_animation_name=path.stem)
        clip=real.import_file('Sparring/'+path.name,'/Game/Sparring',u.AnimSequence,options)
        if clip.get_editor_property('skeleton')!=skeleton:raise RuntimeError('Incorrect skeleton '+path.name)
        put(clip,enable_root_motion=False)
        save(clip)
        verify('/Game/Sparring/'+path.stem,u.AnimSequence)

def nora_material(actor,tag):
    name='M_NR_'+tag
    mat=TOOLS.create_asset(name,'/Game/Nora/Materials',u.Material,u.MaterialFactoryNew())
    if not mat:raise RuntimeError('Could not create '+name)
    put(mat,two_sided=True,used_with_skeletal_mesh=True,used_with_morph_targets=True)
    if tag=='Hair':put(mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.388)
    fmt=u.TextureCompressionSettings
    sampler=u.MaterialSamplerType
    prop=u.MaterialProperty
    for kind,compression,sample,y,links in [
        ('BaseColor',fmt.TC_DEFAULT,sampler.SAMPLERTYPE_COLOR,-465,[('RGB',prop.MP_BASE_COLOR)]),
        ('ORM',fmt.TC_MASKS,sampler.SAMPLERTYPE_MASKS,-92,
         [('R',prop.MP_AMBIENT_OCCLUSION),('G',prop.MP_ROUGHNESS),('B',prop.MP_METALLIC)]),
        ('Normal_DX',fmt.TC_NORMALMAP,sampler.SAMPLERTYPE_NORMAL,282,[('RGB',prop.MP_NORMAL)])]:
        tex=actor.import_file(f'Textures/NR_{tag}_{kind}.png','/Game/Nora/Textures',u.Texture2D)
        put(tex,compression_settings=compression,srgb=kind=='BaseColor')
        save(tex)
        node=GRAPH.create_material_expression(mat,u.MaterialExpressionTextureSample,-620,y)
        put(node,texture=tex,sampler_type=sample)
        if kind=='BaseColor' and tag=='Hair':links.append(('A',prop.MP_OPACITY_MASK))
        for output,target in links:
            if not GRAPH.connect_material_property(node,output,target):
                raise RuntimeError(f'Could not connect {tag} {kind} {output}')
    actor.scalar(mat,.19 if tag=='Hair' else .32,prop.MP_SPECULAR,-340,76)
    GRAPH.recompile_material(mat)
    save(mat)
    return mat

def nora():
    # Same centimetre / forward-axis FBX conventions, independent skeleton.
    actor=include('nora',SRC/'AbdeljalilRealistic/Unreal/Import_AbdeljalilReal.py')
    actor.PACKAGE=SRC/'Nora'
    spec=json.loads((actor.PACKAGE/'Character.json').read_text())
    actor.SPEC={'lods':[{'file':'Mesh/SK_Nora'+suffix+'.fbx'} for suffix in ('','_LOD1','_LOD2')]}
    options=put(actor.fbx_options(),create_physics_asset=False)
    mesh=actor.import_file('Mesh/SK_Nora.fbx','/Game/Nora/Mesh',u.SkeletalMesh,options)
    actor.import_lods(mesh)
    skeleton=mesh.get_editor_property('skeleton')
    if not skeleton or not skeleton.get_path_name().startswith('/Game/Nora/Mesh/'):
        raise RuntimeError('Expected an independent skeleton for Nora')
    save(skeleton)
    slots=list(mesh.get_editor_property('materials'))
    tags=[str(slot.get_editor_property('material_slot_name')).removeprefix('M_NR_') for slot in slots]
    if sorted(tags)!=sorted(spec['materials']):raise RuntimeError('Unexpected Nora materials '+str(tags))
    for tag,slot in zip(tags,slots):put(slot,material_interface=nora_material(actor,tag))
    put(mesh,materials=slots)
    save(mesh)
    for key in spec['clips']:
        name='A_NR_'+key
        options=put(actor.fbx_options(skeleton),override_animation_name=name)
        clip=actor.import_file('Animation/'+name+'.fbx','/Game/Nora/Animation',u.AnimSequence,options)
        if clip.get_editor_property('skeleton')!=skeleton:raise RuntimeError('Incorrect Nora skeleton '+name)
        if abs(clip.get_editor_property('sequence_length')-(spec['clips'][key]-1)/spec['fps'])>.5/spec['fps']:
            raise RuntimeError('Incorrect timing for '+name)
        put(clip,enable_root_motion=False)
        save(clip)
        verify('/Game/Nora/Animation/'+name,u.AnimSequence)
    save(skeleton)
    seat=city.import_one(TOOLS,actor.PACKAGE/'SM_NoraSeat.fbx','/Game/Nora',u.StaticMesh,True)
    seat.set_material(0,verify('/Game/Fleet/M_Fleet',u.Material))
    save(seat)

def person():
    path=aj.import_character()
    if path!='/Game/Abdeljalil':raise RuntimeError('Unexpected destination '+path)
    rig=verify(path+'/Mesh/SK_Abdeljalil',u.SkeletalMesh)
    skeleton=rig.get_editor_property('skeleton')
    options=aj.fbx_options(skeleton)
    put(options,override_animation_name='A_Abdeljalil_Drive')
    driver=aj.import_file('Driver/A_Abdeljalil_Drive.fbx',path+'/Animation',u.AnimSequence,options)
    if driver.get_editor_property('skeleton')!=skeleton:raise RuntimeError("Incorrect steering skeleton")
    put(driver,enable_root_motion=False)
    save(driver)
    verify(path+'/Animation/A_Abdeljalil_Drive',u.AnimSequence)
    verify(path+'/Materials/M_Abdeljalil',u.Material)
    for key in aj.SPEC['clips']:
        verify(path+'/Animation/A_Abdeljalil_'+key,u.AnimSequence)

def boulevard():
    module=include('boulevard_import',ROOT/'Tools/ImportBoulevard.py')
    module.build(SRC/'Boulevard',city,save,verify)

def run():
    ed=u.get_editor_subsystem(u.UnrealEditorSubsystem)
    # Classic FBX importer honours the authored UCX, centimetre and skeleton conventions.
    u.SystemLibrary.execute_console_command(ed.get_editor_world(),'Interchange.FeatureFlags.Import.FBX 0')
    for stage,paths,work in [('Abdeljalil',['Abdeljalil'],person),('Fleet',['Fleet','Interface'],fleet),
                             ('AbdeljalilRealistic',['AbdeljalilRealistic'],real.import_character),
                             ('Sparring',['Sparring'],sparring),
                             ('Collection',['Collection'],collection),('Nora',['Nora'],nora),
                             ('Formula',['Formula'],formula),('Boulevard',['Boulevard'],boulevard)]:
        done=STATUS/(stage+'.done')
        if done.is_file() and all(LIB.does_directory_exist('/Game/'+x) for x in paths):
            u.log('[Tideline] Reusing '+stage)
            continue
        for path in paths:
            if LIB.does_directory_exist('/Game/'+path):
                raise RuntimeError('Preserving existing /Game/'+path+'. See the project README for resuming an interrupted import.')
        (STATUS/(stage+'.pending')).write_text(json.dumps(paths))
        work()
        done.write_text('ok')
        (STATUS/(stage+'.pending')).unlink(missing_ok=True)
    (STATUS/'complete').write_text('ok')
    u.log('[Tideline] COMPLETE. Character, cars and interface imported. Waterfront content preserved.')

if __name__=='__main__':
    try:run()
    except Exception:
        u.log_error(traceback.format_exc())
        raise
