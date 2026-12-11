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

# 1b) The gore zombie's attack (two-armed swipe) and scream (screamer call) as montages on its skeleton
BZ = "/Game/BigZombie/Animations/"
for name, anim_path in (("AM_BigZombie_Attack", BZ + "Zombie_Attack_TwoArms_01_fr22"), ("AM_BigZombie_Scream", BZ + "Zombie_Scream_fr87")):
    path = "/Game/DeadHour/Anims/" + name
    if not exists(path) and exists(anim_path):
        anim = unreal.load_asset(anim_path)
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property("source_animation", anim)
        factory.set_editor_property("target_skeleton", anim.get_editor_property("skeleton"))
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, "/Game/DeadHour/Anims", unreal.AnimMontage, factory)
        unreal.EditorAssetLibrary.save_asset(path)
        log("created " + path)

# 2) The city draws custom models as instanced static meshes: their materials need that usage flag,
#    otherwise the engine silently renders them with the default grey material.
INSTANCED = [
    "/Game/FPS/Environment/Meshes/SM_Warehouse", "/Game/FPS/Environment/Meshes/SM_Tower",
    "/Game/FPS/Environment/Meshes/SM_Tower_01", "/Game/FPS/Environment/Meshes/SM_Tower_03",
    "/Game/FPS/Environment/Meshes/SM_Background_Building_01", "/Game/FPS/Environment/Meshes/SM_Container_3",
    "/Game/FPS/Environment/Meshes/SM_Jersey_Barrier_1",
    "/Game/Vehicles/SportsCar/SM_SportsCar", "/Game/Vehicles/OffroadCar/SM_Offroad_Body",
]
# the city's props, the parts of the walk-in houses and buildings and the car wrecks: every model in these folders
INSTANCED_FOLDERS = [
    "/Game/FPS/Environment/Meshes",
    "/Game/SurvivalGameKitV2/Meshes/Static",            # build parts (walls, windows, doors, floors), furniture
    "/Game/PropVehiclePack/Meshes",                     # wrecks drawn from the vehicle Blueprints
    "/Game/ProceduralBuildingGenerator/Meshes/Deco",    # air conditioners, parasols
    "/Game/Ammo_and_bullets_Pack/Meshes/Components",    # ammo crates
]
for folder in INSTANCED_FOLDERS:
    if not unreal.EditorAssetLibrary.does_directory_exist(folder):
        continue
    for asset in unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False):
        path = asset.split(".")[0]
        if path not in INSTANCED and unreal.EditorAssetLibrary.find_asset_data(path).asset_class_path.asset_name == "StaticMesh":
            INSTANCED.append(path)
bases = {}
for path in INSTANCED:
    if not exists(path):
        continue
    mesh = unreal.load_asset(path)
    for slot in mesh.get_editor_property("static_materials"):
        mi = slot.get_editor_property("material_interface")
        if mi:
            base = mi.get_base_material()
            # engine materials are left alone (never write into the engine install; its default material handles every usage)
            if not base.get_path_name().startswith("/Engine/"):
                bases[base.get_path_name()] = base
for path, base in bases.items():
    if not base.get_editor_property("used_with_instanced_static_meshes"):
        base.set_editor_property("used_with_instanced_static_meshes", True)
        unreal.MaterialEditingLibrary.recompile_material(base)
        unreal.EditorAssetLibrary.save_loaded_asset(base, False)
        log("instanced usage on " + path)
# the ammo crate is copied so the pack's 40 other boxes and its 36 MB sky panorama stay out of the cook
CRATE = "/Game/DeadHour/Props/SM_RPGBox_01_DH"
if exists("/Game/Ammo_and_bullets_Pack/Meshes/Components/SM_RPGBox_01") and not exists(CRATE):
    unreal.EditorAssetLibrary.duplicate_asset("/Game/Ammo_and_bullets_Pack/Meshes/Components/SM_RPGBox_01", CRATE)
    unreal.EditorAssetLibrary.save_asset(CRATE)
    log("copied " + CRATE)

