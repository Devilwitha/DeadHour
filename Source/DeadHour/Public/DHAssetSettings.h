#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "DHTypes.h"
#include "DHAssetSettings.generated.h"

class USkeletalMesh;
class UStaticMesh;
class UAnimInstance;
class UAnimMontage;
class USoundBase;
class UMaterialInterface;
class UNiagaraSystem;
class UAnimSequence;
class UParticleSystem;
class UTextureRenderTarget2D;
class UMaterialParameterCollection;

/** Optional art for one weapon. Leave empty to keep the placeholder gun. */
USTRUCT(BlueprintType)
struct FDHWeaponVisual
{
	GENERATED_BODY()

	/** Use either a static or a skeletal weapon mesh (most Fab weapon packs ship skeletal ones). */
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<UStaticMesh> StaticMesh;
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<USkeletalMesh> SkeletalMesh;
	/** Offset of the weapon relative to the first person camera (hip position). */
	UPROPERTY(EditAnywhere, Category = "Weapon") FTransform FirstPersonTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, 0.f));
	/** Offset relative to the right hand socket of the character mesh (what other players see). */
	UPROPERTY(EditAnywhere, Category = "Weapon") FTransform ThirdPersonTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, 0.f));
	/** Socket on the weapon mesh where tracers / muzzle flash start. */
	UPROPERTY(EditAnywhere, Category = "Weapon") FName MuzzleSocket = TEXT("Muzzle");
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<USoundBase> FireSound;
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<USoundBase> ReloadSound;
	/** First person arm animations: path prefix of the sequences, e.g. /Game/FPS/Animations/FPP/AR/A_FPP_AR_
	 *  (Idle, Walk, Tactical_Sprint, Ironsight_Pose, Shot, Ironsight_Shot, Reload, Equip). */
	UPROPERTY(EditAnywhere, Category = "Weapon") FString FPAnimPrefix;
	/** How the arms' weapon bone holds the gun (FPS template: the inverse of the bone in the ironsight pose). */
	UPROPERTY(EditAnywhere, Category = "Weapon") FRotator FPGripRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, Category = "Weapon") FVector FPGripOffset = FVector::ZeroVector;
	/** Socket on the weapon that lies on the iron sight line, X axis pointing down the barrel. */
	UPROPERTY(EditAnywhere, Category = "Weapon") FName AimSocket = TEXT("aimSocket");
	/** How far in front of the eye the rear sight sits when aiming (cm). */
	UPROPERTY(EditAnywhere, Category = "Weapon") float AimEyeDistance = 14.f;
	/** Hip fire: added to the project's First Person Hip Offset for this weapon (X forward, Y right, Z up, cm). */
	UPROPERTY(EditAnywhere, Category = "Weapon") FVector FPHipOffset = FVector::ZeroVector;
	/** Hip fire: added to the project's First Person Hip Rotation for this weapon. */
	UPROPERTY(EditAnywhere, Category = "Weapon") FRotator FPHipRotation = FRotator::ZeroRotator;
	/** Aiming through an optic: added to the eye distance, for guns whose optic rail sits further
	 *  from the iron sight than on the FPS template guns (optic socket - aim socket + 5.4 cm along the barrel). */
	UPROPERTY(EditAnywhere, Category = "Weapon") float OpticEyeOffset = 0.f;
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<UNiagaraSystem> MuzzleFlashFX;
	UPROPERTY(EditAnywhere, Category = "Weapon") FName MuzzleFlashSocket = TEXT("muzzleFlash");
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<UNiagaraSystem> ShellEjectFX;
	UPROPERTY(EditAnywhere, Category = "Weapon") FName ShellSocket = TEXT("bulletCaseSocket");
	/** Played on the gun's own skeleton with every shot (bolt or pump moving), skeletal guns only. */
	UPROPERTY(EditAnywhere, Category = "Weapon") TSoftObjectPtr<UAnimSequence> GunFireAnim;
};

