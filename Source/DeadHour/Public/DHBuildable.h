#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHBuildable.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class UBoxComponent;
class UPointLightComponent;
class UAudioComponent;
class ADHZombie;
class ADHCharacter;
class UDHFireComponent;
struct FDHSavedPiece;

/** What the base pieces see once a second (sun, wind, rain). */
struct FDHBaseContext
{
	float Sun = 1.f;
	float Wind = 0.5f;
	float Rain = 0.f;
};

/**
 * Everything players build.
 * Defence: walls block zombies (they have to break through), spikes damage everything walking over them,
 * claymores blow up when infected pass their front, sentry turrets shoot until the belt is empty ([F] refills with 5.56).
 * Base: Survival Game Kit walls, doors, windows, floors and stairs on a 350 cm grid; campfire, chest, bed, rain barrel.
 * Power: generators, solar panels and wind turbines feed the lamps, flame traps, shock fences and sprinklers
 * within 12 m of each other (one grid), batteries store what is left over.
 * Farming: planters grow corn, tomatoes, potatoes and berries from seeds while they are watered.
 */
UCLASS()
class DEADHOUR_API ADHBuildable : public AActor
{
	GENERATED_BODY()

public:
	ADHBuildable();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Visual;

	UPROPERTY(ReplicatedUsing = OnRep_Piece, BlueprintReadOnly) EDHBuildPiece Piece = EDHBuildPiece::WoodWall;
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly) float Health = 100.f;
	float MaxHealth = 100.f;
	/** World time it last lost health (server: TakeDamage, clients: a drop seen in OnRep_Health); the HUD marks
	 *  pieces under attack during the horde. */
	float LastHitTime = -100.f;
	/** Health the last OnRep_Health saw (-1: none yet, the first replication is no hit). */
	float LastSeenHealth = -1.f;
	/** Engineer perk: more health than the plain piece (and a bigger turret belt). */
	UPROPERTY(Replicated) float HealthScale = 1.f;

	/** Sentry turret belt. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Ammo = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 MaxAmmo = 0;

	// ---------------- base pieces ----------------
	/** Door open, generator running, campfire lit, powered gear switched on. */
	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly) bool bOn = false;
	/** Its grid has enough power for it. */
	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly) bool bPowered = false;
	/** Flame trap firing, shock fence zapping. */
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bActive = false;
	/** Generator fuel and campfire wood (seconds), battery charge (watt seconds), rain barrel water (bottles). */
	UPROPERTY(Replicated, BlueprintReadOnly) float Store = 0.f;
	/** The grid this piece is on (for the HUD): watts made and drawn, battery charge and size. */
	UPROPERTY(Replicated) int16 GridMade = 0;
	UPROPERTY(Replicated) int16 GridUsed = 0;
	UPROPERTY(Replicated) int32 GridStored = 0;
	UPROPERTY(Replicated) int32 GridCapacity = 0;
	/** Planter slots. */
	UPROPERTY(ReplicatedUsing = OnRep_Crops) TArray<FDHCropSlot> Crops;
	/** Chest contents. */
	UPROPERTY(Replicated) TArray<FDHItemStack> Stash;

	bool BlocksPath() const { return DHData::GetBuild(Piece).bBlocksPath; }
	bool IsTurret() const { return Piece == EDHBuildPiece::Turret; }
	bool IsPlanter() const { return Piece == EDHBuildPiece::Planter || Piece == EDHBuildPiece::BigPlanter; }
	bool IsChest() const { return Piece == EDHBuildPiece::Chest; }
	/** Makes, draws or stores power. */
	bool IsPowerPiece() const { return Piece == EDHBuildPiece::Battery || DHData::GetBuild(Piece).Power != 0.f; }
	bool IsConsumer() const { return DHData::GetBuild(Piece).Power < 0.f; }
	/** Something happens when you press [F] at it. */
	bool HasUse() const;
	/** Full generator tank / battery / rain barrel / campfire. */
	float MaxStore() const;
	/** Server: fill the belt from 5.56 rounds (one round = two turret shots). Returns rounds used. */
	int32 Refill(int32 RiflesRounds);

	/** Server: what [F] does (refill, open, light, plant, harvest, fuel, switch...). */
	void Use(ADHCharacter* User);
	/** Client: the [F] line for the HUD (empty: nothing to do here). */
	FString GetUsePrompt(const ADHCharacter* Viewer) const;
	/** Client: a second line of state (grid, crops, fuel...). */
	FString GetInfoLine() const;

	/** Server, once a second: fuel, fire, water, crops. */
	void ServerSecond(float Dt, const FDHBaseContext& Ctx);
	/** Server: watts it makes right now (generators burn fuel in DHBase::TickWorld). */
	float CurrentOutput(const FDHBaseContext& Ctx) const;
	/** Server: every planter slot gets water (sprinkler, rain, a bottle). */
	void WaterAll();
	/** Server, once a second from the game mode: every base piece, the power grids and the sprinklers. */
	static void ServerTickBase(UWorld* World, float Dt);
	/** Server: test setups (gives planters a head start). */
	void DebugGrow(float Growth);
	/** Solo save: what this piece holds (health, belt, fuel, crops, chest). */
	void SaveTo(FDHSavedPiece& Out) const;
	/** Solo save: restores it right after spawning. */
	void LoadFrom(const FDHSavedPiece& In);

	int32 StashCount(EDHItem Item) const;
	void StashAdd(EDHItem Item, int32 Count);
	int32 StashRemove(EDHItem Item, int32 Count);
	static constexpr int32 StashKinds = 24;

	/** Power pieces within this distance share one grid. */
	static constexpr float GridRange = 1200.f;
	static constexpr float BatteryCapacity = 20000.f;
	static constexpr float FuelPerCan = 120.f;

