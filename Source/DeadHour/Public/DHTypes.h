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
	MAX UMETA(Hidden)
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
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EDHBuildPiece : uint8
{
	WoodWall,
	MetalWall,
	Spikes,
	Sandbags,
	MAX UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EDHZombieType : uint8
{
	Shambler,
	Runner,
	Brute
};

UENUM(BlueprintType)
enum class EDHContainer : uint8
{
	Crate,
	Dumpster,
	CarTrunk,
	Medical,
	Military,
	Bag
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

	/** Value of a slot as a number: the EDHMod for parts, the skin index for Skin. */
	uint8 Get(EDHModSlot Slot) const;
	void Set(EDHModSlot Slot, uint8 Value);
	bool operator==(const FDHWeaponMods& O) const
	{
		return Optic == O.Optic && Muzzle == O.Muzzle && Underbarrel == O.Underbarrel && Magazine == O.Magazine && Skin == O.Skin;
	}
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
	DEADHOUR_API const FDHWeaponDef& GetWeapon(EDHWeaponId Id);
	DEADHOUR_API const FDHModDef& GetMod(EDHMod Mod);
	/** Every value a slot can take on this weapon, starting with "none" (0). */
	DEADHOUR_API TArray<uint8> ModChoices(EDHWeaponId Weapon, EDHModSlot Slot);
	DEADHOUR_API bool CanMount(EDHWeaponId Weapon, EDHModSlot Slot, uint8 Value);
	DEADHOUR_API FString ModSlotName(EDHModSlot Slot);
	DEADHOUR_API FString ModChoiceName(EDHModSlot Slot, uint8 Value);
	/** Cost of putting Value into Slot (removing a part is free). */
	DEADHOUR_API void ModCost(EDHModSlot Slot, uint8 Value, int32& OutScrap, int32& OutWood);
	DEADHOUR_API int32 NumSkins();
	DEADHOUR_API FLinearColor SkinColor(uint8 Skin, const FLinearColor& Factory);
	/** Weapon stats with the attachments applied. */
	DEADHOUR_API FDHWeaponDef ApplyMods(const FDHWeaponDef& Base, const FDHWeaponMods& Mods);
	DEADHOUR_API const FDHBuildDef& GetBuild(EDHBuildPiece Piece);
	DEADHOUR_API FString ItemName(EDHItem Item);
	DEADHOUR_API EDHWeaponId WeaponFromItem(EDHItem Item);
	DEADHOUR_API EDHItem ItemFromWeapon(EDHWeaponId Id);
	DEADHOUR_API FString PhaseName(EDHPhase Phase);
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
