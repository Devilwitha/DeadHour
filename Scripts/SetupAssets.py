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
def flag_instanced(mesh_paths):
    """Sets the instanced usage on the base materials of these meshes (also run for the city copies made in step 9)."""
    bases = {}
    for path in mesh_paths:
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


flag_instanced(INSTANCED)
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
# the city draws these as instanced meshes too: without the usage the slum kit's signs, awnings, cables, vents and
# the aspens fall back to the grey default material in game (their leaves show as square cards)
flag_instanced([CITY + src.rsplit("/", 1)[1] + "_DH" for src in CITY_COPIES])

# 9b) Survival Game Kit models the game places (build parts in three materials, bed, chests, campfire, workbench,
#     loot bags and backpacks, melee weapons, a rock): copied into /Game/DeadHour/Kit, which DefaultGame.ini points
#     at. Cooking the kit's Meshes/Static folder whole brought ~95 unused models and ~78 MB of textures to the phone.
SGK_STATIC = "/Game/SurvivalGameKitV2/Meshes/Static/"
KIT = "/Game/DeadHour/Kit/"
KIT_COPIES = [SGK_STATIC + p for p in (
    "SM_Axe", "SM_Bed", "SM_Campfire_01", "SM_Cave_Rock_Small01", "SM_Chest_Closed", "SM_Chest_Open", "SM_Cooler",
    "SM_CraftingBench", "SM_Forge_Hammer_01", "SM_G4Backpack_01", "SM_Knife", "SM_Lantern_01", "SM_MegaBackpack_01",
    "SM_Pickaxe_01", "SM_ScrapCardboard_Large_01", "SM_ScrapCardboard_Small_01", "SM_TreasureBags02",
    "WoodBuildParts/SM_Wall_Wood_01", "WoodBuildParts/SM_ShortWall_Wood_01", "WoodBuildParts/SM_WindowFrame_Wood_01",
    "WoodBuildParts/SM_DoorFrame_Wood_01", "WoodBuildParts/SM_Door_Wood_01", "WoodBuildParts/SM_Floor_Wood_01",
    "WoodBuildParts/SM_FoundationStairs_Wood_01",
    "StoneBuildParts/SM_Wall_Stone_01", "StoneBuildParts/SM_ShortWall_Stone_01", "StoneBuildParts/SM_WindowFrame_Stone_01",
    "StoneBuildParts/SM_DoorFrame_Stone_01", "StoneBuildParts/SM_Floor_Stone_01",
    "MetalBuildParts/SM_Wall_Metal_01", "MetalBuildParts/SM_ShortWall_Metal_01", "MetalBuildParts/SM_WindowFrame_Metal_01",
    "MetalBuildParts/SM_DoorFrame_Metal_01", "MetalBuildParts/SM_Floor_Metal_01")]
for src in KIT_COPIES:
    dst = KIT + src.rsplit("/", 1)[1] + "_DH"
    if exists(src) and not exists(dst):
        unreal.EditorAssetLibrary.duplicate_asset(src, dst)
        unreal.EditorAssetLibrary.save_asset(dst)
        log("copied " + dst)
flag_instanced([KIT + src.rsplit("/", 1)[1] + "_DH" for src in KIT_COPIES])
# Some kit materials are instances of an engine material (the workbench's of BaseFlattenMaterial), which lacks the
# instanced usage, so the instanced workbench showed the default material. The engine install is never written:
# the copy gets its own copy of the parent (flagged) and of the instance, re-parented to it.
mel = unreal.MaterialEditingLibrary
for src in KIT_COPIES:
    path = KIT + src.rsplit("/", 1)[1] + "_DH"
    if not exists(path):
        continue
    mesh = unreal.load_asset(path)
    changed = False
    # the slots Python hands out are copies: set_material writes the mesh itself
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        mi = slot.get_editor_property("material_interface")
        if not isinstance(mi, unreal.MaterialInstanceConstant):
            continue
        base = mi.get_base_material()
        if not base.get_path_name().startswith("/Engine/") or base.get_editor_property("used_with_instanced_static_meshes"):
            continue
        own_base = KIT + "M_DH_" + base.get_name()
        if not exists(own_base):
            unreal.EditorAssetLibrary.duplicate_asset(base.get_path_name().split(".")[0], own_base)
            nb = unreal.load_asset(own_base)
            nb.set_editor_property("used_with_instanced_static_meshes", True)
            mel.recompile_material(nb)
            unreal.EditorAssetLibrary.save_asset(own_base)
            log("copied " + own_base)
        own_mi = KIT + mi.get_name() + "_DH"
        if not exists(own_mi):
            unreal.EditorAssetLibrary.duplicate_asset(mi.get_path_name().split(".")[0], own_mi)
            nmi = unreal.load_asset(own_mi)
            mel.set_material_instance_parent(nmi, unreal.load_asset(own_base))
            unreal.EditorAssetLibrary.save_asset(own_mi)
            log("copied " + own_mi)
        mesh.set_material(index, unreal.load_asset(own_mi))
        changed = True
    if changed:
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        log("own materials on " + path)