protected:
	UFUNCTION() void OnRep_Piece();
	UFUNCTION() void OnRep_Health();
	UFUNCTION() void OnRep_State();
	UFUNCTION() void OnRep_Crops();
	void ApplyVisuals();
	void BuildTurretVisuals();
	void TickTurret(float DeltaSeconds);
	void TickClaymore();
	ADHZombie* FindTurretTarget() const;
	FVector TurretMuzzle() const;
	UFUNCTION(NetMulticast, Unreliable) void MulticastTurretShot(FVector_NetQuantize End, bool bFlesh);
	float SpikeTimer = 0.f;

	// turret
	UPROPERTY(ReplicatedUsing = OnRep_Aim) float AimYaw = 0.f;
	UPROPERTY(ReplicatedUsing = OnRep_Aim) float AimPitch = 0.f;
	UFUNCTION() void OnRep_Aim() {}
	UPROPERTY() USceneComponent* TurretPivot = nullptr;
	UPROPERTY() USkeletalMeshComponent* TurretGun = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> TurretParts;
	TWeakObjectPtr<ADHZombie> TurretTarget;
	float NextTargetTime = 0.f;
	float NextShotTime = 0.f;
	float NextNoiseTime = 0.f;
	float ShownYaw = 0.f;
	float ShownPitch = 0.f;
	bool bTurretVisualsBuilt = false;

	// claymore
	bool bClaymoreFired = false;
	FVector FacingDir = FVector::ForwardVector;

	// ---------------- base pieces (DHBuildableBase.cpp) ----------------
	/** Extra models, lights, sounds and collision boxes of the base pieces. */
	void BuildBaseParts();
	/** Lights, fire, sounds, door and rotor after a state change. */
	void UpdateStateVisuals();
	void UpdateCropVisuals();
	/** Client: door swing, rotor spin, fire flicker, generator rattle. */
	void TickBaseVisuals(float DeltaSeconds);
	/** Server, 4 times a second: flame trap and shock fence. */
	void TickTrap();
	UFUNCTION(NetMulticast, Unreliable) void MulticastZap(FVector_NetQuantize At);
	/** A model under PartRoot (ground center, unscaled), visual only. */
	UStaticMeshComponent* AddPart(UStaticMesh* Model, const FTransform& Local, USceneComponent* Parent = nullptr);
	/** A collision box under PartRoot (ground center, unscaled). */
	UBoxComponent* AddBox(const FVector& Center, const FVector& HalfSize, const FRotator& Rotation = FRotator::ZeroRotator, USceneComponent* Parent = nullptr);
	/** Model transform relative to the ground center (fitted into the piece's size, or kept as is). */
	FTransform PieceFit(const UStaticMesh* Model) const;

	UPROPERTY() USceneComponent* PartRoot = nullptr;
	/** Door hinge, turbine rotor, sprinkler head. */
	UPROPERTY() USceneComponent* Pivot = nullptr;
	UPROPERTY() UPointLightComponent* Light = nullptr;
	UPROPERTY() UAudioComponent* Loop = nullptr;
	UPROPERTY() UDHFireComponent* Fire = nullptr;
	UPROPERTY() TArray<UStaticMeshComponent*> Wires;
	UPROPERTY() TArray<UStaticMeshComponent*> CropComps;
	UPROPERTY() UStaticMeshComponent* LampHead = nullptr;
	/** Server: growth and water per planter slot (0..1). */
	TArray<float> CropGrowth;
	TArray<float> CropWater;
	bool bBasePartsBuilt = false;
	float DoorAngle = 0.f;
	float SpinAngle = 0.f;
	float FlickerTime = 0.f;
	float TrapTimer = 0.f;
	float NextZapFX = 0.f;
	float NextBaseNoise = 0.f;
	float LightBase = 0.f;
};

namespace DHBase
{
	/** 0 at night, 1 at noon (scaled down by clouds / rain). */
	DEADHOUR_API float SunFactor(float TimeOfDay, float Rain);
}
