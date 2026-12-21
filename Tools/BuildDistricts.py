"""Assemble the verified eastern districts in the Tideline level in UE 5.6.
Based on the supplied island builder, using a frozen placement manifest.
Re-running replaces the previous eastern actors without duplicating the west.
"""
import json, math, sys
from collections import Counter,defaultdict
from pathlib import Path
import unreal as ue
SRC=Path(__file__).resolve().parent
ROOT=SRC.parent
sys.path.insert(0,str(SRC))
from districts import LAYOUT, RAW, key_for, read
from IslandFinishes import prepare_murals
assert Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).resolve()==ROOT
DATA=read(LAYOUT)
LOG=ROOT/'Saved/Logs'
LIB=ue.EditorAssetLibrary
ACT=ue.get_editor_subsystem(ue.EditorActorSubsystem)
LVL=ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ED=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
SUB=ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
SUBLIB=ue.SubobjectDataBlueprintFunctionLibrary
ST=ue.ComponentMobility.STATIC
MARK='EasternIslands'
def log(*args):print('ISLAND_BUILD',*args,flush=True)
def store(f,d):f.write_text(json.dumps(d,ensure_ascii=False,indent=1),encoding='utf8')
def put(obj,**values):
    for k,v in values.items():obj.set_editor_property(k,v)
    return obj
def location(p):return ue.Vector(float(p[0])*100,-float(p[1])*100,float(p[2])*100)
def rot(a):return ue.Rotator(yaw=-math.degrees(a))
def xf(p):
    return ue.Transform(location=location(p),rotation=rot(p[3]),scale=ue.Vector(*p[4:]))
def distance(a,b):return max(abs(a.x-b.x),abs(a.y-b.y),abs(a.z-b.z))
def spawn(name,code,group,cls,p):
    a=ACT.spawn_actor_from_class(cls,location(p),rot(0))
    if not a:raise RuntimeError(name)
    a.set_actor_label(name)
    a.set_folder_path('Eastern islands/'+code+'/'+group.replace(' • ','/'))
    put(a,tags=[MARK,'Area_'+code])
    assert distance(a.get_actor_location(),location(p))<.25,name
    return a
def attach(host,cls):
    handles=SUB.k2_gather_subobject_data_for_instance(host)
    params=ue.AddNewSubobjectParams(parent_handle=handles[0],new_class=cls)
    handle,reason=SUB.add_new_subobject(params)
    if not SUBLIB.is_handle_valid(handle):raise RuntimeError(str(reason))
    c=SUBLIB.get_associated_object(SUBLIB.get_data(handle))
    assert isinstance(c,cls)
    return c
def load(code,key):
    path=('/Game/AlMaryah/Meshes/'+key if key.startswith('SM_AM_') else '/Game/Islands/Meshes/'+code+'/SM_EI_'+key)
    obj=LIB.load_asset(path)
    if not obj:raise LookupError(path)
    return obj
def setup(c,sm,solid,shadow):
    c.set_mobility(ST)
    c.set_static_mesh(sm)
    c.set_collision_profile_name('BlockAll' if solid else 'NoCollision')
    c.set_cast_shadow(shadow)
    assert c.get_editor_property('static_mesh')==sm,sm
def single(code,key,r):
    sm=load(code,key)
    a=spawn(key,code,r['group'],ue.StaticMeshActor,r['pivot'])
    c=a.get_editor_property('static_mesh_component')
    setup(c,sm,r['collision']!='none',r['shadow'])
    if r['range']>0:c.set_cull_distance(float(r['range']*100))
    movement=r.get('moving')
    if movement:
        assert distance(location(r['pivot']),location(movement['anchor']))<.01
        c.set_mobility(ue.ComponentMobility.MOVABLE)
        motion=attach(a,ue.RotatingMovementComponent)
        speed=ue.Rotator(yaw=-float(movement['yaw']))
        put(motion,rotation_rate=speed,rotation_in_local_space=False,auto_activate=True)
        assert abs(motion.get_editor_property('rotation_rate').yaw-speed.yaw)<.001
        log('Rotor',key,speed.yaw)
