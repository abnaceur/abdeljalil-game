"""Recheck authored walking and driving routes against the saved Unreal level."""
import sys, math, json
from collections import Counter
from pathlib import Path
import unreal as ue

sys.path.insert(0,str(Path(__file__).resolve().parent))
from districts import LAYOUT, ROOT, RAW, read, samples

def inspect_props():
    actors=ue.get_editor_subsystem(ue.EditorActorSubsystem)
    pins=read(RAW/'ReplacedStreetProps.json')
    positions={p['asset']:ue.Vector(*p['position']) for p in pins}
    possible={}
    for a in actors.get_all_level_actors():
        if 'EasternIslands' in [str(t) for t in a.get_editor_property('tags')]:continue
        for c in a.get_components_by_class(ue.StaticMeshComponent):
            m=c.get_editor_property('static_mesh')
            if not m or m.get_name() not in positions:continue
            k=m.get_name()
            coords=[c.get_world_location()]
            if isinstance(c,ue.InstancedStaticMeshComponent):
                coords=[c.get_instance_transform(i,True).translation for i in range(c.get_instance_count())]
            for v in coords:
                dist=math.dist((v.x,v.y,v.z),tuple(positions[k].to_tuple()))
                if k not in possible or dist<possible[k][0]:possible[k]=(dist,a.get_actor_label(),v.to_tuple())
    print('NEAREST_LEGACY',possible)
    return possible

def main():
    ed=ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    ue.SystemLibrary.execute_console_command(ed.get_editor_world(),'Module Load BinkAudioDecoder')
    assert ue.get_editor_subsystem(ue.LevelEditorSubsystem).load_level('/Game/AlMaryah/L_AlMaryah')
    world=ed.get_editor_world()
    assert ue.TideGameMode.prepare_island_survey(world)
    source=read(LAYOUT)
    failures=[]
    paths=Counter()
    for code,name,kind,(x,y,z) in samples(source['placements']):
        v=ue.Vector(100*x,-100*y,100*z+(102 if kind=='stop' else 122))
        h=ue.SystemLibrary.capsule_trace_single(world,v,v-ue.Vector(0,0,170),32.,90.,
                    ue.TraceTypeQuery.TRACE_TYPE_QUERY1,False,[],ue.DrawDebugTrace.NONE,True)
        paths[code,name]+=1
        if not h:
            failures.append([code,name,x,y,z,'no floor'])
            continue
        hit,embedded,_,_,_,p,_,normal,_,actor,*rest=h.to_tuple()
        dz=p.z*.01-z
        fault=('no floor' if not hit else 'embedded' if embedded else 'slope' if normal.z<.68
               else 'level' if dz<(-.33 if kind=='stop' else -.40) or dz>.35 else '')
        if fault:failures.append([code,name,x,y,z,fault,actor.get_actor_label() if actor else '',dz])
    old=inspect_props()
    summary=dict(paths=len(paths),samples=sum(paths.values()),faults=len(failures),issues=failures)
    (ROOT/'Saved/Logs/IslandRoutes.json').write_text(json.dumps(summary,ensure_ascii=False))
    print('ISLAND_ROUTES',len(paths),sum(paths.values()),'faults',len(failures),failures[:2])
    assert not failures
    assert all(row[0]>1.0 for row in old.values()),old

if __name__=='__main__':main()
