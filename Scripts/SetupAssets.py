"""Prepares the imported art for Dead Hour. Run by Scripts/ImportEpicAssets.ps1, or manually:

UnrealEditor-Cmd.exe DeadHour.uproject -run=pythonscript -script=Scripts/SetupAssets.py

Idempotent: every step checks first and only changes what is missing.
"""
import unreal

def log(msg):
    unreal.log_warning("DHSetup: " + msg)  # warnings are shown by the commandlet, plain logs are not

def exists(path):
    return unreal.EditorAssetLibrary.does_asset_exist(path)

# 1) Zombie attack montage from the mannequin punch
MONTAGE = "/Game/DeadHour/Anims/AM_Zombie_Attack"
ATTACK_ANIM = "/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01"
if not exists(MONTAGE) and exists(ATTACK_ANIM):
    anim = unreal.load_asset(ATTACK_ANIM)
    factory = unreal.AnimMontageFactory()
    factory.set_editor_property("source_animation", anim)
    factory.set_editor_property("target_skeleton", anim.get_editor_property("skeleton"))
    unreal.AssetToolsHelpers.get_asset_tools().create_asset("AM_Zombie_Attack", "/Game/DeadHour/Anims", unreal.AnimMontage, factory)
    unreal.EditorAssetLibrary.save_asset(MONTAGE)
    log("created " + MONTAGE)

# 2) The city draws custom models as instanced static meshes: their materials need that usage flag,
#    otherwise the engine silently renders them with the default grey material.
INSTANCED = [
    "/Game/FPS/Environment/Meshes/SM_Warehouse", "/Game/FPS/Environment/Meshes/SM_Tower",
    "/Game/FPS/Environment/Meshes/SM_Tower_01", "/Game/FPS/Environment/Meshes/SM_Tower_03",
    "/Game/FPS/Environment/Meshes/SM_Background_Building_01", "/Game/FPS/Environment/Meshes/SM_Container_3",
    "/Game/FPS/Environment/Meshes/SM_Jersey_Barrier_1",
    "/Game/Vehicles/SportsCar/SM_SportsCar", "/Game/Vehicles/OffroadCar/SM_Offroad_Body",
]
bases = {}
for path in INSTANCED:
    if not exists(path):
        continue
    mesh = unreal.load_asset(path)
    for slot in mesh.get_editor_property("static_materials"):
        mi = slot.get_editor_property("material_interface")
        if mi:
            base = mi.get_base_material()
            bases[base.get_path_name()] = base
for path, base in bases.items():
    if not base.get_editor_property("used_with_instanced_static_meshes"):
        base.set_editor_property("used_with_instanced_static_meshes", True)
        unreal.MaterialEditingLibrary.recompile_material(base)
        unreal.EditorAssetLibrary.save_loaded_asset(base, False)
        log("instanced usage on " + path)

log("done")