# 9c) Bomb Pack throwables (molotov, flashbang, smoke grenade): copied into /Game/DeadHour/Throw, which DefaultGame.ini
#     points at, so the pack's Mesh folder (with an unused 36k-triangle grenade) stays out of the cook. The molotov
#     comes with 140k triangles and no LODs; the game flies it at 28 cm, so its copy is reduced to 8 % (~11k).
BOMB = "/Game/BombPack/Mesh/"
THROW = "/Game/DeadHour/Throw/"
THROW_COPIES = {"Molotov/SM_Molotov": 0.08, "FlashBomb/SM_FlashBomb": 1.0, "SmokeBomb/SM_SmokeBomb": 1.0}
# editor subsystems are not up in a commandlet; the LOD helpers need no state, so a loose instance does
mesh_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.StaticMeshEditorSubsystem()
for src, keep in THROW_COPIES.items():
    dst = THROW + src.rsplit("/", 1)[1] + "_DH"
    if exists(BOMB + src) and not exists(dst):
        unreal.EditorAssetLibrary.duplicate_asset(BOMB + src, dst)
        unreal.EditorAssetLibrary.save_asset(dst)
        log("copied " + dst)
    mesh = unreal.load_asset(dst) if exists(dst) else None
    if mesh and keep < 1.0 and abs(mesh_sub.get_lod_reduction_settings(mesh, 0).percent_triangles - keep) > 0.001:
        opts = unreal.StaticMeshReductionOptions()
        opts.set_editor_property("auto_compute_lod_screen_size", False)
        opts.set_editor_property("reduction_settings", [unreal.StaticMeshReductionSettings(keep, 1.0)])
        mesh_sub.set_lods(mesh, opts)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh, False)
        log("reduced %s to %d triangles" % (dst, mesh.get_num_triangles(0)))

# 9d) The first-person arms (the FPS template's SKM_Manny): copied into /Game/DeadHour/Player, which DefaultGame.ini
#     points at. Cooking the template's Demo/Characters folder whole brought Quinn, the UE4 mannequin, six team
#     colour variants and their textures (~13 MB) to the phone. The copy keeps the skeleton, so the FPP sets still fit.
ARMS = "/Game/DeadHour/Player/SKM_Manny_DH"
if exists("/Game/FPS/Demo/Characters/Mannequins/Meshes/SKM_Manny") and not exists(ARMS):
    unreal.EditorAssetLibrary.duplicate_asset("/Game/FPS/Demo/Characters/Mannequins/Meshes/SKM_Manny", ARMS)
    unreal.EditorAssetLibrary.save_asset(ARMS)
    log("copied " + ARMS)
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

