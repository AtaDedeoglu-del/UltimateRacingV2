# Ultimate Racing V2 - lists the template vehicles' material slots and material parameters (used to wire paint / rims).
import unreal

def log(m):
    unreal.log("URMat: " + m)

for mesh_path in ["/Game/Vehicles/SportsCar/SKM_SportsCar", "/Game/Vehicles/OffroadCar/SKM_Offroad"]:
    mesh = unreal.load_asset(mesh_path)
    if not mesh:
        log("missing " + mesh_path)
        continue
    for i, m in enumerate(mesh.get_editor_property("materials")):
        mi = m.get_editor_property("material_interface")
        log("%s slot %d '%s' -> %s" % (mesh_path, i, m.get_editor_property("material_slot_name"), mi.get_path_name() if mi else None))

lib = unreal.MaterialEditingLibrary
for path in ["/Game/Vehicles/SportsCar/Materials/MI_SportsCarBody", "/Game/Vehicles/SportsCar/Materials/MI_SportsCar_Wheel",
             "/Game/Vehicles/OffroadCar/Materials/MI_OffroadCar_Main", "/Game/Vehicles/OffroadCar/Materials/MI_OffroadCar_Wheel",
             "/Game/Vehicles/SportsCar/Materials/M_SportsCarBase"]:
    mat = unreal.load_asset(path)
    if not mat:
        log("missing " + path)
        continue
    try:
        log("%s vector: %s" % (path, [str(n) for n in lib.get_vector_parameter_names(mat)]))
        log("%s scalar: %s" % (path, [str(n) for n in lib.get_scalar_parameter_names(mat)]))
        log("%s texture: %s" % (path, [str(n) for n in lib.get_texture_parameter_names(mat)]))
    except Exception as e:
        log("%s error %s" % (path, e))
    if isinstance(mat, unreal.MaterialInstanceConstant):
        log("%s parent %s" % (path, mat.get_editor_property("parent").get_path_name()))
        for v in mat.get_editor_property("vector_parameter_values"):
            log("  vec %s = %s" % (v.get_editor_property("parameter_info").get_editor_property("name"), v.get_editor_property("parameter_value")))

unreal.SystemLibrary.quit_editor()
