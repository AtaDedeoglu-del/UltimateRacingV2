# Ultimate Racing V2 - creates the game's maps (idempotent: existing maps are left untouched).
# Run headless:
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<this file>" -unattended -nullrhi -nosplash

import unreal

MAPS = [
    # path, actor classes to place, game mode override
    ("/Game/UltimateRacing/Maps/TestCircuit", ["URRaceTrack", "URSkyEnvironment"], "URRaceGameMode"),
    ("/Game/UltimateRacing/Maps/MainMenu", ["URShowroom", "URSkyEnvironment"], "URFrontEndGameMode"),
    ("/Game/UltimateRacing/Maps/FreeRoam", ["URFreeRoamWorld", "URSkyEnvironment"], "URFreeRoamGameMode"),
]


def log(msg):
    unreal.log("URCreateMap: " + msg)


def create_map(path, actor_classes, game_mode):
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        log("exists, skipped: " + path)
        return True

    level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)

    if not level_editor.new_level(path):
        log("ERROR: new_level failed for " + path)
        return False

    for class_name in actor_classes:
        cls = getattr(unreal, class_name, None)
        if cls is None:
            log("ERROR: class not found: " + class_name)
            return False
        actor = actors.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0))
        if actor is None:
            log("ERROR: could not spawn " + class_name)
            return False
        actor.set_actor_label(class_name[2:])

    world = editor.get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", getattr(unreal, game_mode))

    if not level_editor.save_current_level():
        log("ERROR: save failed for " + path)
        return False
    log("created " + path)
    return True


ok = True
try:
    for path, classes, mode in MAPS:
        ok = create_map(path, classes, mode) and ok
except Exception as exc:
    log("ERROR: exception %s" % exc)
    ok = False

log("RESULT " + ("OK" if ok else "FAILED"))
unreal.SystemLibrary.quit_editor()