# 3) FPS Weapon Pack Vol 2 guns: the sockets Dead Hour uses on the template guns
#    (sight line, optic rail, muzzle, flash, shell ejection, underbarrel). Positions come from the meshes'
#    sights and bones, in mesh space (the guns' root bone is rolled 90 degrees, the helper takes that out);
#    re-running moves existing sockets to these values.
V2 = "/Game/FPSWeaponPackVol2/Weapons/Meshes/"
AIM = (0, 90, 0)          # pitch, yaw, roll: X along the barrel
RAIL = (0, 0, 0)          # attachments are modelled along +Y like the guns
SHELL = (0, 90, 30)
UNDER = (90, -90, -90)
VOL2_SOCKETS = {
    "KA5c/SK_KA5c_Y": [
        ("aimSocket", (0, -3.5, 16.1), (0.37, 90, 0)), ("optic", (0, 10, 15.6), RAIL),
        ("muzzle", (0, 63.5, 11.38), RAIL), ("muzzleFlash", (0, 66.73, 11.38), AIM),
        ("bulletCaseSocket", (-4.67, 17.66, 13.93), SHELL), ("accessory", (-2.5, 40, 12), UNDER)],
    "KA_Val/SK_KA_Val_Y": [
        ("aimSocket", (0, 34.5, 13.0), (-0.5, 90, 0)), ("optic", (0, 8, 12.5), RAIL),
        ("muzzleFlash", (0, 64.88, 9.09), AIM),
        ("bulletCaseSocket", (-2.5, 17.12, 9.55), SHELL), ("accessory", (-2.4, 45, 9.5), UNDER)],
    "Shot12/SK_Shot12_NoStock_Y": [
        ("aimSocket", (0, 28.5, 13.0), (-0.26, 90, 0)), ("optic", (0, 24, 12.2), RAIL),
        ("muzzle", (0, 76.0, 9.33), RAIL), ("muzzleFlash", (0, 78.45, 9.33), AIM),
        ("bulletCaseSocket", (-2.0, 19.63, 9.13), SHELL), ("accessory", (-2.6, 40, 8), UNDER)],
    "SMG90/SK_SMG90_Y": [
        ("aimSocket", (0, 0, 16.5), AIM), ("optic", (0, 2, 15.6), RAIL),
        ("muzzle", (0, 21.5, 7.01), RAIL), ("muzzleFlash", (0, 22.78, 7.01), AIM),
        ("bulletCaseSocket", (0, 0, 3), (0, 90, 90)), ("accessory", (-2.6, 15, 8), UNDER)],
    "SMG11/SK_SMG11_Y": [
        ("aimSocket", (0, -9.6, 11.95), AIM), ("optic", (0, 2, 12.3), RAIL),
        ("muzzle", (0, 18.5, 8.03), RAIL), ("muzzleFlash", (0, 19.48, 8.03), AIM),
        ("bulletCaseSocket", (0, 8.53, 11.98), SHELL), ("accessory", (-2.0, 12, 4.5), UNDER)],
    # sight line from the 1911's rear notch (y 0) to the front post (y 16.5), both at z 8.65
    "1911/SK_1911_Y": [
        ("aimSocket", (0, 0, 8.65), AIM), ("optic", (0, 4.5, 8.15), RAIL),
        ("muzzle", (0, 18.3, 6.8), RAIL), ("muzzleFlash", (0, 19.3, 6.8), AIM),
        ("bulletCaseSocket", (-1.0, 6.5, 7.6), SHELL), ("accessory", (-1.6, 12, 5.0), UNDER)],
}
# same receivers as the guns above: the G203 launcher and the folding stock share their sight and barrel
VOL2_SOCKETS["KA5c/SK_KA5c_G203_Y"] = VOL2_SOCKETS["KA5c/SK_KA5c_Y"]
VOL2_SOCKETS["Shot12/SK_Shot12_Folded_Y"] = VOL2_SOCKETS["Shot12/SK_Shot12_NoStock_Y"]
for rel, sockets in VOL2_SOCKETS.items():
    path = V2 + rel
    if not exists(path):
        continue
    mesh = unreal.load_asset(path)
    changed = False
    for name, loc, rot in sockets:
        # the engine's socket names are read-only from Python, the game module sets them
        changed |= unreal.DHEditorLibrary.set_mesh_socket(mesh, name, "b_gun_Root", unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    if changed:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        log("sockets on " + rel)

# 4) Flames for campfires, flame traps and burning infected: an additive, unlit, two-sided material that
#    scrolls the Bomb Pack's tiled fire texture up the card (two layers at different speeds), fading out
#    toward the card's sides and top. The game puts it on crossed planes (UDHFireComponent).
FIRE = "/Game/DeadHour/FX/M_DH_Fire"
FIRE_TEX = "/Game/BombPack/Demo/Materials/Textures/T_Fire_Tiled_D"
if not exists(FIRE) and exists(FIRE_TEX):
    mel = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_DH_Fire", "/Game/DeadHour/FX", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    tex = unreal.load_asset(FIRE_TEX)
    def node(cls, x, y):
        return mel.create_material_expression(mat, cls, x, y)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 0)
    layers = []
    for i, (speed, tile) in enumerate(((0.45, 1.0), (0.8, 0.7))):
        scaled = node(unreal.MaterialExpressionTextureCoordinate, -1400, 200 + i * 200)
        scaled.set_editor_property("u_tiling", tile)
        scaled.set_editor_property("v_tiling", tile)
        pan = node(unreal.MaterialExpressionPanner, -1150, 200 + i * 200)
        pan.set_editor_property("speed_x", 0.03 * (1 - 2 * i))
        pan.set_editor_property("speed_y", speed)
        mel.connect_material_expressions(scaled, "", pan, "Coordinate")
        smp = node(unreal.MaterialExpressionTextureSample, -900, 200 + i * 200)
        smp.set_editor_property("texture", tex)
        mel.connect_material_expressions(pan, "", smp, "UVs")
        layers.append(smp)
    noise = node(unreal.MaterialExpressionMultiply, -650, 300)
    mel.connect_material_expressions(layers[0], "R", noise, "A")
    mel.connect_material_expressions(layers[1], "R", noise, "B")
    # side fade: 1 - (2u - 1)^2
    mask_u = node(unreal.MaterialExpressionComponentMask, -1150, -200)
    mask_u.set_editor_property("r", True); mask_u.set_editor_property("g", False); mask_u.set_editor_property("b", False); mask_u.set_editor_property("a", False)
    mel.connect_material_expressions(uv, "", mask_u, "")
    du = node(unreal.MaterialExpressionSubtract, -950, -200); du.set_editor_property("const_b", 0.5)
    mel.connect_material_expressions(mask_u, "", du, "A")
    du2 = node(unreal.MaterialExpressionMultiply, -800, -200); du2.set_editor_property("const_b", 2.0)
    mel.connect_material_expressions(du, "", du2, "A")
    sq = node(unreal.MaterialExpressionMultiply, -650, -200)
    mel.connect_material_expressions(du2, "", sq, "A"); mel.connect_material_expressions(du2, "", sq, "B")
    side = node(unreal.MaterialExpressionOneMinus, -500, -200)
    mel.connect_material_expressions(sq, "", side, "")
    # height fade: v^1.5 (v = 1 at the bottom of the card)
    mask_v = node(unreal.MaterialExpressionComponentMask, -1150, -50)
    mask_v.set_editor_property("r", False); mask_v.set_editor_property("g", True); mask_v.set_editor_property("b", False); mask_v.set_editor_property("a", False)
    mel.connect_material_expressions(uv, "", mask_v, "")
    vp = node(unreal.MaterialExpressionPower, -950, -50); vp.set_editor_property("const_exponent", 1.5)
    mel.connect_material_expressions(mask_v, "", vp, "Base")
    fade = node(unreal.MaterialExpressionMultiply, -350, -120)
    mel.connect_material_expressions(side, "", fade, "A"); mel.connect_material_expressions(vp, "", fade, "B")
    shape = node(unreal.MaterialExpressionMultiply, -250, 100)
    mel.connect_material_expressions(fade, "", shape, "A"); mel.connect_material_expressions(noise, "", shape, "B")
    sat = node(unreal.MaterialExpressionSaturate, -120, 100)
    mel.connect_material_expressions(shape, "", sat, "")
    color = node(unreal.MaterialExpressionConstant3Vector, -250, 300)
    color.set_editor_property("constant", unreal.LinearColor(9.0, 3.2, 0.7, 1.0))
    emis = node(unreal.MaterialExpressionMultiply, 50, 150)
    mel.connect_material_expressions(sat, "", emis, "A"); mel.connect_material_expressions(color, "", emis, "B")
    mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(FIRE)
    log("created " + FIRE)

