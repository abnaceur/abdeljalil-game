"""Add the N key evening preset to a newly built daytime waterfront.

The delivered level already includes this setup. Run only on a fresh copy of
the project's daytime build with its original materials and IslandPlay assets.
Both the level and affected materials are saved. A second run checks the links.
"""
import json
from pathlib import Path

import unreal as ue


HERE = Path(__file__).resolve().parent
LIB = ue.EditorAssetLibrary
GRAPH = ue.MaterialEditingLibrary
LIGHTS = "/Game/IslandPlay/BP_CoastalLight"
PARAMS = "/Game/IslandPlay/MPC_Waterfront"
MAP = json.loads((HERE / "World.json").read_text(encoding="utf8"))
EXTRA = json.loads((HERE / "Evening.json").read_text(encoding="utf8"))["lights"]
LAMPS = MAP["dusk_lights"] + EXTRA
EMISSION = {k:v for k,v in MAP["materials"].items() if "glow" in v}
ENV = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
LEVEL = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
DATA = LIB.load_asset(PARAMS)
RIG = LIB.load_blueprint_class(LIGHTS)


def must(value, text):
    if not value:
        raise RuntimeError(text)


def settings(obj, **values):
    for name, value in values.items():
        obj.set_editor_property(name, value)
    return obj


def emissive(mat):
    output = GRAPH.get_material_property_input_node(mat, ue.MaterialProperty.MP_EMISSIVE_COLOR)
    must(isinstance(output,ue.MaterialExpressionMultiply), mat.get_name()+" emissive output")
    _, strength = GRAPH.get_inputs_for_material_expression(mat,output)
    return output, strength


def windows(mat, spec):
    out, power = emissive(mat)
    if isinstance(power, ue.MaterialExpressionLinearInterpolate):
        return
    must(isinstance(power,ue.MaterialExpressionScalarParameter), "Original lighting parameter missing")
    must(str(power.get_editor_property("parameter_name"))=="LightStrength", "Lighting was modified")
    must(abs(power.get_editor_property("default_value")-spec["emission"])<.0001,"Build in daylight first")

    def node(cls, x, y, **k):
        return settings(GRAPH.create_material_expression(mat, cls, x, y), **k)

    # Keep the signed day values and editable dusk overrides on every material.
    dusk = node(ue.MaterialExpressionScalarParameter,-918,1237,parameter_name="EveningStrength",
                default_value=float(spec["night"]))
    mix = node(ue.MaterialExpressionCollectionParameter,-918,1549,collection=DATA,parameter_name="Dusk")
    blend = node(ue.MaterialExpressionLinearInterpolate,-381,1148)
    for source, end, pin in [(power,blend,"A"),(dusk,blend,"B"),(mix,blend,"Alpha"),(blend,out,"B")]:
        must(GRAPH.connect_material_expressions(source,"",end,pin),"Material input "+pin)
    GRAPH.recompile_material(mat)
    must(LIB.save_loaded_asset(mat,False),"Saving "+mat.get_name())


def verify_material(mat, spec):
    _, power=emissive(mat)
    must(isinstance(power, ue.MaterialExpressionLinearInterpolate),mat.get_name()+" emission link")
    day,dusk,weight=GRAPH.get_inputs_for_material_expression(mat,power)
    for parameter,field in ((day,"emission"),(dusk,"night")):
        must(abs(parameter.get_editor_property("default_value")-spec[field])<.0001,
             mat.get_name()+" "+field)
    must(isinstance(weight,ue.MaterialExpressionCollectionParameter) and
         weight.get_editor_property("collection")==DATA and
         str(weight.get_editor_property("parameter_name"))=="Dusk",mat.get_name()+" collection reference")


