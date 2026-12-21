"""Create an optional island tour Level Sequence with the exported camera keys.
Open the generated level in UE 5.6 and enable Sequencer Scripting first.
Running in ordinary Python validates the camera and route data only.
"""

from pathlib import Path
import json
import math

try:
    import unreal as ue
except ImportError:
    ue = None

ROOT = Path(__file__).resolve().parent
NAME = "LS_IslandTour"
OPEN_SEQUENCE = True
TAG = "[Island tour] "


def log(s):
    (ue.log if ue else print)(TAG + str(s))


def read_track():
    timeline = json.loads((ROOT / "CameraPath.json").read_text(encoding="utf-8"))
    paths = json.loads((ROOT / "Routes.json").read_text(encoding="utf-8"))
    fps = timeline["fps"]
    if not isinstance(fps, int) or not 1 <= fps <= 240 or timeline["first_frame"] != 0:
        raise ValueError("Unexpected tour time base")
    next_frame = 0
    routes = set()
    for shot in timeline["shots"]:
        if shot["frame"] != next_frame or shot["duration_frames"] <= 0:
            raise ValueError("Non-contiguous shot " + shot["title"])
        if not 5 < shot["horizontal_fov"] < 155:
            raise ValueError("Camera field of view " + shot["title"])
        previous = -1
        for values in shot["samples"]:
            if not len(values) == 6 or not all(math.isfinite(x) for x in values):
                raise ValueError("Unexpected camera sample in " + shot["title"])
            frame = values[0]
            if not isinstance(frame, int) or frame <= previous:
                raise ValueError("Key order in " + shot["title"])
            previous = frame
        if shot["samples"][0][0] != 0 or previous != shot["duration_frames"]:
            raise ValueError("Missing end key in " + shot["title"])
        next_frame += shot["duration_frames"]
        if shot.get("route"):
            routes.add(shot["route"])
    if next_frame != timeline["frames"] or not next_frame or routes != {p["id"] for p in paths["routes"]}:
        raise ValueError("Tour duration or route set differs from the camera source")
    log(f"Checked {len(timeline['shots'])} shots, {next_frame} frames at {fps} fps, {len(routes)} routes")
    return timeline


def channel_values(sample):
    # Standard Transform double channels use translation XYZ then Roll, Pitch, Yaw then scale XYZ.
    _, x, y, z, yaw, pitch = sample
    return x, y, z, 0.0, pitch, yaw, 1.0, 1.0, 1.0


def insert_keys(section, shot):
    sec = ue.MovieSceneSectionExtensions
    start = shot["frame"]
    sec.set_range(section, start, start + shot["duration_frames"])
    channels = list(sec.get_channels_by_type(section, ue.MovieSceneScriptingDoubleChannel))
    if len(channels) < 9:
        raise RuntimeError(f"Expected at least nine transform channels, received {len(channels)}")
    # Standard transform tracks include a final weight channel in some releases.
    values = channel_values(shot["samples"][0])
    for channel, default in zip(channels, values):
        channel.set_default(default)
    for sample in shot["samples"]:
        frame = ue.FrameNumber(start + sample[0])
        vals = channel_values(sample)
        for index in (0, 1, 2, 4, 5):
            channels[index].add_key(frame, vals[index], interpolation=ue.MovieSceneKeyInterpolation.LINEAR)
    if any(len(channels[i].get_keys()) != len(shot["samples"]) for i in (0, 1, 2, 4, 5)):
        raise RuntimeError("Mismatch in transform keys for " + shot["title"])


def camera_binding(sequence, editor, actors, shot, index):
    # Create a temporary template with the actual horizontal FOV. Sequencer copies
    # its component defaults into a spawnable owned by the sequence.
    _, x, y, z, yaw, pitch = shot["samples"][0]
    actor = actors.spawn_actor_from_class(
        ue.CameraActor, ue.Vector(x, y, z), ue.Rotator(roll=0.0, pitch=pitch, yaw=yaw), True
    )
    if not actor:
        raise RuntimeError("Could not initialise the camera for " + shot["title"])
    try:
        comp = actor.get_editor_property("camera_component")
        comp.set_mobility(ue.ComponentMobility.MOVABLE)
        comp.set_editor_property("field_of_view", float(shot["horizontal_fov"]))
        comp.set_editor_property("aspect_ratio", 16.0 / 9.0)
        comp.set_editor_property("constrain_aspect_ratio", True)
        # An unattended commandlet has no focused Sequencer window. In that mode
        # the sequence can create the spawnable directly from the same template.
        creator = editor if OPEN_SEQUENCE else ue.MovieSceneSequenceExtensions
        binding = creator.add_spawnable_from_instance(sequence, actor)
        if not binding or not binding.is_valid():
            raise RuntimeError("Could not create a Sequencer camera")
    finally:
        if ue.SystemLibrary.is_valid(actor) and not actors.destroy_actor(actor):
            raise RuntimeError("The transient preview camera could not be removed")
    binding.set_display_name(f"{index:02d}  {shot['title']}")
    return binding