# 5) Survival Game Kit V2 guns (M4A4, M1982): copied into /Game/DeadHour/Weapons so only these two get cooked
#    (the kit's skeletal folder holds 190 MB of other meshes), with the sockets the game uses. Mesh space as the
#    other guns: Y down the barrel, Z up. The kit's fire animations (bolt, pump) are copied along.
SGK = "/Game/SurvivalGameKitV2/"
DHW = "/Game/DeadHour/Weapons/"
for src, dst in [("Meshes/Skeletal/SK_M4A4", "SK_M4A4_DH"), ("Meshes/Skeletal/SK_M1982", "SK_M1982_DH"),
                 ("Animations/Sequences/Rifle/A_Fire_M4A4", "A_Fire_M4A4_DH"), ("Animations/Sequences/Shotgun/A_Fire_M1982", "A_Fire_M1982_DH")]:
    if exists(SGK + src) and not exists(DHW + dst):
        unreal.EditorAssetLibrary.duplicate_asset(SGK + src, DHW + dst)
        unreal.EditorAssetLibrary.save_asset(DHW + dst)
        log("copied " + dst)
# the kit's Blueprint notifies (shell casings) reach into its whole Blueprint framework: 100+ MB in the cook.
# The game ejects casings itself.
for dst in ("A_Fire_M4A4_DH", "A_Fire_M1982_DH"):
    if not exists(DHW + dst):
        continue
    anim = unreal.load_asset(DHW + dst)
    names = {str(ev.get_editor_property("notify_name")) for ev in unreal.AnimationLibrary.get_animation_notify_events(anim)
             if ev.get_editor_property("notify") and ev.get_editor_property("notify").get_class().get_path_name().startswith("/Game/")}
    for name in names:
        unreal.AnimationLibrary.remove_animation_notify_events_by_name(anim, name)
    if names:
        unreal.EditorAssetLibrary.save_loaded_asset(anim, False)
        log("stripped %s from %s" % (sorted(names), dst))