# 11) Surfaces of the procedural city: ground, parks, asphalt, sidewalks, the walls of the box buildings and the
#     floors of the walk-in houses. One world-aligned material (it projects from above on floors and from the side
#     on walls, so stretched cubes keep the texture's real size) with a second texture blended in by a large noise
#     and a macro variation against visible tiling. Instances in /Game/DeadHour/Surfaces; the city applies them
#     through CitySurfaces in DefaultGame.ini. Their textures are capped at 1024.
SURF = "/Game/DeadHour/Surfaces/"
SURF_MAT = SURF + "M_DH_Surface"
BG = "/Game/Brushify/Materials/Landscape/Textures/"
PBG_T = "/Game/ProceduralBuildingGenerator/Textures/"
SURF_TEX = {
    "grass": BG + "Grass/T_Grass_D", "grass_dry": BG + "Grass/T_GrassDry_D", "grass_n": BG + "Grass/T_Grass_N",
    "dirt": "/Game/ProceduralBuildingGenerator/Landscape/Texture/T_LV_Soul_BaseDirt_D",
    "macro": BG + "T_MacroVariation",
    "conc_floor": PBG_T + "Concrete/concrete_floor_02_diff_2k", "conc_floor_n": PBG_T + "Concrete/concrete_floor_02_Nor_2k",
    "conc_wall": PBG_T + "Concrete/concrete_chipped_cracked_HD_Base_Color", "conc_wall_n": PBG_T + "Concrete/concrete_chipped_cracked_HD_Normal",
    "grunge": PBG_T + "Concrete/Grunge_wall_02_2K_Base_Color", "grunge_n": PBG_T + "Concrete/Grunge_wall_02_2K_Normal",
    "brick": PBG_T + "Brick/Bricks005_2K_Color", "brick_n": PBG_T + "Brick/Bricks005_2K_Normal",
    "tiles": PBG_T + "Stone_tiles_floor_03_2K_Base_Color", "tiles_n": PBG_T + "Stone_tiles_floor_03_2K_Normal",
    "pave": "/Game/PropVehiclePack/Textures/T_Pavement_ALBEDO", "pave_n": "/Game/PropVehiclePack/Textures/T_Pavement_Normal",
}


def sampler_for(tex):
    comp = tex.get_editor_property("compression_settings")
    srgb = tex.get_editor_property("srgb")
    if comp == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if comp == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        return unreal.MaterialSamplerType.SAMPLERTYPE_GRAYSCALE if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE
    if comp == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if srgb else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR


