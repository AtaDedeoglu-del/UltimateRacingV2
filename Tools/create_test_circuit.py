# Ultimate Racing V2 - creates /Game/UltimateRacing/Maps/TestCircuit
# Run headless:
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<this file>" -unattended -nullrhi -nosplash
# The script is idempotent: it refuses to overwrite an existing map.

import unreal

MAP_PATH = "/Game/UltimateRacing/Maps/TestCircuit"


def log(msg):
    unreal.log("URCreateMap: " + msg)


def main():
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        log("map already exists, nothing to do: " + MAP_PATH)
        return True

    level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

    if not level_editor.new_level(MAP_PATH):
        log("ERROR: new_level failed")
        return False

    track = actors.spawn_actor_from_class(unreal.URRaceTrack, unreal.Vector(0, 0, 0))
    sky = actors.spawn_actor_from_class(unreal.URSkyEnvironment, unreal.Vector(0, 0, 0))
    if track is None or sky is None:
        log("ERROR: could not spawn track/sky (track=%s sky=%s)" % (track, sky))
        return False
    track.set_actor_label("RaceTrack_VelocityPark")
    sky.set_actor_label("SkyEnvironment")

    world = editor.get_editor_world()
    settings = world.get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.URRaceGameMode)

    if not level_editor.save_current_level():
        log("ERROR: save_current_level failed")
        return False

    log("created " + MAP_PATH)
    return True


ok = False
try:
    ok = main()
except Exception as exc:  # report and still quit the headless editor
    log("ERROR: exception %s" % exc)

log("RESULT " + ("OK" if ok else "FAILED"))
unreal.SystemLibrary.quit_editor()