SGK_SOCKETS = {
    "SK_M4A4_DH": ("M4A1_Main_Dummy", [
        ("aimSocket", (0, 4.0, 16.0), AIM), ("optic", (0, 12.05, 13.33), RAIL),
        ("muzzle", (0, 53.2, 9.81), RAIL), ("muzzleFlash", (0, 54.2, 9.81), AIM),
        ("bulletCaseSocket", (-2.33, 11.48, 10.64), SHELL), ("accessory", (-2.6, 32.0, 9.8), UNDER)]),
    # the M1982's barrel runs 1.39 cm to the side of the mesh origin
    "SK_M1982_DH": ("M1982_Main_Dummy", [
        ("aimSocket", (1.39, 12.17, 14.0), AIM), ("optic", (1.39, 12.17, 12.07), RAIL),
        ("muzzle", (1.39, 55.3, 10.2), RAIL), ("muzzleFlash", (1.39, 56.2, 10.2), AIM),
        ("bulletCaseSocket", (-0.92, 16.58, 10.43), SHELL), ("accessory", (-1.0, 34.0, 8.5), UNDER)]),
}
for rel, (bone, sockets) in SGK_SOCKETS.items():
    if not exists(DHW + rel):
        continue
    mesh = unreal.load_asset(DHW + rel)
    changed = False
    for name, loc, rot in sockets:
        changed |= unreal.DHEditorLibrary.set_mesh_socket(mesh, name, bone, unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    if changed:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        log("sockets on " + rel)

# 6) NPCs from Smart AI (deer, the bandits' body and rifle animations) and the Survival Game Kit (bandit gear),
#    copied into /Game/DeadHour/NPC so only these get cooked. The game's own C++ AI drives them (the pack's
#    behaviour trees need a navmesh the generated city does not have). Deer cycles that move their root bone
#    are locked in place; the deer's 4K textures are capped for phones.
SAI = "/Game/SmartAI/"
NPC = "/Game/DeadHour/NPC/"
NPC_COPIES = [
    (SAI + "Meshes/Skeletal/SKM_Deer", "SKM_Deer_DH"),
    (SAI + "Demo/Meshes/Skeletal/SKM_Manny", "SKM_Bandit_DH"),
    (SGK + "Meshes/Skeletal/SK_RiotHelmet_01", "SK_BanditHelmet_DH"),
    (SGK + "Meshes/Skeletal/SK_G4Backpack_01", "SK_BanditBackpack_DH"),
    (SAI + "Meshes/Static/SM_Deer_Horns_01", "SM_StagHorns_DH"),
    (SGK + "Meshes/Skeletal/SK_MegaBackpack_01", "SK_BanditBigPack_DH"),
    (SGK + "Meshes/Skeletal/SK_Cardboard_Helmet_01", "SK_BanditCardHelmet_DH"),
    (SGK + "Meshes/Skeletal/SK_Cardboard_Chest_01", "SK_BanditCardChest_DH"),
    (SGK + "Meshes/Skeletal/SK_CardBoard_Arms_01", "SK_BanditCardArms_DH"),
    (SGK + "Meshes/Skeletal/SK_Cardboard_Legs_01", "SK_BanditCardLegs_DH"),
    (SGK + "Meshes/Skeletal/SK_Cardboard_Feet_01", "SK_BanditCardFeet_DH"),
]
for a in ["A_Idle", "A_Grazing", "A_Walk", "A_Trot", "A_Run_02", "A_DeerAttack_01", "A_DeerHit_01"]:
    NPC_COPIES.append((SAI + "Animations/Sequences/Deer/" + a, "Deer_" + a + "_DH"))
for a in ["A_Idle_Rifle_Hip", "A_Idle_Rifle_Ironsights", "A_Jog_Fwd_Rifle", "A_Jog_Bwd_Rifle", "A_Jog_Lt_Rifle", "A_Jog_Rt_Rifle",
          "A_Aim_Rifle_Fire", "A_Reload_Rifle_Hip", "A_Hit_React_01", "A_Hit_React_02"]:
    NPC_COPIES.append((SAI + "Animations/Sequences/" + a, "Bandit_" + a + "_DH"))
for src, dst in NPC_COPIES:
    if exists(src) and not exists(NPC + dst):
        unreal.EditorAssetLibrary.duplicate_asset(src, NPC + dst)
        if dst.startswith("Deer_"):
            anim = unreal.load_asset(NPC + dst)
            anim.set_editor_property("force_root_lock", True)
        unreal.EditorAssetLibrary.save_asset(NPC + dst)
        log("copied " + dst)
for tex_path in unreal.EditorAssetLibrary.list_assets(SAI + "Textures/Deer", recursive=False):
    tex = unreal.load_asset(tex_path)
    if isinstance(tex, unreal.Texture2D) and tex.get_editor_property("max_texture_size") != 1024:
        tex.set_editor_property("max_texture_size", 1024)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
        log("capped " + tex_path)

# 7) Weather from EasySky V2: rain (with the top-down depth mask that keeps it out from under roofs), clouds,
#    moon and stars, rain, wind and thunder sounds. Its C++ module is Win64-only, so the project does not enable
#    the plugin: the files the game uses are copied from the installed plugin into /Game/DeadHour/Weather/ESky,
#    a CoreRedirect in DefaultEngine.ini points the old /EasySkyV2/ paths there, and every copy is re-saved so its
#    references point to the copies. The 8K star map is capped for the cook.
import glob, os, shutil
ESKY = "/Game/DeadHour/Weather/ESky/"
ESKY_FILES = [
    "Particles/PS_Rain", "Particles/PS_HeavyRain", "Particles/PS_RainWind",
    "Materials/Rain_Mat", "Materials/RainImpact_Mat", "Materials/RainCloud_Mat", "Materials/MaterialParameters",
    "Materials/MaterialFunctions/DepthMask_Func", "Materials/MaterialFunctions/Masking_Func",
    "Textures/DepthBuffer", "Textures/Rain_Dif", "Textures/RainImpact_Dif", "Textures/RainCloud_Dif",
    "Materials/VolumetricCloud_Inst", "Materials/VolumetricCloud_Mat", "Textures/CloudsMask01", "Textures/CloudsMask02",
    "VolumetricClouds/T_VolumeNoiseShape128",
    "Materials/SkyAtmosphere_Mat", "Materials/MaterialFunctions/Atan2UVCoordinates_Func", "Materials/MaterialFunctions/MoonFlare_Func",
    "Materials/MaterialFunctions/Moon_Func", "Materials/MaterialFunctions/ProjectTexture_Func", "Textures/Moon_DifA", "Textures/Moon_Nrm",
    "Textures/Stars_Dif", "Models/SkySphere",
    "Sounds/RainLoop", "Sounds/RainLoop_Cue", "Sounds/WinterWind", "Sounds/WinterWind_Cue", "Sounds/ThunderLight01", "Sounds/ThunderLight01_Cue",
] + ["Sounds/Thunder0%d%s" % (i, s) for i in range(1, 7) for s in ("", "_Cue")]
plugin_content = glob.glob(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_plugins_dir()), "Marketplace", "EasySky*", "Content"))
project_content = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir())
copied = []
if plugin_content:
    for rel in ESKY_FILES:
        src = os.path.join(plugin_content[0], rel + ".uasset")
        dst = os.path.join(project_content, "DeadHour", "Weather", "ESky", rel + ".uasset")
        if os.path.exists(src) and not os.path.exists(dst):
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(src, dst)
            for extra in (".uexp", ".ubulk"):
                if os.path.exists(src[:-7] + extra):
                    shutil.copyfile(src[:-7] + extra, dst[:-7] + extra)
            copied.append(rel)