if all(exists(p) for p in SURF_TEX.values()):
    tex = {k: unreal.load_asset(p) for k, p in SURF_TEX.items()}
    for p in SURF_TEX.values():
        t = unreal.load_asset(p)
        if t.get_editor_property("max_texture_size") != 1024:
            t.set_editor_property("max_texture_size", 1024)
            unreal.EditorAssetLibrary.save_loaded_asset(t, False)
            log("capped " + p)
    if not exists(SURF_MAT):
        mel = unreal.MaterialEditingLibrary
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_DH_Surface", SURF[:-1], unreal.Material, unreal.MaterialFactoryNew())
        mat.set_editor_property("used_with_instanced_static_meshes", True)
        # world positions are large (the ground is 3 km wide): phones must not do this in half precision
        mat.set_editor_property("float_precision_mode", unreal.MaterialFloatPrecisionMode.MFPM_FULL)

        def node(cls, x, y):
            return mel.create_material_expression(mat, cls, x, y)

        def scalar(name, value, x, y):
            s = node(unreal.MaterialExpressionScalarParameter, x, y)
            s.set_editor_property("parameter_name", name)
            s.set_editor_property("default_value", value)
            return s

        def mask(src, out, x, y, r=False, g=False, b=False):
            m = node(unreal.MaterialExpressionComponentMask, x, y)
            m.set_editor_property("r", r); m.set_editor_property("g", g); m.set_editor_property("b", b); m.set_editor_property("a", False)
            mel.connect_material_expressions(src, out, m, "")
            return m

        def op(cls, a, b, x, y, const_b=None):
            o = node(cls, x, y)
            mel.connect_material_expressions(a, "", o, "A")
            if b is not None:
                mel.connect_material_expressions(b, "", o, "B")
            elif const_b is not None:
                o.set_editor_property("const_b", const_b)
            return o

        def lerp(a, b, alpha, x, y):
            l = node(unreal.MaterialExpressionLinearInterpolate, x, y)
            mel.connect_material_expressions(a, "", l, "A")
            mel.connect_material_expressions(b, "", l, "B")
            mel.connect_material_expressions(alpha, "", l, "Alpha")
            return l

        def sample(name, default, uv, x, y):
            s = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
            s.set_editor_property("parameter_name", name)
            s.set_editor_property("texture", default)
            s.set_editor_property("sampler_type", sampler_for(default))
            mel.connect_material_expressions(uv, "", s, "UVs")
            return s

        wp = node(unreal.MaterialExpressionWorldPosition, -2600, 0)
        nrm = node(unreal.MaterialExpressionVertexNormalWS, -2600, 400)
        tile = scalar("Tile", 400.0, -2600, 200)
        p = op(unreal.MaterialExpressionDivide, wp, tile, -2400, 100)
        flip = node(unreal.MaterialExpressionConstant2Vector, -2400, 300)
        flip.set_editor_property("r", 1.0); flip.set_editor_property("g", -1.0)
        uv_top = mask(p, "", -2200, -100, r=True, g=True)
        uv_x = op(unreal.MaterialExpressionMultiply, mask(p, "", -2200, 100, g=True, b=True), flip, -2000, 100)
        uv_y = op(unreal.MaterialExpressionMultiply, mask(p, "", -2200, 250, r=True, b=True), flip, -2000, 250)
        absn = node(unreal.MaterialExpressionAbs, -2400, 450)
        mel.connect_material_expressions(nrm, "", absn, "")
        nx = mask(absn, "", -2200, 400, r=True)
        ny = mask(absn, "", -2200, 500, g=True)
        nz = mask(absn, "", -2200, 600, b=True)
        s_side = node(unreal.MaterialExpressionSaturate, -1800, 450)
        mel.connect_material_expressions(op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionSubtract, nx, ny, -2050, 450), None, -1900, 450, const_b=1000.0), "", s_side, "")
        s_top = node(unreal.MaterialExpressionSaturate, -1800, 600)
        mel.connect_material_expressions(op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionSubtract, nz, None, -2050, 600, const_b=0.5), None, -1900, 600, const_b=1000.0), "", s_top, "")
        uv = lerp(lerp(uv_y, uv_x, s_side, -1600, 200), uv_top, s_top, -1400, 100)

        base = sample("Base", tex["grass"], uv, -1100, -300)
        detail_uv = op(unreal.MaterialExpressionMultiply, uv, scalar("DetailScale", 0.37, -1400, 300), -1250, 250)
        detail = sample("Detail", tex["grass_dry"], detail_uv, -1100, 0)
        normal = sample("Normal", tex["grass_n"], uv, -1100, 600)
        macro_uv = op(unreal.MaterialExpressionDivide, mask(wp, "", -2200, 800, r=True, g=True), scalar("MacroTile", 6000.0, -2200, 900), -1900, 850)
        macro = sample("Macro", tex["macro"], macro_uv, -1100, 900)
        macro2 = sample("Macro", tex["macro"], op(unreal.MaterialExpressionMultiply, macro_uv, None, -1600, 1050, const_b=0.27), -1100, 1150)
        # second texture where the large noise is high
        blend = node(unreal.MaterialExpressionSaturate, -700, 1100)
        mel.connect_material_expressions(op(unreal.MaterialExpressionAdd, op(unreal.MaterialExpressionMultiply,
            op(unreal.MaterialExpressionSubtract, macro2, None, -900, 1100, const_b=0.5), None, -800, 1100, const_b=4.0), None, -750, 1100, const_b=0.5), "", blend, "")
        blend = op(unreal.MaterialExpressionMultiply, blend, scalar("DetailMix", 0.0, -700, 1250), -550, 1150)
        albedo = lerp(base, detail, blend, -400, -100)
        one = node(unreal.MaterialExpressionConstant, -700, 800); one.set_editor_property("r", 1.0)
        shade = lerp(one, op(unreal.MaterialExpressionAdd, macro, None, -800, 900, const_b=0.5), scalar("MacroStrength", 0.5, -700, 1000), -500, 850)
        color = node(unreal.MaterialExpressionVectorParameter, -400, 200)
        color.set_editor_property("parameter_name", "Color")
        color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
        final = op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionMultiply, albedo, shade, -250, 0), color, -100, 50)
        mel.connect_material_property(final, "", unreal.MaterialProperty.MP_BASE_COLOR)
        flat = node(unreal.MaterialExpressionConstant3Vector, -700, 500)
        flat.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 1.0, 1.0))
        mel.connect_material_property(lerp(flat, normal, scalar("NormalStrength", 0.7, -700, 650), -400, 550), "", unreal.MaterialProperty.MP_NORMAL)
        mel.connect_material_property(scalar("Roughness", 0.85, -400, 750), "", unreal.MaterialProperty.MP_ROUGHNESS)
        mel.connect_material_property(scalar("Specular", 0.35, -400, 850), "", unreal.MaterialProperty.MP_SPECULAR)
        mel.recompile_material(mat)
        unreal.EditorAssetLibrary.save_asset(SURF_MAT)
        log("created " + SURF_MAT)

    parent = unreal.load_asset(SURF_MAT)
    mel = unreal.MaterialEditingLibrary
    # name: (base, detail, normal, tile cm, detail mix, detail scale, macro tile, macro strength, color, roughness, normal strength)
    SURF_MIS = {
        "Ground":    ("grass_dry", "dirt", "grass_n", 450.0, 0.75, 0.31, 9000.0, 0.55, (0.62, 0.62, 0.52), 0.92, 0.6),
        "Park":      ("grass", "grass_dry", "grass_n", 300.0, 0.45, 0.37, 4000.0, 0.45, (0.75, 0.78, 0.65), 0.9, 0.6),
        # asphalt: the neutral chipped concrete darkened, with stains of the grunge blended in
        "Asphalt":   ("conc_wall", "grunge", "conc_wall_n", 400.0, 0.3, 0.3, 5000.0, 0.45, (0.30, 0.30, 0.31), 0.85, 0.5),
        "Patch":     ("conc_wall", "conc_wall", "conc_wall_n", 300.0, 0.0, 1.0, 3000.0, 0.3, (0.17, 0.17, 0.18), 0.75, 0.4),
        "Sidewalk":  ("pave", "conc_floor", "pave_n", 220.0, 0.25, 0.41, 3500.0, 0.4, (0.72, 0.70, 0.66), 0.85, 0.8),
        "Concrete":  ("conc_wall", "grunge", "conc_wall_n", 320.0, 0.3, 0.33, 2500.0, 0.35, (0.80, 0.79, 0.76), 0.9, 0.8),
        "Brick":     ("brick", "brick", "brick_n", 220.0, 0.0, 1.0, 2500.0, 0.3, (0.85, 0.80, 0.76), 0.88, 0.9),
        "Plaster":   ("grunge", "conc_wall", "grunge_n", 350.0, 0.3, 0.37, 2500.0, 0.35, (0.92, 0.88, 0.80), 0.9, 0.7),
        "Hospital":  ("grunge", "conc_wall", "grunge_n", 350.0, 0.2, 0.37, 2500.0, 0.25, (1.15, 1.15, 1.12), 0.85, 0.6),
        # painted concrete of the template houses, towers and the skyline (Material Swaps)
        "Facade":    ("conc_wall", "grunge", "conc_wall_n", 300.0, 0.3, 0.45, 2500.0, 0.35, (1.0, 0.95, 0.86), 0.88, 0.6),
        # khaki concrete of the military base walls, weathered red paint of the gas station trim and signs
        "Military":  ("conc_wall", "grunge", "conc_wall_n", 300.0, 0.35, 0.4, 2500.0, 0.35, (0.82, 0.74, 0.52), 0.9, 0.7),
        "PaintRed":  ("grunge", "conc_wall", "grunge_n", 250.0, 0.2, 0.5, 2000.0, 0.25, (1.1, 0.16, 0.12), 0.6, 0.5),
        "Floor":     ("tiles", "tiles", "tiles_n", 160.0, 0.0, 1.0, 2000.0, 0.25, (0.85, 0.83, 0.80), 0.7, 0.8),
    }
    # existing instances are brought up to date, so tuning a row here and running the script again applies it
    for name, (b, d, n, tile_cm, mix, dscale, mtile, mstr, col, rough, nstr) in SURF_MIS.items():
        path = SURF + "MI_DH_" + name
        if exists(path):
            mi = unreal.load_asset(path)
        else:
            mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset("MI_DH_" + name, SURF[:-1], unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        mel.set_material_instance_texture_parameter_value(mi, "Base", tex[b])
        mel.set_material_instance_texture_parameter_value(mi, "Detail", tex[d])
        mel.set_material_instance_texture_parameter_value(mi, "Normal", tex[n])
        for pname, value in (("Tile", tile_cm), ("DetailMix", mix), ("DetailScale", dscale), ("MacroTile", mtile), ("MacroStrength", mstr),
                             ("Roughness", rough), ("NormalStrength", nstr)):
            mel.set_material_instance_scalar_parameter_value(mi, pname, value)
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(col[0], col[1], col[2], 1.0))
        mel.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_asset(path)
        log("surface " + path)
