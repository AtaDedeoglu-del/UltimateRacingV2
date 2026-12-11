# Ultimate Racing V2 - prints the key mappings of the template input mapping contexts (read-only).
import unreal

PATHS = [
    "/Game/VehicleTemplate/Input/IMC_Vehicle_Default",
    "/Game/VehicleTemplate/Input/IMC_Vehicle_MouseLook",
    "/Game/VehicleTemplate/Input/IMC_SteeringWheel",
]

for path in PATHS:
    imc = unreal.load_asset(path)
    if imc is None:
        unreal.log("URInput: missing " + path)
        continue
    try:
        mappings = imc.get_editor_property("default_key_mappings").get_editor_property("mappings")
    except Exception as exc:
        unreal.log("URInput: default_key_mappings unavailable (%s), using legacy list" % exc)
        mappings = imc.get_editor_property("mappings")
    for mapping in mappings:
        action = mapping.get_editor_property("action")
        key = mapping.get_editor_property("key")
        unreal.log("URInput: %s | %s -> %s" % (path.split("/")[-1], key.get_editor_property("key_name"), action.get_name() if action else "None"))

unreal.SystemLibrary.quit_editor()