if copied:
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ESKY], True)
    for rel in copied:
        if unreal.load_asset(ESKY + rel):
            unreal.EditorAssetLibrary.save_asset(ESKY + rel, False)
    log("copied %d EasySky files" % len(copied))
stars = unreal.load_asset(ESKY + "Textures/Stars_Dif") if exists(ESKY + "Textures/Stars_Dif") else None
if stars and stars.get_editor_property("max_texture_size") != 2048:
    stars.set_editor_property("max_texture_size", 2048)
    unreal.EditorAssetLibrary.save_loaded_asset(stars, False)
    log("capped the star map")

# 8) Slim infected: dead survivors (the Smart AI mannequin and Quinn) with Smart AI's zombie idles, shamble,
#    attacks and hit reactions, copied into /Game/DeadHour/Infected with the root locked (the capsule moves them).
#    Their gear is the bandits' copies from section 6.
SAI = "/Game/SmartAI/"
INF = "/Game/DeadHour/Infected/"

def strip_bp_notifies(dst):
    """Blueprint notifies would pull a pack's framework into the cook (see section 5)."""
    anim = unreal.load_asset(dst) if exists(dst) else None
    if not anim:
        return
    names = {str(ev.get_editor_property("notify_name")) for ev in unreal.AnimationLibrary.get_animation_notify_events(anim)
             if ev.get_editor_property("notify") and ev.get_editor_property("notify").get_class().get_path_name().startswith("/Game/")}
    for name in names:
        unreal.AnimationLibrary.remove_animation_notify_events_by_name(anim, name)
    if names:
        unreal.EditorAssetLibrary.save_loaded_asset(anim, False)
        log("stripped %s from %s" % (sorted(names), dst))