else:
    log("surface textures missing: " + ", ".join(p for p in SURF_TEX.values() if not exists(p)))

# 12) Blood: the FPS template's blood spray (Cascade) copied into /Game/DeadHour/FX, and one deferred decal material for
#     splatter, pools and explosion soot. The splat masks come from the EnGore plugin; its module is Win64-only, so the
#     two textures are copied from the installed plugin like the EasySky files (section 7). The FPS soot texture is
#     copied as a mask so all decals share one sampler. Every texture is capped at 1024.
FX = "/Game/DeadHour/FX/"
BLOOD = FX + "Blood/"
if not exists(FX + "P_DH_BloodHit") and exists("/Game/FPS/Effects/WeaponEffects/BloodImpact/P_blood_splash_02"):
    unreal.EditorAssetLibrary.duplicate_asset("/Game/FPS/Effects/WeaponEffects/BloodImpact/P_blood_splash_02", FX + "P_DH_BloodHit")
    unreal.EditorAssetLibrary.save_asset(FX + "P_DH_BloodHit", False)
    log("copied the blood spray")
engore = glob.glob(os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_plugins_dir()), "Marketplace", "EnGore*", "Content",
                                "EnGoreDismembermentSystem", "Gore", "Mats"))
blood_copied = []
for name in ("T_DIS_Blood01", "T_DIS_Blood03"):
    dst = os.path.join(project_content, "DeadHour", "FX", "Blood", name + ".uasset")
    if engore and not os.path.exists(dst) and os.path.exists(os.path.join(engore[0], name + ".uasset")):
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        for ext in (".uasset", ".uexp", ".ubulk"):
            if os.path.exists(os.path.join(engore[0], name + ext)):
                shutil.copyfile(os.path.join(engore[0], name + ext), dst[:-7] + ext)
        blood_copied.append(name)