/** One more model for a kind of set dressing; the city picks one of a kind's models per spot. */
USTRUCT(BlueprintType)
struct FDHPropVariant
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "World") EDHProp Prop = EDHProp::Box;
	UPROPERTY(EditAnywhere, Category = "World") TSoftObjectPtr<UStaticMesh> Mesh;
};

/** A model for a kind of loot container, optionally with a second look once it has been searched
 *  (an open lid). Each container picks one of its kind's models by where it stands. */
USTRUCT(BlueprintType)
struct FDHContainerModel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "World") EDHContainer Kind = EDHContainer::Crate;
	UPROPERTY(EditAnywhere, Category = "World") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, Category = "World") TSoftObjectPtr<UStaticMesh> Empty;
	/** Footprint (cm) the model is fitted into; zero keeps the kind's box. */
	UPROPERTY(EditAnywhere, Category = "World") FVector2D Footprint = FVector2D::ZeroVector;
};

/** A slot of NPC gear: one of the options, worn with the given chance. */
USTRUCT(BlueprintType)
struct FDHNPCGear
{
	GENERATED_BODY()

	/** One of these is worn (picked at random), following the body's animation. */
	UPROPERTY(EditAnywhere, Category = "NPC") TArray<TSoftObjectPtr<USkeletalMesh>> Options;
	UPROPERTY(EditAnywhere, Category = "NPC") float Chance = 0.65f;
};

/** Something an NPC carries in its hand (a static mesh), and the item it may drop. */
USTRUCT(BlueprintType)
struct FDHHeldItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UStaticMesh> Mesh;
	UPROPERTY(EditAnywhere, Category = "NPC") FName Socket = TEXT("hand_r");
	/** Relative to the socket. */
	UPROPERTY(EditAnywhere, Category = "NPC") FTransform Offset;
	/** Left behind now and then when the NPC dies (None: never). */
	UPROPERTY(EditAnywhere, Category = "NPC") EDHItem Item = EDHItem::None;
};

/** Look and animations of a kind of NPC (deer, bandits). Move speeds are the cm/s at which the
 *  animation's feet do not slide; a missing animation is skipped. */
USTRUCT(BlueprintType)
struct FDHNPCVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<USkeletalMesh> Mesh;
	/** Mesh placement in the capsule (models face +Y: yaw -90; feet at the capsule bottom). */
	UPROPERTY(EditAnywhere, Category = "NPC") FTransform MeshTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -90.f));
	/** Worn on top of the body (helmets, backpacks, armour): one slot after the other, each rolled on its own. */
	UPROPERTY(EditAnywhere, Category = "NPC") TArray<FDHNPCGear> Gear;
	/** Body colours (the material's "Tint" parameter), one picked per NPC; empty keeps the model's own. */
	UPROPERTY(EditAnywhere, Category = "NPC") TArray<FLinearColor> Tints;
	/** Carried gun (skeletal), attached to HandSocket. */
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<USkeletalMesh> Gun;
	UPROPERTY(EditAnywhere, Category = "NPC") FName HandSocket = TEXT("hand_r");
	/** Antlers worn by the stag (deer only), attached to HornsSocket. */
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UStaticMesh> Horns;
	UPROPERTY(EditAnywhere, Category = "NPC") FName HornsSocket = TEXT("Antlers");
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Idle;
	/** Played now and then while standing (grazing, looking about). */
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> IdleAlt;
	/** Standing while fighting (aiming). */
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Combat;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Walk;
	UPROPERTY(EditAnywhere, Category = "NPC") float WalkSpeed = 120.f;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Run;
	UPROPERTY(EditAnywhere, Category = "NPC") float RunSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Sprint;
	UPROPERTY(EditAnywhere, Category = "NPC") float SprintSpeed = 0.f;
	/** Strafing at run speed (with Run as forward). */
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> RunBack;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> RunLeft;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> RunRight;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Attack;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UAnimSequence> Reload;
	UPROPERTY(EditAnywhere, Category = "NPC") TArray<TSoftObjectPtr<UAnimSequence>> Hit;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<USoundBase> AttackSound;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<USoundBase> AlertSound;
	UPROPERTY(EditAnywhere, Category = "NPC") TSoftObjectPtr<UNiagaraSystem> MuzzleFlashFX;
};

