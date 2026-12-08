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

namespace DHData
{
	DEADHOUR_API const FDHWeaponDef& GetWeapon(EDHWeaponId Id);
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