def build(timeline, add_motion=None):
    required = (
        "LevelSequenceEditorSubsystem",
        "MovieSceneSequenceExtensions",
        "MovieSceneSectionExtensions",
        "MovieSceneBindingExtensions",
        "MovieSceneScriptingDoubleChannel",
        "MovieSceneKeyInterpolation",
    )
    missing = [name for name in required if not hasattr(ue, name)]
    if missing:
        raise RuntimeError("Enable Sequencer Scripting and restart the editor. Missing " + ", ".join(missing))
    editor = ue.get_editor_subsystem(ue.UnrealEditorSubsystem)
    if editor.get_game_world():
        raise RuntimeError("Stop Play before creating the sequence.")
    path = editor.get_editor_world().get_path_name().split(".")[0]
    if not path.startswith("/Game/") or not path.endswith("/L_AlMaryah"):
        raise RuntimeError("Open the generated L_AlMaryah level before creating its tour.")
    folder = path.rsplit("/", 1)[0]
    library = ue.EditorAssetLibrary
    name = NAME
    index = 1
    while library.does_asset_exist(folder + "/" + name):
        index += 1
        name = NAME + "_" + str(index).zfill(2)
    tools = ue.AssetToolsHelpers.get_asset_tools()
    ls = ue.get_editor_subsystem(ue.LevelSequenceEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    previous = list(actors.get_selected_level_actors())
    sequence = tools.create_asset(name, folder, ue.LevelSequence, ue.LevelSequenceFactoryNew())
    if not sequence:
        raise RuntimeError("Unable to create " + folder + "/" + name)
    ext = ue.MovieSceneSequenceExtensions
    ext.set_display_rate(sequence, ue.FrameRate(numerator=timeline["fps"], denominator=1))
    ext.set_playback_start(sequence, 0)
    ext.set_playback_end(sequence, timeline["frames"])
    if OPEN_SEQUENCE:
        ue.LevelSequenceEditorBlueprintLibrary.open_level_sequence(sequence)
    cuts = ext.add_track(sequence, ue.MovieSceneCameraCutTrack)
    if not cuts:
        raise RuntimeError("Could not add Camera Cuts to " + name)
    try:
        with ue.ScopedSlowTask(float(len(timeline["shots"])), "Creating the island camera tour") as progress:
            progress.make_dialog(False)
            for index, shot in enumerate(timeline["shots"], 1):
                progress.enter_progress_frame(1.0, shot["title"])
                binding = camera_binding(sequence, ls, actors, shot, index)
                existing = [t for t in binding.get_tracks() if isinstance(t, ue.MovieScene3DTransformTrack)]
                transform = existing[0] if existing else binding.add_track(ue.MovieScene3DTransformTrack)
                sections = list(transform.get_sections())
                section = sections[0] if sections else transform.add_section()
                insert_keys(section, shot)
                cut = cuts.add_section()
                cut.set_camera_binding_id(ext.get_binding_id(sequence, binding))
                ue.MovieSceneSectionExtensions.set_range(
                    cut, shot["frame"], shot["frame"] + shot["duration_frames"]
                )
                log(shot["title"])
    finally:
        actors.set_selected_level_actors([a for a in previous if ue.SystemLibrary.is_valid(a)])
    if len(cuts.get_sections()) != len(timeline["shots"]):
        raise RuntimeError("Missing camera cuts in " + name)
    if add_motion is not None:
        add_motion(sequence, timeline)
    if not library.save_loaded_asset(sequence, False):
        raise RuntimeError("Unable to save " + name)
    if OPEN_SEQUENCE:
        ue.LevelSequenceEditorBlueprintLibrary.refresh_current_level_sequence()
    log("Saved " + folder + "/" + name + ". Lock the viewport to Camera Cuts to preview the shots.")


def run():
    track = read_track()
    if ue is None:
        log(
            "Validated outside the editor. Run from the generated level in Unreal Editor to build a sequence."
        )
        return
    build(track)


# The campus and entrance sequences reuse the authoring functions in this module.
if __name__ == "__main__" or (ue is not None and __name__ not in {"campus_camera_writer", "entrance_camera_writer"}):
    run()