/** Model of a melee weapon and how the first person arms hold it. */
USTRUCT(BlueprintType)
struct FDHMeleeVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Melee") TSoftObjectPtr<UStaticMesh> Mesh;
	/** Relative to the arms' weapon bone (First Person Weapon Bone). */
	UPROPERTY(EditAnywhere, Category = "Melee") FRotator GripRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, Category = "Melee") FVector GripOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, Category = "Melee") float Scale = 1.f;
};

/** Optional model for a weapon attachment. Leave empty to get a placeholder shape. */
USTRUCT(BlueprintType)
struct FDHModVisual
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Attachment") TSoftObjectPtr<UStaticMesh> Mesh;
	/** Socket on the weapon mesh (FPS template weapons: optic, muzzle, accessory). */
	UPROPERTY(EditAnywhere, Category = "Attachment") FName Socket;
	/** Optics: socket on the attachment on its sight line (used for aiming down sights). */
	UPROPERTY(EditAnywhere, Category = "Attachment") FName AimSocket = TEXT("aimSocket");
	/** Offset relative to the socket. */
	UPROPERTY(EditAnywhere, Category = "Attachment") FTransform Offset;
};

/** Modular pieces of one building style (Survival Game Kit V2 build parts: 350 cm wide, 280 cm tall,
 *  pivot in the middle). Walk-in buildings are put together from them; empty pieces become tinted boxes. */
/** Models of a crop from seedling to ripe (4 stages). */
USTRUCT(BlueprintType)
struct FDHCropMeshes
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) TArray<TSoftObjectPtr<UStaticMesh>> Stages;
};

USTRUCT(BlueprintType)
struct FDHBuildingStyle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> Wall;
	/** Wall with a window opening. */
	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> Window;
	/** Wall with a doorway (no door leaf). */
	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> Door;
	/** Low wall: roof parapets and railings. */
	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> ShortWall;
	/** Floor tile of one cell (drawn only, the walkable slab is separate). */
	UPROPERTY(EditAnywhere, Category = "Building") TSoftObjectPtr<UStaticMesh> Floor;
};

