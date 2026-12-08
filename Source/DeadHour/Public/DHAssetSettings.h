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
	/** Bone the head hitbox follows (headshots). */
	UPROPERTY(Config, EditAnywhere, Category = "Player") FName HeadBone = TEXT("head");

	// ---------- Weapons ----------
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TMap<EDHWeaponId, FDHWeaponVisual> Weapons;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> HitMarkerSound;
	UPROPERTY(Config, EditAnywhere, Category = "Weapons") TSoftObjectPtr<USoundBase> KillConfirmSound;

	// ---------- Zombies ----------
	/** One is picked at random for every zombie. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USkeletalMesh>> ZombieMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftClassPtr<UAnimInstance> ZombieAnimClass;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") FTransform ZombieMeshTransform = FTransform(FRotator(0.f, -90.f, 0.f), FVector(0.f, 0.f, -90.f));
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<UAnimMontage> ZombieAttackMontage;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TArray<TSoftObjectPtr<USoundBase>> ZombieGrowls;
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<USoundBase> ZombieAttackSound;
	/** Played for everyone when the midnight horde starts. */
	UPROPERTY(Config, EditAnywhere, Category = "Zombies") TSoftObjectPtr<USoundBase> HordeStartSound;

	// ---------- World ----------
	/** Building models are fitted into the city lots (keep their proportions). */
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftObjectPtr<UStaticMesh>> BuildingMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "World") TArray<TSoftObjectPtr<UStaticMesh>> CarMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<EDHContainer, TSoftObjectPtr<UStaticMesh>> ContainerMeshes;
	UPROPERTY(Config, EditAnywhere, Category = "World") TMap<EDHBuildPiece, TSoftObjectPtr<UStaticMesh>> BuildPieceMeshes;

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
	DEADHOUR_API void PlaySound3D(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float FalloffDistance = 3000.f, float Volume = 1.f);
}
