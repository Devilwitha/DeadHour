#pragma once

#include "CoreMinimal.h"
#include "DHTypes.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UPrimitiveComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** Phases of the 24h cycle. Day = loot & PvP, Dusk = build defences, Horde = midnight attack, Dawn = cleanup. */
UENUM(BlueprintType)
enum class EDHPhase : uint8
{
	Day,
	Dusk,
	Horde,
	Dawn
};

UENUM(BlueprintType)
enum class EDHItem : uint8
{
	None,
	AmmoRifle,
	AmmoSMG,
	AmmoShotgun,
	AmmoPistol,
	AmmoSniper,
	Food,
	Water,
	Bandage,
	Medkit,
	Antibiotics,
	Scrap,
	Wood,
	WeaponRifle,
	WeaponSMG,
	WeaponShotgun,
	WeaponPistol,
	WeaponSniper,
	Grenade,
	WeaponAK,
	WeaponVal,
	WeaponP90,
	WeaponMac,
	WeaponAutoShotgun,
	/** Never stored: picking it up adds money to the player state. */
	Cash,
	WeaponLMG,
	/** Deployables, placed in build mode. */
	Claymore,
	Turret,
	/** Grenades for the KA-5C GL's underbarrel launcher. */
	Ammo40mm,
	WeaponGL,
	WeaponM45,
	WeaponDMR,
	WeaponSlug,
	/** Base: generator fuel, electronics for power gear, cloth for bandages. */
	Fuel,
	Electronics,
	Cloth,
	/** Planted in planters, harvests give food and more seeds. */
	SeedCorn,
	SeedTomato,
	SeedPotato,
	SeedBerry,
	/** Cook it at a campfire; eating it raw can infect you. */
	RawMeat,
	/** Throwables: the grenade key throws the selected one, [H] picks the next. */
	Molotov,
	Flashbang,
	SmokeGrenade,
	/** Melee weapons: equipped from the inventory, swung with the melee key. */
	Knife,
	FireAxe,
	Sledgehammer,
	Pickaxe,
	WeaponM4A4,
	WeaponM1982,
	WeaponCoachGun,
	WeaponHandCannon,
	WeaponBurst,
	WeaponShredder,
	WeaponArc,
	/** Charge cells for the Arc Caster. */
	AmmoCell,
	MAX UMETA(Hidden)
};

/** What killed a survivor (feed and game over screen). */
UENUM()
enum class EDHDeathCause : uint8
{
	Unknown,
	/** Name: the kind of infected (a spitter's acid counts as the spitter). */
	Infected,
	/** Name: bandit, looter or stag. */
	Npc,
	/** Name: the other player. */
	Player,
	Explosion,
	OwnExplosion,
	Fire,
	Bleeding,
	Hunger,
	Thirst,
	Infection,
};