/**
 * Hook your own Fab / Marketplace assets into the game:
 * Editor > Project Settings > Game > Dead Hour Assets. Everything is optional,
 * empty entries fall back to the built-in placeholder shapes.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Dead Hour Assets"))
class DEADHOUR_API UDHAssetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UDHAssetSettings();

	static const UDHAssetSettings* Get() { return GetDefault<UDHAssetSettings>(); }

	// ---------- Player ----------
	UPROPERTY(Config, EditAnywhere, Category = "Player") TSoftObjectPtr<USkeletalMesh> PlayerMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Player") TSoftClassPtr<UAnimInstance> PlayerAnimClass;
	/** Mannequin-style meshes usually need Z -92 and Yaw -90. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FTransform PlayerMeshTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -92.f));
	/** Bone the weapon is attached to for other players. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FName HandSocket = TEXT("hand_r");
	/** Other players hold their gun with the bandit's rifle animations (idle, aim, jog four ways, fire, reload)
	 *  instead of Player Anim Class. Needs a body on the bandit's skeleton; the gun at Hand Socket is turned so its
	 *  barrel runs like the bandit rifle's. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") bool bPlayerRifleAnims = false;
	/** Clothes colours of the survivors (the body material's "Tint"), one per player by player id. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") TArray<FLinearColor> PlayerTints;
	/** Bone the head hitbox follows (headshots). */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FName HeadBone = TEXT("head");
	/** First person arms (FPS template: SKM_Manny_Simple). Weapons with an FPAnimPrefix are held by them. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") TSoftObjectPtr<USkeletalMesh> FirstPersonArms;
	/** Arms relative to the camera: the head bone should end up at the camera. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FTransform FirstPersonArmsTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(-0.663f, 0.f, -162.575f));
	UPROPERTY(Config, EditAnywhere, Category = "Player") FName FirstPersonWeaponBone = TEXT("weapon_r");
	/** Bones hidden on the first person body (head, legs). */
	UPROPERTY(Config, EditAnywhere, Category = "Player") TArray<FName> FirstPersonHiddenBones;
	/** Hip fire pose of the first person weapons, like in most shooters: where the rear sight rests compared to
	 *  aiming down the sights (X forward, Y right, Z up, cm) and how the barrel is turned in and canted. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FVector FirstPersonHipOffset = FVector(1.f, 11.f, -7.f);
	UPROPERTY(Config, EditAnywhere, Category = "Player") FRotator FirstPersonHipRotation = FRotator(-1.f, -4.f, -6.f);

	// ---------- Weapons ----------
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TMap<EDHWeaponId, FDHWeaponVisual> Weapons;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> HitMarkerSound;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> KillConfirmSound;
	/** Attachment models (red dot, scopes, suppressor, laser) crafted at the workbench. */
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TMap<EDHMod, FDHModVisual> ModVisuals;
	/** Paint jobs 1..3 at the workbench: replace the weapon's first material slot. */
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TArray<TSoftObjectPtr<UMaterialInterface>> WeaponSkins;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> CraftSound;
	/** Bullet impacts on the world and on characters / zombies. */
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<UNiagaraSystem> ImpactFX;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<UNiagaraSystem> FleshImpactFX;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> ImpactSound;

	// ---------- Gameplay ----------
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<UStaticMesh> GrenadeMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<UNiagaraSystem> ExplosionFX;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> ExplosionSound;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> GrenadeThrowSound;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> GrenadeBounceSound;
	/** Supplies dropped by the infected, cash, level up. */
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> PickupSound;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> LevelUpSound;
	/** Sentry turret: gun on top (skeletal, points along +Y like the template guns), a box beside it, its shot. */
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USkeletalMesh> TurretGunMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<UStaticMesh> TurretAmmoMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> TurretFireSound;
	/** Placing a claymore or turret. */
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<USoundBase> DeploySound;
	/** Red barrels on the streets that blow up when shot. */
	UPROPERTY(Config, EditAnywhere, Category = "Gameplay") TSoftObjectPtr<UStaticMesh> ExplosiveBarrelMesh;

	// ---------- UI ----------
	UPROPERTY(Config, EditAnywhere, Category = "UI") TSoftObjectPtr<USoundBase> MenuMusic;
	UPROPERTY(Config, EditAnywhere, Category = "UI") TSoftObjectPtr<USoundBase> MenuClickSound;

	// ---------- Zombies ----------
	/** One is picked at random for every zombie. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USkeletalMesh>> ZombieMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftClassPtr<UAnimInstance> ZombieAnimClass;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") FTransform ZombieMeshTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -90.f));
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<UAnimMontage> ZombieAttackMontage;
	/** Vector parameter tinted on every zombie material, so human models look infected (UE mannequin: "Paint Tint"). */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") FName ZombieTintParameter;
	/** One is picked at random per zombie. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<FLinearColor> ZombieTints;
	/** Voices, one picked at random each time and pitched by type (Brutes and bosses deeper, Runners and Screamers
	 *  higher): moans of a shambling one (also heard far off at night), short hard growls of one that chases you, a
	 *  snarl with every swing, a cry when hit, the last breath. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieGrowls;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieChaseGrowls;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieAttackVoices;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombiePainSounds;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieDeathSounds;
	/** The Screamer's call, the Behemoth's roar, the Matriarch's shriek (carry far), the Spitter's retch. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieScreams;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> BossRoars;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> MatriarchShrieks;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> SpitterSounds;
	/** The swoosh of a swing, under the snarl. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<USoundBase> ZombieAttackSound;
	/** Steps of the infected near you (FootstepSounds when empty), heavier for Brutes and bosses. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieStepSounds;
	/** Played for everyone when the midnight horde starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<USoundBase> HordeStartSound;

	// ---------- Slim infected ----------
	/** Dead survivors among the Big Zombies: a mannequin body driven like the NPCs (idle, then walk, run and sprint by
	 *  speed, attacks on top), in survivor gear (Gear) with an infected skin (Tints; the special types keep their colour). */
	UPROPERTY(Config, EditAnywhere, Category = "Slim Infected") FDHNPCVisual Infected;
	/** Bodies to pick from (Infected.Mesh when empty); they must play Infected's animations (same or compatible skeleton). */
	UPROPERTY(Config, EditAnywhere, Category = "Slim Infected") TArray<TSoftObjectPtr<USkeletalMesh>> InfectedBodies;
	/** Worn by every armored one (riot helmet, armour) instead of the random gear. */
	UPROPERTY(Config, EditAnywhere, Category = "Slim Infected") TArray<TSoftObjectPtr<USkeletalMesh>> InfectedArmor;
	/** Swings, one at random each time (Infected.Attack when empty). */
	UPROPERTY(Config, EditAnywhere, Category = "Slim Infected") TArray<TSoftObjectPtr<UAnimSequence>> InfectedAttacks;
	/** Chance per type that an infected is slim instead of a Big Zombie (types not listed: never). */
	UPROPERTY(Config, EditAnywhere, Category = "Slim Infected") TMap<EDHZombieType, float> InfectedChance;

	// ---------- Looters ----------
	/** Survivors from the shanty camps outside the city who ransack containers by day. Idle and Combat are the stance
	 *  with the weapon, IdleAlt resting by the camp fire, Walk / Run (with RunBack, RunLeft, RunRight) the gaits,
	 *  Attack a swing, AttackSound the swoosh. */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") FDHNPCVisual Looter;
	/** Bodies to pick from (Looter.Mesh when empty); they must play Looter's animations (same or compatible skeleton). */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TArray<TSoftObjectPtr<USkeletalMesh>> LooterBodies;
	/** Swings, one at random each time (Looter.Attack when empty). */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TArray<TSoftObjectPtr<UAnimSequence>> LooterAttacks;
	/** Weapons in the hand, one per looter. */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TArray<FDHHeldItem> LooterWeapons;
	/** Searching a container on the floor / at hip height (a car trunk). */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TSoftObjectPtr<UAnimSequence> LooterSearch;
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TSoftObjectPtr<UAnimSequence> LooterSearchHigh;
	/** A swing that lands. */
	UPROPERTY(Config, EditAnywhere, Category = "Looters") TSoftObjectPtr<USoundBase> LooterHitSound;

	// ---------- Gore zombie ----------
	/** A zombie that comes apart. Worn whole (one mesh) until a limb is shot off, then rebuilt from the torso and the parts
	 *  below so the cut piece can fly. When set, every infected wears it instead of Zombie Meshes. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<USkeletalMesh> GoreZombieMesh;
	/** Worn over it by about half of them. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<USkeletalMesh> GoreZombieShirt;
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftClassPtr<UAnimInstance> GoreZombieAnimClass;
	/** Relative to the capsule (half height 90). */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") FTransform GoreZombieTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -90.f), FVector(0.9f));
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<UAnimMontage> GoreZombieAttackMontage;
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<UAnimMontage> GoreZombieScreamMontage;
	/** Top speed of the walk/run blend space (model units); faster or bigger infected play it faster or slower. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") float GoreZombieAnimSpeed = 240.f;
	/** One of each is picked per zombie, for the material slots named below. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TArray<TSoftObjectPtr<UMaterialInterface>> GoreZombieSkins;
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TArray<TSoftObjectPtr<UMaterialInterface>> GoreZombieClothes;
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") FName GoreZombieSkinSlot;
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") FName GoreZombieClothesSlot;
	/** The torso the parts hang on; it carries the animation. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<USkeletalMesh> GoreZombieTorso;
	/** The parts, all on the torso's skeleton, in this order: head; left upper arm, forearm, hand; right upper arm, forearm,
	 *  hand; left thigh, shin, foot; right thigh, shin, foot. */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TArray<TSoftObjectPtr<USkeletalMesh>> GoreZombieLimbs;
	/** Blood where a limb comes off (empty: Flesh Impact FX). */
	UPROPERTY(Config, EditAnywhere, Category = "Gore Zombie") TSoftObjectPtr<UNiagaraSystem> GoreFX;

	// ---------- World ----------
	/** Building models are fitted into the city lots (keep their proportions). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftObjectPtr<UStaticMesh>> BuildingMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftObjectPtr<UStaticMesh>> CarMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<EDHContainer, TSoftObjectPtr<UStaticMesh>> ContainerMeshes;
	/** More looks per container kind (used instead of Container Meshes for the kinds listed here). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<FDHContainerModel> ContainerModels;
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<EDHBuildPiece, TSoftObjectPtr<UStaticMesh>> BuildPieceMeshes;
	/** Set dressing at its own size (street lamps, containers, cranes, barriers...). Missing entries become tinted boxes. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<EDHProp, TSoftObjectPtr<UStaticMesh>> PropMeshes;
	/** More models per kind of set dressing, on top of Prop Meshes (the city picks one per spot). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<FDHPropVariant> PropVariants;
	/** Surface materials of the generated city, by part (Ground, Road, Sidewalk, BuildingA...).
	 *  Parts left out keep their plain tint. The materials are projected in world space, so any box size tiles evenly. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<FName, TSoftObjectPtr<UMaterialInterface>> CitySurfaces;
	/** Materials of the city's models swapped for others (the template's grey grid on houses, towers and the skyline). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<TSoftObjectPtr<UMaterialInterface>, TSoftObjectPtr<UMaterialInterface>> MaterialSwaps;
	/** Enterable houses: Blueprints built from static meshes (plus box components as stair ramps).
	 *  The city draws their parts instanced, so a whole street of houses costs a few draw calls. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftClassPtr<AActor>> HouseBlueprints;
	/** Walk-in buildings by style: 0 stone, 1 wood, 2 metal, 3 bare (construction sites). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<FDHBuildingStyle> BuildingStyles;
	/** Wrecks: vehicle Blueprints made of static meshes (frame, doors, hood...), drawn instanced like the houses.
	 *  Their front points along +Y. They replace Car Meshes when set. */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftClassPtr<AActor>> CarBlueprints;
	/** Weapon workbench model, fitted to a 200 x 90 cm table (empty = placeholder table). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TSoftObjectPtr<UStaticMesh> WorkbenchMesh;

	// ---------- Base ----------
	/** Door leaf, hinge at its origin, swinging inside a door frame (Build Piece Meshes > Door). */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UStaticMesh> DoorLeafMesh;
	/** Wind turbine rotor, spins around its X axis on top of the turbine mast. */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UStaticMesh> TurbineBladesMesh;
	/** Sprinkler head, spins on top of the sprinkler base. */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UStaticMesh> SprinklerHeadMesh;
	/** Lamp on top of the lamp post (empty = a glowing ball). */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UStaticMesh> LampHeadMesh;
	/** Crops from seedling to ripe. */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TMap<EDHCrop, FDHCropMeshes> CropMeshes;
	/** Additive flame material for campfires and flame traps (cards of the engine plane). */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UMaterialInterface> FireMaterial;
	/** Engine hum while a generator runs (looped). */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<USoundBase> GeneratorSound;
	/** Crackle of a lit campfire (looped). */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<USoundBase> FireSound;
	/** Placing a piece in build mode. */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<USoundBase> BuildSound;
	/** Sparks of a shock fence hitting something. */
	UPROPERTY(Config, EditAnywhere, Category = "Base") TSoftObjectPtr<UNiagaraSystem> ShockFX;

	// ---------- throwables ----------
	/** Models are scaled to a real size (bottle 28 cm, cans 14 cm), so packs with huge meshes work too. */
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<UStaticMesh> MolotovMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<UStaticMesh> FlashbangMesh;
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<UStaticMesh> SmokeGrenadeMesh;
	/** Glass shattering into flames. */
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<USoundBase> MolotovSound;
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<USoundBase> FlashbangSound;
	/** Hiss of the smoke pouring out. */
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<USoundBase> SmokeSound;
	/** The smoke cloud (spawned again every few seconds while the cloud lasts). */
	UPROPERTY(Config, EditAnywhere, Category = "Throwables") TSoftObjectPtr<UNiagaraSystem> SmokeFX;

	// ---------- melee ----------
	UPROPERTY(Config, EditAnywhere, Category = "Melee") TMap<EDHItem, FDHMeleeVisual> MeleeWeapons;
	/** First person arms swing (played over the gun's set while the gun is put away). */
	UPROPERTY(Config, EditAnywhere, Category = "Melee") TSoftObjectPtr<UAnimSequence> MeleeSwingAnim;
	/** Pose the swing is added onto when it is an additive animation (the knife set's idle). */
	UPROPERTY(Config, EditAnywhere, Category = "Melee") TSoftObjectPtr<UAnimSequence> MeleeIdleAnim;
	/** Part of the swing animation that is shown (seconds), so a slow knife flourish fits a quick swing. */
	UPROPERTY(Config, EditAnywhere, Category = "Melee") float MeleeSwingStart = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Melee") float MeleeSwingEnd = 0.f;
	UPROPERTY(Config, EditAnywhere, Category = "Melee") TSoftObjectPtr<USoundBase> MeleeSwingSound;
	UPROPERTY(Config, EditAnywhere, Category = "Melee") TSoftObjectPtr<USoundBase> MeleeHitSound;

	// ---------- NPCs ----------
	/** Rain around the camera: drops with splashes close by (spawn parameter "SplashDensity"), the curtain further
	 *  out ("RainDensity", "RainVelocity", "RainColor"), and drifting mist for storms and fog ("MistDensity",
	 *  "MistVelocity"). */
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UParticleSystem> RainFX;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UParticleSystem> HeavyRainFX;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UParticleSystem> StormRainFX;
	/** The rain materials hide drops under roofs: a top-down depth capture goes into this target, and the
	 *  capture's place, width and depth range into this parameter collection (EasySky V2 layout). */
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UTextureRenderTarget2D> RainDepthTarget;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UMaterialParameterCollection> RainParameters;
	/** Volumetric clouds (not on phones); their cover follows the weather. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UMaterialInterface> CloudMaterial;
	/** Sky dome with stars and the moon (an "Is Sky" material: "StarsMult", "MoonVector", "MoonOpacity"). */
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UStaticMesh> SkyDome;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<UMaterialInterface> SkyDomeMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<USoundBase> RainSound;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<USoundBase> WindSound;
	/** Close thunder claps, and a distant rumble. */
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TArray<TSoftObjectPtr<USoundBase>> ThunderSounds;
	UPROPERTY(Config, EditAnywhere, Category = "Weather") TSoftObjectPtr<USoundBase> DistantThunderSound;

	UPROPERTY(Config, EditAnywhere, Category = "NPC") FDHNPCVisual Deer;
	UPROPERTY(Config, EditAnywhere, Category = "NPC") FDHNPCVisual Bandit;

	// ---------- Blood and effects ----------
	/** Blood spraying out of a hit body (a Cascade system; used instead of Flesh Impact FX when set). */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TSoftObjectPtr<UParticleSystem> BloodHitFX;
	/** Splatter put on the wall or floor behind a body hit, and drops below it (deferred decals, one picked at random). */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TArray<TSoftObjectPtr<UMaterialInterface>> BloodSplatDecals;
	/** Pools spreading under the dead and where a limb comes off. */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TArray<TSoftObjectPtr<UMaterialInterface>> BloodPoolDecals;
	/** Soot left on the ground by an explosion. */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TSoftObjectPtr<UMaterialInterface> ScorchDecal;
	/** Holes left by bullets in walls, floors and props (one picked at random). */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TArray<TSoftObjectPtr<UMaterialInterface>> BulletHoleDecals;
	/** A bullet going into a body, and the extra crack of a headshot (played for the shooter). */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TSoftObjectPtr<USoundBase> FleshHitSound;
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TSoftObjectPtr<USoundBase> HeadshotSound;
	/** A body hitting the ground, and flesh tearing when a limb comes off (one picked at random). */
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TArray<TSoftObjectPtr<USoundBase>> BodyFallSounds;
	UPROPERTY(Config, EditAnywhere, Category = "Blood") TArray<TSoftObjectPtr<USoundBase>> GibSounds;
	/** Survivors' steps (one picked at random per step). */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TArray<TSoftObjectPtr<USoundBase>> FootstepSounds;
	/** Spent cases landing after a shot, and shotgun shells. */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> ShellSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> ShotgunShellSound;
	/** Looping beds: birds by day, a calm breeze under the weather's wind, the hollow wind of the night. */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> DayAmbience;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> BreezeAmbience;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> NightAmbience;
	/** Now and then somewhere 20 to 40 m around the player (rattling metal ...). At night far-off zombie growls join in. */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TArray<TSoftObjectPtr<USoundBase>> AmbientOneShots;
	/** Your own survivor: a grunt when hurt, the heartbeat at low health, panting when out of breath. */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TArray<TSoftObjectPtr<USoundBase>> PlayerHurtSounds;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> HeartbeatSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TArray<TSoftObjectPtr<USoundBase>> BreathSounds;
	/** Foley: eating, drinking, bandage or medkit, dropping a bag, mounting and removing an attachment, harvesting,
	 *  landing from a jump or fall, an empty gun, drawing a weapon, raising and lowering the sights. */
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> EatSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> DrinkSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> MedicalSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> DropSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> AttachSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> DetachSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> HarvestSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> LandSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> DryFireSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> EquipSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> AimInSound;
	UPROPERTY(Config, EditAnywhere, Category = "Sounds") TSoftObjectPtr<USoundBase> AimOutSound;

	// ---------- helpers ----------
	const FDHWeaponVisual* FindWeapon(EDHWeaponId Id) const;
};

namespace DHAssets
{
	template <typename T>
	T* Load(const TSoftObjectPtr<T>& Ptr) { return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous(); }

	template <typename T>
	UClass* LoadClass(const TSoftClassPtr<T>& Ptr) { return Ptr.IsNull() ? nullptr : Ptr.LoadSynchronous(); }

	/** Scale + offset that fits Mesh into a box of Size whose bottom-center sits at the origin. */
	DEADHOUR_API FTransform FitMesh(const UStaticMesh* Mesh, const FVector& Size, bool bUniform);

	/** Plays a sound in the world with a sensible 3D falloff, even if the asset has no attenuation set. */
	DEADHOUR_API void PlaySound3D(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float FalloffDistance = 3000.f, float Volume = 1.f, float Pitch = 1.f);
	/** Not in the world (your own body, the UI). Both log to LogDHSound at Verbose (-LogCmds="LogDHSound Verbose"). */
	DEADHOUR_API void PlaySound2D(const UObject* WorldContext, USoundBase* Sound, float Volume = 1.f, float Pitch = 1.f);

	/** One of Sounds at random, null when there are none. */
	DEADHOUR_API USoundBase* LoadRandom(const TArray<TSoftObjectPtr<USoundBase>>& Sounds);
}