if blood_copied:
    unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([BLOOD[:-1]], True)
    log("copied EnGore blood masks: " + ", ".join(blood_copied))
# the template's bullet hole decal (plain material, 512 texture) copied so it gets cooked
if not exists(FX + "M_DH_BulletHole") and exists("/Game/FPS/Effects/Materials/Decals/M_Decal_BulletHole"):
    unreal.EditorAssetLibrary.duplicate_asset("/Game/FPS/Effects/Materials/Decals/M_Decal_BulletHole", FX + "M_DH_BulletHole")
    unreal.EditorAssetLibrary.save_asset(FX + "M_DH_BulletHole", False)
    log("copied the bullet hole decal")
# its chipped ring is light concrete and read as a white speck on asphalt: darken the copy once
hole = unreal.load_asset(FX + "M_DH_BulletHole") if exists(FX + "M_DH_BulletHole") else None
if hole:
    hmel = unreal.MaterialEditingLibrary
    src = hmel.get_material_property_input_node(hole, unreal.MaterialProperty.MP_BASE_COLOR)
    if isinstance(src, unreal.MaterialExpressionTextureSample):
        mul = hmel.create_material_expression(hole, unreal.MaterialExpressionMultiply, -150, -250)
        hmel.connect_material_expressions(src, "RGB", mul, "A")
        bright = hmel.create_material_expression(hole, unreal.MaterialExpressionScalarParameter, -400, -150)
        bright.set_editor_property("parameter_name", "Brightness")
        bright.set_editor_property("default_value", 0.3)
        hmel.connect_material_expressions(bright, "", mul, "B")
        hmel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
        hmel.recompile_material(hole)
        unreal.EditorAssetLibrary.save_asset(FX + "M_DH_BulletHole", False)
        log("darkened the bullet hole decal")
if not exists(BLOOD + "T_DH_Scorch") and exists("/Game/FPS/Effects/Textures/Decals/T_ExplosionDecal"):
    unreal.EditorAssetLibrary.duplicate_asset("/Game/FPS/Effects/Textures/Decals/T_ExplosionDecal", BLOOD + "T_DH_Scorch")
for name in ("T_DIS_Blood01", "T_DIS_Blood03", "T_DH_Scorch"):
    t = unreal.load_asset(BLOOD + name) if exists(BLOOD + name) else None
    if not t:
        continue
    changed = False
    if t.get_editor_property("max_texture_size") != 1024:
        t.set_editor_property("max_texture_size", 1024); changed = True
    if t.get_editor_property("compression_settings") != unreal.TextureCompressionSettings.TC_MASKS:
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        t.set_editor_property("srgb", False); changed = True
    if changed or name in blood_copied:
        unreal.EditorAssetLibrary.save_loaded_asset(t, False)
        log("prepared " + name)

