#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHBuildable.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;
class ADHZombie;

/**
 * Player-built defence: walls block zombies (they have to break through), spikes damage everything walking over them.
 * Deployables from the trader: claymores blow up when infected pass their front, sentry turrets shoot
 * the infected around them until the belt is empty (refill with 5.56 ammo, [F]).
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
	/** Engineer perk: more health than the plain piece (and a bigger turret belt). */
	UPROPERTY(Replicated) float HealthScale = 1.f;

	/** Sentry turret belt. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Ammo = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 MaxAmmo = 0;

	bool BlocksPath() const { return DHData::GetBuild(Piece).bBlocksPath; }
	bool IsTurret() const { return Piece == EDHBuildPiece::Turret; }
	/** Server: fill the belt from 5.56 rounds (one round = two turret shots). Returns rounds used. */
	int32 Refill(int32 RiflesRounds);

protected:
	UFUNCTION() void OnRep_Piece();
	UFUNCTION() void OnRep_Health();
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
};