def cluster(code,key,items,props,old):
    k=key_for(key,props);sm=load('Props',k)
    if k.startswith('SM_AM_'):
        rec=old[k]
        solid=bool(rec['hulls']);shadow=True
        size=max(b-a for a,b in zip(*rec['bounds_m']))
        limit=410 if size<3 else 820 if size<7 else 1280
    else:
        rec=props[k]
        solid=rec['collision']!='none';shadow=rec['shadow']
        limit=rec['range']
    bins=defaultdict(list)
    for p in items:bins[(math.floor(p[0]/1900),math.floor(p[1]/1900))].append(p)
    for (i,j),rows in bins.items():
        label='ISM_'+code+'_'+key+'_'+str(i+50)+'_'+str(j+50)
        pivot=tuple(sum(r[u] for r in rows)/len(rows)for u in range(3))
        a=spawn(label,code,'Repeated elements/'+key,ue.Actor,pivot)
        c=attach(a,ue.InstancedStaticMeshComponent)
        root=a.get_editor_property('root_component')
        if root:root.set_mobility(ST)
        setup(c,sm,solid,shadow)
        if limit>0:c.set_cull_distances(int(86*limit),int(100*limit))
        c.add_instances([xf(x) for x in rows],True,True,False)
        assert c.get_instance_count()==len(rows),label
        for ix in {0,len(rows)//2,len(rows)-1}:
            t=c.get_instance_transform(ix,True)
            assert distance(t.translation,location(rows[ix]))<.3,label
            assert distance(t.scale3d,ue.Vector(*rows[ix][4:]))<.002,label
    return len(bins)
def luminaire(code,i,p):
    pos,color,power,radius,draw,evening,cone=p
    a=spawn('Light_'+code+'_%04d'%i,code,'Evening' if evening else 'Interior light',ue.PointLight,pos)
    if evening:put(a,tags=[MARK,'Area_'+code,'IslandEvening'])
    c=a.get_component_by_class(ue.PointLightComponent)
    c.set_mobility(ue.ComponentMobility.MOVABLE)
    c.set_intensity_units(ue.LightUnits.LUMENS)
    c.set_attenuation_radius(radius*100.)
    c.set_light_color(ue.LinearColor(*color,1.))
    c.set_intensity(float(power))
    c.set_cast_shadows(False)
    put(c,max_draw_distance=draw*100.,max_distance_fade_range=draw*21.,source_radius=14.)
def trim_legacy_furniture():
    pins=read(RAW/'ReplacedStreetProps.json')
    seen=0
    for a in ACT.get_all_level_actors():
        if MARK in [str(t) for t in a.get_editor_property("tags")]:continue
        c=a.get_component_by_class(ue.StaticMeshComponent)
        if not c:continue
        mesh=c.get_editor_property("static_mesh")
        if not mesh:continue
        for pin in pins:
            if mesh.get_name()!=pin['asset']:continue
            p=ue.Vector(*pin['position'])
            if not isinstance(c,ue.InstancedStaticMeshComponent):
                if isinstance(a,ue.StaticMeshActor) and distance(c.get_world_location(),p)<.55:
                    assert ACT.destroy_actor(a)
                    seen+=1
                continue
            for i in reversed(range(c.get_instance_count())):
                if distance(c.get_instance_transform(i,True).translation,p)<.55:
                    a.modify();c.modify()
                    assert c.remove_instance(i)
                    seen+=1
    log("Superseded street props",seen)
def clean():
    retired=set(read(RAW/'RetiredBackdrop.json'))
    found=Counter()
    prior=[]
    for a in ACT.get_all_level_actors():
        ats=set(str(t) for t in a.get_editor_property('tags'))
        if MARK in ats:
            prior.append(a)
        elif isinstance(a,ue.StaticMeshActor):
            m=a.get_editor_property('static_mesh_component').get_editor_property('static_mesh')
            key=m.get_name().removeprefix('SM_AM_') if m else ''
            if key in retired:found[key]+=1;prior.append(a)
    if found:assert set(found)==retired,(found,retired-set(found))
    log('Replacing',len(prior),'including',len(found),'backdrop tiles')
    if prior:assert ACT.destroy_actors(prior)
    trim_legacy_furniture()
def place(names):
    clean()
    props=DATA['shared']
    old=read(ROOT/'Raw/Islands/World.json')['assets']
    for code in sorted(names):
        d=DATA['placements'][code]
        log('Start',code,len(d['assets']))
        for k,r in d['assets'].items():single(code,k,r)
        groups=0;n=0
        for k,v in d['instances'].items():
            groups+=cluster(code,k,v,props,old);n+=len(v)
        for i,p in enumerate(d['lamps']):luminaire(code,i,p)
        log('Placed',code,len(d['assets']),groups,n,len(d['lamps']))
    ue.SystemLibrary.collect_garbage()
def inspect(out):
    result=defaultdict(Counter)
    actors=ACT.get_all_level_actors()
    for a in actors:
        ts={str(t) for t in a.get_editor_property('tags')}
        if MARK not in ts:continue
        key=next(t[5:] for t in ts if t.startswith('Area_'))
        r=result[key]
        if isinstance(a,ue.StaticMeshActor):
            c=a.get_editor_property('static_mesh_component')
            sm=c.get_editor_property('static_mesh')
            assert sm,a.get_actor_label()
            assert sm.get_name()=='SM_EI_'+a.get_actor_label(),a.get_actor_label()
            r['surfaces']+=1
        elif isinstance(a,ue.PointLight):r['lights']+=1
        else:
            c=a.get_component_by_class(ue.InstancedStaticMeshComponent)
            assert c and c.get_editor_property('static_mesh') and c.get_instance_count()>0,a.get_actor_label()
            r['groups']+=1;r['instances']+=c.get_instance_count()
    check=dict(actors=len(actors),districts=result)
    store(LOG/(out+'.json'),check)
    log('Inspected',len(actors),len(result),sum((r for r in result.values()),Counter()))

    assert set(result)==set(DATA['placements'])
    for name,count in sum(result.values(),Counter()).items():
        assert count==DATA['counts'][name],(name,count,DATA['counts'][name])

def main():
    ue.SystemLibrary.execute_console_command(ED.get_editor_world(),'Module Load BinkAudioDecoder')
    prepare_murals()
    assert LVL.load_level('/Game/AlMaryah/L_AlMaryah')
    log('Opened',len(ACT.get_all_level_actors()))
    place(DATA['placements'])
    inspect('IslandAssembly')
    assert LVL.save_current_level(),'Save failed'
    log('Saved')

if __name__=='__main__':main()