DECAL_MAT = FX + "M_DH_Decal"
if exists(BLOOD + "T_DIS_Blood01") and not exists(DECAL_MAT):
    mel = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_DH_Decal", FX[:-1], unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)

    def dnode(cls, x, y):
        return mel.create_material_expression(mat, cls, x, y)

    def dscalar(name, value, x, y):
        s = dnode(unreal.MaterialExpressionScalarParameter, x, y)
        s.set_editor_property("parameter_name", name)
        s.set_editor_property("default_value", value)
        return s

    def dop(cls, a, b, x, y, const_b=None):
        o = dnode(cls, x, y)
        mel.connect_material_expressions(a, "", o, "A")
        if b is not None:
            mel.connect_material_expressions(b, "", o, "B")
        elif const_b is not None:
            o.set_editor_property("const_b", const_b)
        return o

    tex = dnode(unreal.MaterialExpressionTextureSampleParameter2D, -900, 0)
    tex.set_editor_property("parameter_name", "Mask")
    tex.set_editor_property("texture", unreal.load_asset(BLOOD + "T_DIS_Blood01"))
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    # the mask's red channel, cut off and sharpened into a hard wet edge, faded by the decal's lifetime
    edge = dnode(unreal.MaterialExpressionSaturate, -400, 100)
    mel.connect_material_expressions(dop(unreal.MaterialExpressionMultiply, dop(unreal.MaterialExpressionSubtract, tex, dscalar("Cutoff", 0.2, -900, 250), -650, 100),
                                         dscalar("Sharpness", 4.0, -900, 350), -500, 100), "", edge, "")
    life = dnode(unreal.MaterialExpressionDecalLifetimeOpacity, -400, 300)
    opacity = dop(unreal.MaterialExpressionMultiply, dop(unreal.MaterialExpressionMultiply, edge, dscalar("Opacity", 1.0, -400, 220), -250, 150), life, -120, 200)
    mel.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    color = dnode(unreal.MaterialExpressionVectorParameter, -650, -250)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.16, 0.006, 0.004, 1.0))
    # thick blood in the middle is darker than the thin edge
    darken = dnode(unreal.MaterialExpressionLinearInterpolate, -400, -150)
    one = dnode(unreal.MaterialExpressionConstant, -650, -100); one.set_editor_property("r", 1.0)
    mel.connect_material_expressions(one, "", darken, "A")
    mel.connect_material_expressions(dscalar("Thick", 0.55, -650, -30), "", darken, "B")
    mel.connect_material_expressions(tex, "", darken, "Alpha")
    mel.connect_material_property(dop(unreal.MaterialExpressionMultiply, color, darken, -200, -200), "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(dscalar("Roughness", 0.2, -200, 0), "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(dscalar("Specular", 0.5, -200, 60), "", unreal.MaterialProperty.MP_SPECULAR)
    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(DECAL_MAT)
    log("created " + DECAL_MAT)

# name: (mask, cutoff, sharpness, opacity, color, thick, roughness)
DECALS = {
    "BloodSplat": ("T_DIS_Blood01", 0.3, 5.0, 0.95, (0.085, 0.004, 0.003), 0.55, 0.2),
    "BloodSpray": ("T_DIS_Blood03", 0.2, 6.0, 0.95, (0.1, 0.005, 0.004), 0.6, 0.25),
    "BloodPool":  ("T_DIS_Blood01", 0.04, 8.0, 0.98, (0.055, 0.002, 0.002), 0.5, 0.1),
    "Scorch":     ("T_DH_Scorch", 0.04, 3.0, 1.0, (0.012, 0.011, 0.01), 0.6, 0.95),
}
if exists(DECAL_MAT):
    mel = unreal.MaterialEditingLibrary
    parent = unreal.load_asset(DECAL_MAT)
    for name, (mask, cut, sharp, opa, col, thick, rough) in DECALS.items():
        path = FX + "MI_DH_" + name
        if not exists(BLOOD + mask):
            continue
        mi = unreal.load_asset(path) if exists(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_DH_" + name, FX[:-1], unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, parent)
        mel.set_material_instance_texture_parameter_value(mi, "Mask", unreal.load_asset(BLOOD + mask))
        for pname, value in (("Cutoff", cut), ("Sharpness", sharp), ("Opacity", opa), ("Thick", thick), ("Roughness", rough)):
            mel.set_material_instance_scalar_parameter_value(mi, pname, value)
        mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(col[0], col[1], col[2], 1.0))
        mel.update_material_instance(mi)
        unreal.EditorAssetLibrary.save_asset(path)
        log("decal " + path)

# 13) Ambience: the Procedural Building Generator's wind loops and metal rattles copied into /Game/DeadHour/Audio so they
#     get cooked (birds come from the always-cooked FPS sound folder).
AUDIO = "/Game/DeadHour/Audio/"
PBG_SOUND = "/Game/ProceduralBuildingGenerator/Sound/Wav/"
ambience_copied = []
for src in ["AmbientLooping/Wind_Breeze05", "AmbientLooping/WindExterior02"] +            ["AmbientNonLoop/MetalPanel_ThinRattle_0%d" % i for i in range(1, 7)] +            ["AmbientNonLoop/MetalPanel_VibrateRattle_0%d" % i for i in range(1, 4)]:
    name = src.split("/")[-1]
    if not exists(AUDIO + name) and exists(PBG_SOUND + src):
        unreal.EditorAssetLibrary.duplicate_asset(PBG_SOUND + src, AUDIO + name)
        unreal.EditorAssetLibrary.save_asset(AUDIO + name, False)
        ambience_copied.append(name)
if ambience_copied:
    log("copied ambience: " + ", ".join(ambience_copied))

# 14) Voices: none of the packs has any (infected, bosses, the survivor) or a horde siren, so Scripts/GenerateSounds.py
#     synthesizes them into Saved/GeneratedAudio (run it with a normal Python that has numpy). They are imported into
#     /Game/DeadHour/Audio/Generated; a WAV newer than its asset is imported again.
import os
GEN_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "GeneratedAudio")
GEN = "/Game/DeadHour/Audio/Generated"
gen_content = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), "DeadHour", "Audio", "Generated")
if os.path.isdir(GEN_DIR):
    tasks = []
    for f in sorted(os.listdir(GEN_DIR)):
        if not f.lower().endswith(".wav"):
            continue
        name = f[:-4]
        asset_file = os.path.join(gen_content, name + ".uasset")
        wav = os.path.join(GEN_DIR, f)
        if os.path.exists(asset_file) and os.path.getmtime(asset_file) >= os.path.getmtime(wav):
            continue
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", wav)
        task.set_editor_property("destination_path", GEN)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
        log("imported %d generated sounds into %s" % (len(tasks), GEN))