def copy_anim(src, dst):
    """Copies an animation with its root locked (the capsule moves the NPC), without Blueprint notifies."""
    if exists(src) and not exists(dst):
        unreal.EditorAssetLibrary.duplicate_asset(src, dst)
        anim = unreal.load_asset(dst)
        anim.set_editor_property("force_root_lock", True)
        unreal.EditorAssetLibrary.save_asset(dst)
        log("copied " + dst)
    strip_bp_notifies(dst)
for a in ["A_Zombie_Idle_01", "A_Zombie_Idle_02", "A_Walk_Fwd_Zombie_01", "A_Jog_Fwd_Hands", "A_Sprint_Fwd_Hands",
          "A_Zombie_Attack_01", "A_Zombie_Attack_02", "A_Hit_React_1", "A_Hit_React_2"]:
    copy_anim(SAI + "Animations/Sequences/" + a, INF + "Infected_" + a + "_DH")

# 9) City dressing: shop signs, awnings, cables, vents, pipes, rubbish, shanty facades, fences (Procedural Building
#    Generator's slum kit), aspens, Brushify's mountains, boulders and bushes, a grenade box.
#    Copied into /Game/DeadHour/City so only these get cooked (the packs' other meshes stay out).
PBG = "/Game/ProceduralBuildingGenerator/"
BRU = "/Game/Brushify/"
CITY = "/Game/DeadHour/City/"
CITY_COPIES = [PBG + "Meshes/Slum/SM_Slums_" + n for n in (
    "Sign01a", "Sign02a", "Sign03a", "Sign04a", "Sign05a", "Sign06a", "Sign01b_Bent", "Cloth_01a", "Cloth_01c", "Cloth_01d",
    "Wires_02a", "Wires_02c", "Vent_02b", "Pipe_02a", "WoodWall_01a", "Support_01a", "Vent_01a", "Trash_01a", "Trash_02c",
    "Distance_01a", "Distance_01b", "Distance_02b", "Distance_03a_OP", "Distance_05a_Opt")]