def add_fixture(parent, it):
    stadium="pitch" in it
    cls=ue.SpotLight if stadium else ue.PointLight
    obj=ACTORS.spawn_actor_from_class(cls,ue.Vector(*it["position"]),
                                    ue.Rotator(roll=0,pitch=it.get("pitch",0),yaw=it.get("yaw",0)))
    obj.set_actor_label(it["name"])
    obj.set_folder_path("Al Maryah/90 Lighting/Evening")
    comp=obj.get_component_by_class(ue.SpotLightComponent if stadium else ue.PointLightComponent)
    comp.set_mobility(ue.ComponentMobility.MOVABLE)
    comp.set_intensity_units(ue.LightUnits.LUMENS)
    comp.set_attenuation_radius(it["radius"])
    comp.set_light_color(ue.LinearColor(*it["color"],1.))
    comp.set_intensity(it["lumens"])
    comp.set_cast_shadows(False)
    reach=float(it.get("distance",23700.))
    settings(comp,max_draw_distance=reach,max_distance_fade_range=reach*.21)
    if stadium:
        comp.set_outer_cone_angle(44.)
        comp.set_inner_cone_angle(23.)
    keep=ue.AttachmentRule.KEEP_WORLD
    obj.attach_to_actor(parent,"None", keep, keep, keep, False)
    must(obj.get_attach_parent_actor()==parent,"Could not attach "+it["name"])
    return obj


def add_to_level():
    world=ENV.get_editor_world()
    name=world.get_path_name().split(".")[0]
    must(name.endswith("/L_AlMaryah") and name.startswith("/Game/AlMaryah"),
         "Load the game level first.")
    parent=name.rsplit("/",1)[0]
    must(DATA and RIG,"Install the IslandPlay assets before adding lighting")
    actors=ACTORS.get_all_level_actors()
    by_label={a.get_actor_label():a for a in actors}
    rig=next((a for a in actors if a.get_class()==RIG),None)
    sun=by_label["Sun"]
    sky=by_label["Sky reflection"]
    fog=by_label["Sea haze"]
    refs=dict(SunPivot=sun,SunLamp=sun.get_component_by_class(ue.DirectionalLightComponent),
              Reflection=sky.get_component_by_class(ue.SkyLightComponent),
              SeaHaze=fog.get_component_by_class(ue.ExponentialHeightFogComponent))
    mats={k:LIB.load_asset(parent+"/Materials/"+k) for k in EMISSION}
    if not rig:
        must(not any(p["name"] in by_label for p in LAMPS),"Existing dusk lights. Use a daytime copy.")
        must(abs(refs["SunLamp"].get_editor_property("intensity")-11.5)<.01,"Use the original afternoon sun")
        rig=ACTORS.spawn_actor_from_class(RIG,ue.Vector(0,0,0),ue.Rotator())
        rig.set_actor_label("Waterfront evening")
        rig.set_folder_path("Al Maryah/90 Lighting")
        settings(rig,tags=["IslandLightControl"],**refs)
        root=rig.get_editor_property("root_component")
        must(root,"Light controller needs a scene root")
        root.set_mobility(ue.ComponentMobility.MOVABLE)
        for k,mat in mats.items():
            windows(mat,EMISSION[k])
        for p in LAMPS:
            by_label[p["name"]]=add_fixture(rig,p)
        root.set_visibility(False,True)
        must(LEVEL.save_current_level(),"Could not save the evening controls")
    for k,o in refs.items():
        must(rig.get_editor_property(k)==o,"Broken lighting reference "+k)
    for k,mat in mats.items():
        verify_material(mat,EMISSION[k])
    for p in LAMPS:
        obj=by_label[p["name"]]
        component=obj.get_component_by_class(ue.PointLightComponent)
        must(component and obj.get_attach_parent_actor()==rig,p["name"]+" parent")
        must(not component.get_editor_property("visible"),p["name"]+" must start off")
        must(abs(component.get_editor_property("intensity")-p["lumens"])<.01,p["name"]+" intensity")
        actual=obj.get_actor_location()
        must(max(abs(a-b)for a,b in zip((actual.x,actual.y,actual.z),p["position"]))<.4,p["name"]+" position")
    print("WATERFRONT LIGHTING "+json.dumps(dict(materials=len(mats),fixtures=len(LAMPS),
            sports=sum("pitch" in p for p in LAMPS),daytime_default=True,issues=[])))


add_to_level()