else:
    log("no generated sounds: run Scripts/GenerateSounds.py first")

# 14) Cook list: the cooker does not follow config, so the assets Dead Hour Assets points at were brought in by cooking
#     their pack folders whole (DirectoriesToAlwaysCook), with every unused model, texture and sound in them. The cook
#     list in /Game/DeadHour (always cooked) soft-references each asset path the config files name; the cooker follows
#     those with their dependencies. Re-run the script after pointing a setting at an asset from a new place.
import glob
import re
COOK_LIST = "/Game/DeadHour/DH_CookList"
proj = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
config_text = "".join(open(p, encoding="utf-8", errors="replace").read() for p in sorted(glob.glob(proj + "Config/*.ini")))
wanted = set()
for path in re.findall(r"/Game/[A-Za-z0-9_/]+(?:\.[A-Za-z0-9_]+)?", config_text):
    pkg, _, name = path.partition(".")
    if pkg.startswith("/Game/DeadHour/") or not exists(pkg):
        continue  # always cooked anyway, or a folder
    name = name[:-2] if name.endswith("_C") else name  # a Blueprint class: the Blueprint brings it along
    wanted.add(pkg + "." + (name or pkg.rsplit("/", 1)[1]))
wanted = sorted(wanted)
cook_list = unreal.load_asset(COOK_LIST) if exists(COOK_LIST) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
    COOK_LIST.rsplit("/", 1)[1], COOK_LIST.rsplit("/", 1)[0], unreal.DHCookList, unreal.DataAssetFactory())
have = [p.export_text() for p in cook_list.get_editor_property("assets")]
if have != wanted:
    cook_list.set_editor_property("assets", [unreal.SoftObjectPath(p) for p in wanted])
    unreal.EditorAssetLibrary.save_loaded_asset(cook_list, False)
    log("cook list: %d assets" % len(wanted))

log("done")