CITY_COPIES += [PBG + "Meshes/Foliage/SM_Aspen_Tree_01",
                BRU + "DistanceMeshes/Arctic_01/S_Arctic_01", BRU + "DistanceMeshes/Arctic_02/S_Arctic_02",
                BRU + "DistanceMeshes/Arctic_03/S_Arctic_03", BRU + "DistanceMeshes/Arctic_04/S_Arctic_04",
                BRU + "Meshes/Cliffs/Meshes/Cliff_Large_02/S_Cliff_Large_02",
                BRU + "Meshes/Foliage/Bushes/GenericBush/S_GenericBush_Large", BRU + "Meshes/Foliage/Bushes/GenericBush/S_GenericBush_Medium",
                BRU + "Meshes/Foliage/Bushes/GenericBush/S_GenericBush_Small",
                "/Game/Ammo_and_bullets_Pack/Meshes/Components/SM_GrenadeBox1_01"]
for src in CITY_COPIES:
    dst = CITY + src.rsplit("/", 1)[1] + "_DH"
    if exists(src) and not exists(dst):
        unreal.EditorAssetLibrary.duplicate_asset(src, dst)
        unreal.EditorAssetLibrary.save_asset(dst)
        log("copied " + dst)
# Brushify's textures are up to 4K (mountains 400 m away, rocks, bushes): 1024 is plenty and saves ~170 MB
REG = unreal.AssetRegistryHelpers.get_asset_registry()
HARD = unreal.AssetRegistryDependencyOptions(include_soft_package_references=False, include_hard_package_references=True,
                                             include_searchable_names=False, include_soft_management_references=False,
                                             include_hard_management_references=False)
todo = [CITY + src.rsplit("/", 1)[1] + "_DH" for src in CITY_COPIES if src.startswith(BRU)]
seen = set()
while todo:
    pkg = todo.pop()
    if pkg in seen:
        continue
    seen.add(pkg)
    todo += [str(d) for d in (REG.get_dependencies(pkg, HARD) or []) if str(d).startswith(BRU)]
for pkg in sorted(seen):
    tex = unreal.load_asset(pkg) if pkg.startswith(BRU) else None
    if isinstance(tex, unreal.Texture2D) and tex.get_editor_property("max_texture_size") != 1024:
        tex.set_editor_property("max_texture_size", 1024)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
        log("capped " + pkg)

# 10) Looters: Basic Survival Anim's axe idle and swings, walk and runs holding something, crouching and grabbing,
#     copied into /Game/DeadHour/NPC. They play on the Smart AI mannequin and Quinn (UE5 mannequin skeletons,
#     the bones are matched by name).
BSA = "/Game/BasicSurvivalAnim/AnimationsUE5/"
for a in ["A_axe_Idle", "A_axe_swing_1", "A_axe_swing_2", "A_axe_swing_3", "A_walking_F_H", "A_Running_F_H", "A_Running_B_H",
          "A_Running_L_H", "A_Running_R_H", "A_grab_ground", "A_grab_standing", "A_Crouched_Idle_Held"]:
    copy_anim(BSA + a, NPC + "Looter_" + a + "_DH")

log("done")