UENUM(BlueprintType)
enum class EDHWeaponId : uint8
{
	None,
	Rifle,
	SMG,
	Shotgun,
	Pistol,
	Sniper,
	AK,
	Val,
	P90,
	Mac,
	AutoShotgun,
	LMG,
	/** KA-5C with an underbarrel launcher: the grenade key fires 40mm grenades. */
	GL,
	/** Heavy .45 sidearm. */
	M45,
	/** Semi-auto marksman rifle, comes with a prism scope, rounds go through. */
	DMR,
	/** Shot-12 firing slugs that punch through a line of infected. */
	Slug,
	/** Survival Game Kit M4A4: accurate 5.56 rifle that ships with a red dot. */
	M4A4,
	/** Survival Game Kit M1982: pump shotgun with a tight spread and 7 shells. */
	M1982,
	/** Double barrel: two wide blasts, then a quick reload. */
	CoachGun,
	/** Six heavy rounds that go through a line of infected. */
	HandCannon,
	/** Three-round bursts from a hard-hitting rifle. */
	Burst,
	/** A belt-fed gun that eats ammo at 1400 rounds a minute. */
	Shredder,
	/** The lucky crate's prize: a bolt that leaps from one infected to the next. */
	Arc,
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EDHBuildPiece : uint8
{
	WoodWall,
	MetalWall,
	Spikes,
	Sandbags,
	/** Bought at the trader: blows up when infected walk past its front. */
	Claymore,
	/** Bought at the trader: shoots the infected around it until its belt is empty. */
	Turret,
	// ---- structure (Survival Game Kit parts, 350 cm grid) ----
	StoneWall,
	/** Opens and closes with [F]; the infected smash it like a wall. */
	Door,
	/** Wall with a window: shoot through it. */
	WindowWall,
	Floor,
	Stairs,
	// ---- base ----
	/** Light it with wood, cooks raw meat. */
	Campfire,
	/** Stash shared by everyone. */
	Chest,
	/** Respawn point. */
	Bed,
	/** Collects water over time (faster in the rain). */
	WaterBarrel,
	/** A weapon workbench of your own. */
	Workbench,
	// ---- power: pieces within 12 m of each other share one grid ----
	Generator,
	SolarPanel,
	WindTurbine,
	Battery,
	Lamp,
	/** Powered trap: burns what walks in front of it. */
	Flamethrower,
	/** Powered fence: zaps what touches it. */
	ShockFence,
	// ---- farming ----
	Planter,
	BigPlanter,
	/** Powered: keeps the planters around it watered. */
	Sprinkler,
	MAX UMETA(Hidden)
};

/** Build menu pages. */
UENUM(BlueprintType)
enum class EDHBuildCategory : uint8
{
	Defense,
	Structure,
	Base,
	Power,
	Farm,
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EDHCrop : uint8
{
	None,
	Corn,
	Tomato,
	Potato,
	Berry,
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EDHZombieType : uint8
{
	Shambler,
	Runner,
	Brute,
	/** Keeps its distance and spits acid that leaves a burning puddle. */
	Spitter,
	/** Swollen and slow, explodes when it dies or reaches you. */
	Bloater,
	/** Screams to call the horde and enrage the infected around it. */
	Screamer,
	/** Riot gear: body shots barely hurt, aim for the head. */
	Armored,
	/** Boss of every third night: charges, slams the ground, smashes walls. */
	Boss,
	/** Jumps at you from a few meters away. */
	Leaper,
	/** Second boss: lobs acid volleys and calls runners to her side. */
	Matriarch,
	MAX UMETA(Hidden)
};

/** Picked in the main menu for a new run (the host's pick on a server), kept in the saved run. */
UENUM(BlueprintType)
enum class EDHDifficulty : uint8
{
	Easy,
	Normal,
	Hard,
	Nightmare,
	MAX UMETA(Hidden)
};

/** What a difficulty changes, as factors on Normal. */
struct FDHDifficultyDef
{
	/** Roamers by day and the size of the horde. */
	float Count = 1.f;
	/** Health of the infected. */
	float Health = 1.f;
	/** Damage they deal to survivors and to the base. */
	float Damage = 1.f;
	/** Hunger and thirst. */
	float Drain = 1.f;
	/** Score for the records. */
	float Score = 1.f;
};

/** Some nights are different. Rolled at dusk from night 2 on. */
UENUM(BlueprintType)
enum class EDHNightEvent : uint8
{
	None,
	/** Bigger, faster horde, kills pay double. */
	BloodMoon,
	/** Thick fog, you see them late. */
	Fog,
	/** Runners and leapers only, a lot more of them. */
	Swarm,
	/** Spitters and bloaters everywhere. */
	Toxic,
	/** Brutes and riot infected go for the walls and hit them harder. */
	Siege,
	MAX UMETA(Hidden)
};

/** The weather, rolled by the server every few minutes and blended in over a minute or so. */
UENUM(BlueprintType)
enum class EDHWeather : uint8
{
	Clear,
	Cloudy,
	/** Fills rain barrels, waters planters, dims the sun and masks noise and sight. */
	Rain,
	/** A downpour with thunder and strong wind. */
	Storm,
	/** Mist: you see the infected late, and they see you late. */
	Fog,
	MAX UMETA(Hidden)
};

/** Last Stand: what a station in the arena sells. */
UENUM(BlueprintType)
enum class EDHStation : uint8
{
	/** A gun on the wall: buy it, or ammo for it once you carry it. */
	WallWeapon,
	/** A barred gate between two yards: pay once and it opens for everyone. */
	Gate,
	/** The lucky crate: a random gun, the rare ones included. */
	Crate,
	/** A boost injector (see EDHBoost). */
	Boost,
	/** The forge: makes the gun in your hands stronger. */
	Forge,
	// ---- Campaign (free, nothing is bought) ----
	/** A gun lying on a table: take it (into the main slot; pistols into the side slot). */
	GunTable,
	/** A pile of ammo boxes: spare ammo of both guns full, as often as you like. */
	AmmoPile,
	/** The steel door of a safe room: opens and shuts. Shut with everyone inside, the chapter is done. */
	SafeDoor,
	/** A rolling gate across the road: opening it sets off the alarm, and it takes a while to go up. */
	AlarmGate,
	/** The finale's radio: calls the rescue, then the infected come from everywhere. */
	Radio,
	/** Supplies to take once (a medkit, a molotov...): Item, as many as Price says. */
	ItemCrate,
};

/** Last Stand: boosts from the injectors in the arena; lost when you go down. */
UENUM(BlueprintType)
enum class EDHBoost : uint8
{
	/** Takes 40% less damage. */
	Tough,
	/** Reloads twice as fast. */
	QuickHands,
	/** Runs and walks 15% faster. */
	Sprinter,
	/** Get back up once with full health instead of dying. */
	SecondChance,
	MAX UMETA(Hidden)
};

/** Daily contracts: small goals with a cash and XP reward. */
UENUM(BlueprintType)
enum class EDHContractKind : uint8
{
	Kills,
	Headshots,
	/** Param = EDHZombieType */
	KillType,
	/** Param = EDHWeaponId */
	WeaponKills,
	ExplosiveKills,
	MeleeKills,
	LootContainers,
	MAX UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct FDHContract
{
	GENERATED_BODY()

	UPROPERTY() EDHContractKind Kind = EDHContractKind::Kills;
	UPROPERTY() uint8 Param = 0;
	UPROPERTY() int32 Goal = 1;
	UPROPERTY() int32 Progress = 0;
	UPROPERTY() int32 RewardCash = 0;
	UPROPERTY() int32 RewardXP = 0;

	bool IsDone() const { return Progress >= Goal; }
};

UENUM(BlueprintType)
enum class EDHContainer : uint8
{
	Crate,
	Dumpster,
	CarTrunk,
	Medical,
	Military,
	Bag,
	/** Supply drop from the sky, once per day. */
	Airdrop,
	/** Store shelves: food and drinks. */
	Shelf,
	/** Police station lockers: sidearms, shotguns, ammo. */
	Locker,
	/** Gun store racks: guns of every kind and their ammo. */
	GunRack,
	/** A survivor's stash (bags, a backpack): a bit of everything, now and then something good. */
	Stash,
	/** Ammo and grenade boxes at checkpoints and roadblocks. */
	AmmoCache
};

/** Set dressing the city generator scatters; each can have a model in Project Settings (boxes otherwise). */
UENUM(BlueprintType)
enum class EDHProp : uint8
{
	Warehouse,
	Container,
	JerseyBarrier,
	Crane,
	Scaffold,
	ConcreteMixer,
	CableRoll,
	PalletPile,
	Planks,
	WaterTank,
	Antenna,
	AirUnit,
	ElectricBox,
	TrashCan,
	Tyre,
	Bush,
	LampHead,
	FlagStand,
	Flag,
	BigBox,
	Box,
	Barrel,
	PlasticBarrel,
	DestroyedBarrel,
	Couch,
	JerryCan,
	Missile,
	// furniture and street dressing from the Survival Game Kit / building packs
	Shelf,
	Chair,
	Bed,
	Chest,
	Cooler,
	AmmoCrate,
	AirConditioner,
	Parasol,
	Searchlight,
	StreetLight,
	Sign,
	Workbench,
	// city dressing: building fronts, streets, outskirts and the horizon (several models each, see Prop Variants)
	/** Shop sign sticking out of a wall (pivot on the wall at its top, pointing out along +X). */
	BladeSign,
	/** Cloth over a shop window or door (pivot on the wall at its top). */
	Awning,
	/** Box on a wall: air conditioner, vent (back on the wall). */
	WallVent,
	/** Drain pipe up a building corner (stretched to the building's height). */
	DownPipe,
	/** Sagging cables across a street (pivot at one end, running along -X; stretched to the span). */
	OverheadWire,
	Trash,
	Cardboard,
	/** Boarded fence panel (pivot at one end, running along -Y). */
	Fence,
	/** Big vent housing on a roof. */
	RoofVent,
	RoofStand,
	/** Bare bulb hanging from a wall or awning (pivot at the top). */
	HangingLamp,
	Tree,
	Rock,
	BigRock,
	/** Shanty facade, back to back in pairs (front along +X). */
	Shack,
	/** Watchtower. */
	Tower,
	/** Far skyline tower. */
	Skyscraper,
	/** Mountain range on the horizon. */
	Mountain,
	/** Smoke column (drifting along +X). */
	Smoke,
	Campfire,
	Desk,
	Cabinet
};

/** Weapon attachments, crafted at a workbench. */
UENUM(BlueprintType)
enum class EDHMod : uint8
{
	None,
	RedDot,
	PrismScope,
	SniperScope,
	Suppressor,
	Laser,
	ExtendedMag,
	MAX UMETA(Hidden)
};

/** Where an attachment goes. Skin is not an EDHMod but a paint index. */
UENUM(BlueprintType)
enum class EDHModSlot : uint8
{
	Optic,
	Muzzle,
	Underbarrel,
	Magazine,
	Skin,
	/** Upgrade level Mk I..IV (not a part, a number like Skin). */
	Tier,
	MAX UMETA(Hidden)
};

/** Attachments installed on one weapon. Lost when the weapon is dropped or swapped out. */
USTRUCT(BlueprintType)
struct FDHWeaponMods
{
	GENERATED_BODY()

	UPROPERTY() EDHMod Optic = EDHMod::None;
	UPROPERTY() EDHMod Muzzle = EDHMod::None;
	UPROPERTY() EDHMod Underbarrel = EDHMod::None;
	UPROPERTY() EDHMod Magazine = EDHMod::None;
	/** 0 = factory finish, 1..N = WeaponSkins in Dead Hour Assets (or placeholder colors). */
	UPROPERTY() uint8 Skin = 0;
	/** 0 = Mk I (stock) .. 3 = Mk IV. */
	UPROPERTY() uint8 Tier = 0;

	/** Value of a slot as a number: the EDHMod for parts, the skin index for Skin. */
	uint8 Get(EDHModSlot Slot) const;
	void Set(EDHModSlot Slot, uint8 Value);
	bool operator==(const FDHWeaponMods& O) const
	{
		return Optic == O.Optic && Muzzle == O.Muzzle && Underbarrel == O.Underbarrel && Magazine == O.Magazine && Skin == O.Skin && Tier == O.Tier;
	}
};

/** Level-up perks, picked from three random offers. */
UENUM(BlueprintType)
enum class EDHPerk : uint8
{
	Juggernaut,
	QuickHands,
	Deadeye,
	HollowPoints,
	SteadyAim,
	Marathon,
	Vampire,
	Scavenger,
	BountyHunter,
	Demolition,
	ThickSkin,
	SecondWind,
	IronFist,
	Engineer,
	MAX UMETA(Hidden)
};

USTRUCT(BlueprintType)
struct FDHCropSlot
{
	GENERATED_BODY()

	UPROPERTY() EDHCrop Crop = EDHCrop::None;
	/** 0 seedling, 1 growing, 2 almost, 3 ripe. */
	UPROPERTY() uint8 Stage = 0;
	/** Needs water (it stops growing). */
	UPROPERTY() bool bDry = true;
};

USTRUCT(BlueprintType)
struct FDHItemStack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EDHItem Item = EDHItem::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 Count = 0;

	FDHItemStack() {}
	FDHItemStack(EDHItem InItem, int32 InCount) : Item(InItem), Count(InCount) {}
};

/** Static weapon tuning. Values are tuned for fast, arcade-style "CoD like" time-to-kill. */
struct FDHWeaponDef
{
	EDHWeaponId Id;
	const TCHAR* Name;
	EDHItem AmmoItem;
	float Damage;          // per pellet
	float HeadMultiplier;
	float RPM;
	bool bAutomatic;
	int32 MagSize;
	float ReloadTime;
	int32 Pellets;
	float HipSpread;       // degrees (half angle)
	float AdsSpread;       // degrees (half angle)
	float RecoilPitch;     // degrees per shot
	float RecoilYaw;       // +- random degrees per shot
	float Range;           // cm
	float AdsFov;
	float AdsTime;         // seconds to full ADS
	float NoiseRadius;     // cm, attracts zombies
	FLinearColor Color;
	/** How many more bodies a round goes through after the first hit (walls always stop it). */
	int32 Penetration = 0;
	/** Rounds a pull of the trigger fires (0: one, or as long as it is held for an automatic). */
	int32 Burst = 0;
};

struct FDHPerkDef
{
	const TCHAR* Name;
	const TCHAR* Tag;      // 3 letters for the HUD
	int32 MaxLevel;
	const TCHAR* Effect;   // per level
};

/** Things the trader sells. Weapon = None means an item stack (Item x Count). */
struct FDHShopDef
{
	const TCHAR* Name;
	int32 Price;
	EDHItem Item;
	int32 Count;
	EDHWeaponId Weapon;
	/** Armor vest: refills the armor bar instead of adding an item. */
	bool bArmor;
	/** Shown from this night on. */
	int32 MinDay;
};

struct FDHZombieDef
{
	const TCHAR* Name;
	float Health;
	float Damage;
	float SpeedMin;
	float SpeedMax;
	float Scale;
	int32 Cash;
	int32 XP;
	/** First night it shows up in the horde. */
	int32 FirstNight;
	FLinearColor Skin;
	FLinearColor Clothes;
};

struct FDHBuildDef
{
	const TCHAR* Name;
	int32 Wood;
	int32 Scrap;
	float Health;
	FVector Size;          // cm
	FLinearColor Color;
	bool bBlocksPath;
	/** Deployables cost one of this item instead of wood and scrap. */
	EDHItem CostItem;
	int32 Electronics;
	EDHBuildCategory Category;
	/** Watts: positive makes power, negative draws it. */
	float Power;
	/** Snaps to the 350 cm building grid and turns in 90 degree steps. */
	bool bGrid;
};

struct FDHCropDef
{
	const TCHAR* Name;
	EDHItem Seed;
	/** Seconds from seed to ripe while watered. */
	float GrowSeconds;
	int32 Food;
	int32 Water;
	int32 SeedsBack;
};

struct FDHRecipeDef
{
	const TCHAR* Name;
	EDHItem Out;
	int32 OutCount;
	EDHItem In[3];
	int32 InCount[3];
	/** Needs a workbench close by. */
	bool bBench;
};

/** Melee weapon (or the rifle butt when Item is None). */
struct FDHMeleeDef
{
	EDHItem Item;
	const TCHAR* Name;
	float Damage;
	float HeadMultiplier;
	/** Reach from the eye, cm. */
	float Range;
	/** Seconds between swings. */
	float Cooldown;
	/** Limb damage factor: blades and axes cut limbs off sooner. */
	float Cut;
	/** Seconds a hit makes the infected stumble. */
	float Stagger;
};

struct FDHModDef
{
	const TCHAR* Name;
	EDHModSlot Slot;
	int32 Scrap;
	int32 Wood;
	const TCHAR* Effect;   // one line for the workbench UI
};

namespace DHData
{
	DEADHOUR_API const FDHDifficultyDef& GetDifficulty(EDHDifficulty Difficulty);
	DEADHOUR_API const FDHWeaponDef& GetWeapon(EDHWeaponId Id);
	DEADHOUR_API const FDHModDef& GetMod(EDHMod Mod);
	/** Every value a slot can take on this weapon, starting with "none" (0). */
	DEADHOUR_API TArray<uint8> ModChoices(EDHWeaponId Weapon, EDHModSlot Slot);
	DEADHOUR_API bool CanMount(EDHWeaponId Weapon, EDHModSlot Slot, uint8 Value);
	DEADHOUR_API FString ModSlotName(EDHModSlot Slot);
	DEADHOUR_API FString ModChoiceName(EDHModSlot Slot, uint8 Value);
	/** Cost of putting Value into Slot (removing a part is free). */
	DEADHOUR_API void ModCost(EDHModSlot Slot, uint8 Value, int32& OutScrap, int32& OutWood);
	/** What changing a slot from From to To costs (upgrades charge the difference). */
	DEADHOUR_API void ModCostFrom(EDHModSlot Slot, uint8 From, uint8 To, int32& OutScrap, int32& OutWood);
	DEADHOUR_API int32 NumSkins();
	DEADHOUR_API FLinearColor SkinColor(uint8 Skin, const FLinearColor& Factory);
	/** Weapon stats with the attachments applied. */
	DEADHOUR_API FDHWeaponDef ApplyMods(const FDHWeaponDef& Base, const FDHWeaponMods& Mods);
	DEADHOUR_API const FDHBuildDef& GetBuild(EDHBuildPiece Piece);
	DEADHOUR_API FString ItemName(EDHItem Item);
	/** Inventory order and colour: 0 weapons, 1 ammo, 2 medical, 3 food and water, 4 explosives, 5 materials. */
	DEADHOUR_API int32 ItemCategory(EDHItem Item);
	/** What it is good for, one line for the inventory screen. */
	DEADHOUR_API FString ItemInfo(EDHItem Item);
	DEADHOUR_API EDHWeaponId WeaponFromItem(EDHItem Item);
	/** The finish a gun comes in (0 the model's own; the new guns that share a model wear a skin). */
	DEADHOUR_API uint8 FactorySkin(EDHWeaponId Id);
	DEADHOUR_API EDHItem ItemFromWeapon(EDHWeaponId Id);
	DEADHOUR_API FString PhaseName(EDHPhase Phase);
	DEADHOUR_API const FDHPerkDef& GetPerk(EDHPerk Perk);
	DEADHOUR_API const FDHZombieDef& GetZombie(EDHZombieType Type);
	DEADHOUR_API int32 NumShopItems();
	DEADHOUR_API const FDHShopDef& GetShopItem(int32 Index);
	DEADHOUR_API const FDHCropDef& GetCrop(EDHCrop Crop);
	DEADHOUR_API EDHCrop CropFromSeed(EDHItem Seed);
	DEADHOUR_API int32 NumRecipes();
	DEADHOUR_API const FDHRecipeDef& GetRecipe(int32 Index);
	DEADHOUR_API FString BuildCategoryName(EDHBuildCategory Category);
	/** Melee stats for a melee item; anything else gives the rifle butt. */
	DEADHOUR_API const FDHMeleeDef& GetMelee(EDHItem Item);
	DEADHOUR_API bool IsMelee(EDHItem Item);
	/** Frag, molotov, flashbang, smoke. */
	DEADHOUR_API bool IsThrowable(EDHItem Item);
	/** Built-in suppressor (KA Val) or a crafted one. */
	DEADHOUR_API bool IsSuppressed(EDHWeaponId Weapon, const FDHWeaponMods& Mods);
	/** XP needed to go from Level to Level + 1. */
	DEADHOUR_API int32 XPForLevel(int32 Level);
	DEADHOUR_API FString TierName(uint8 Tier);
	DEADHOUR_API FString NightEventName(EDHNightEvent Event);
	DEADHOUR_API FString WeatherName(EDHWeather Weather);
	DEADHOUR_API FString NightEventText(EDHNightEvent Event);
	/** "Kill 25 infected" style line for the HUD. */
	DEADHOUR_API FString ContractText(const FDHContract& C);
}

/** Last Stand: the floor plans of the arena (the ?arena= option, the menu's map page). */
namespace DHArenaMap
{
	constexpr uint8 Yard = 0;      // four yards in a square
	constexpr uint8 Factory = 1;   // a loading dock, a store, the long machine hall, offices and the boiler house
	constexpr uint8 OldTown = 2;   // a market square with four lanes off it
	constexpr uint8 Bunker = 3;    // a ring of trenches round a closed inner court
	constexpr uint8 Count = 4;
	/** "DER HOF": for the menu and the first wave's banner. */
	DEADHOUR_API FString Name(uint8 Map);
	/** One line on what it is like. */
	DEADHOUR_API FString Info(uint8 Map);
}

/** Campaign: two stories of four chapters each, played through the city from a safe room to the next one; the
 *  fourth chapter is the finale (call the rescue, hold out, get away). */
namespace DHCampaign
{
	constexpr int32 Count = 2;
	constexpr int32 Chapters = 4;
	/** One chapter: the city of Seed, the time and weather it is played in, the district it heads for (a
	 *  ADHCityGenerator::EDistrict), the infected it brings and how the rescue comes (finale only). */
	struct FChapter
	{
		const TCHAR* Title = TEXT("");
		/** What the survivors know at its start (the banner under the title). */
		const TCHAR* Intro = TEXT("");
		int32 Seed = 1;
		float Hour = 12.f;
		uint8 Weather = 0;
		uint8 District = 0;
		/** Bit per EDHZombieType of the specials the director sends. */
		uint32 Specials = 0;
		/** The big one that comes once on the way (Brute or Boss), and in the finale twice. */
		EDHZombieType Tank = EDHZombieType::Brute;
		/** The second gun on offer in the start room (beside the SMG-11 and the M870), and the better one halfway. */
		EDHWeaponId StartGun = EDHWeaponId::SMG;
		EDHWeaponId MidGun = EDHWeaponId::Rifle;
		/** Chapters 1-3: a gate halfway that sets off the alarm. */
		bool bAlarmGate = true;
	};
	/** "LETZTER FLUG". */
	DEADHOUR_API FString Name(int32 Campaign);
	/** One line on what it is about. */
	DEADHOUR_API FString Tagline(int32 Campaign);
	DEADHOUR_API const FChapter& GetChapter(int32 Campaign, int32 Chapter);
	/** 0 helicopter, 1 armored truck. */
	DEADHOUR_API uint8 RescueKind(int32 Campaign);
	inline bool IsFinale(int32 Chapter) { return Chapter == Chapters - 1; }
	/** The bots that fill the team up to four: their names. */
	DEADHOUR_API const TCHAR* BotName(int32 Index);
}

/** Campaign: what the survivors are up to (ADHGameState::Stage). */
namespace DHStage
{
	enum : uint8
	{
		/** In the start room, the door still shut: nothing comes yet. */
		SafeRoom,
		/** On the way. */
		Travel,
		/** The alarm gate is going up, the infected come running. */
		Alarm,
		/** Finale: the rescue is on its way, hold out. */
		Holdout,
		/** Finale: the rescue is here, get in. */
		Rescue,
		/** Everyone inside the end room with the door shut: on to the next chapter. */
		ChapterDone,
		/** Got away in the finale. */
		Escaped,
		/** Everybody down: the chapter starts over. */
		Wiped,
	};
	/** The line under the chapter's name on the HUD. */
	DEADHOUR_API FString Objective(uint8 Stage, bool bFinale);
}

enum class EDHShape : uint8 { Cube, Cylinder, Sphere };

/** Engine basic shapes + tinted material so the whole game runs without any custom assets. */
namespace DHAssets
{
	DEADHOUR_API UStaticMesh* Mesh(EDHShape Shape);
	DEADHOUR_API UMaterialInterface* BaseMaterial();
	DEADHOUR_API UMaterialInstanceDynamic* Tint(UPrimitiveComponent* Comp, const FLinearColor& Color);
	DEADHOUR_API void Setup(UStaticMeshComponent* Comp, EDHShape Shape, const FLinearColor& Color);
	DEADHOUR_API void MakeHitbox(UStaticMeshComponent* Comp);
	DEADHOUR_API void MakeVisualOnly(UStaticMeshComponent* Comp);
}
