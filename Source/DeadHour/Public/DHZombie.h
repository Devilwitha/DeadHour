#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DHTypes.h"
#include "DHZombie.generated.h"

class UStaticMeshComponent;
class ADHCharacter;
class ADHBuildable;

/**
 * Infected. Lightweight steering AI (no navmesh needed) so hundreds can run at once:
 * seek target + separation from the pack + wall avoidance. Blocked by a player barricade -> smash it.
 * Hordes flow through the streets like in a "Days Gone" freaker horde.
 */
UCLASS()
class DEADHOUR_API ADHZombie : public ACharacter
{
	GENERATED_BODY()

public:
	ADHZombie();

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* BodyMesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* HeadMesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* ArmL;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* ArmR;

	UPROPERTY(ReplicatedUsing = OnRep_Type) EDHZombieType Type = EDHZombieType::Shambler;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;

	/** Server: configure after spawn. */
	void Init(EDHZombieType InType, bool bInHorde);
	/** Server: something loud happened. */
	void HearNoise(const FVector& Location);
	/** Server: sunrise. */
	void Burn();

	bool IsHorde() const { return bHorde; }

	/** Index into UDHAssetSettings::ZombieMeshes, -1 = placeholder shapes. Replicated so every client shows the same model. */
	UPROPERTY(ReplicatedUsing = OnRep_Type) int32 MeshIndex = -1;

protected:
	UFUNCTION() void OnRep_Type();
	UFUNCTION() void OnRep_Dead();
	void ApplyVisuals();
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackFX();
	bool bHasCustomMesh = false;
	float NextGrowlTime = 0.f;
	void Think();
	void Die(AController* Killer);
	bool IsBlocked(const FVector& Dir, AActor*& OutBlocker) const;

	float Health = 100.f;
	float Damage = 18.f;
	float MoveSpeed = 250.f;
	bool bHorde = false;

	TWeakObjectPtr<ADHCharacter> Target;
	TWeakObjectPtr<AActor> SmashTarget;
	FVector NoiseLocation = FVector::ZeroVector;
	bool bHasNoise = false;
	FVector MoveDir = FVector::ZeroVector;
	FVector WanderDir = FVector::ZeroVector;
	float NextThinkTime = 0.f;
	float NextAttackTime = 0.f;
	float AvoidUntil = 0.f;
	FVector AvoidDir = FVector::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	float StuckTime = 0.f;
	float AnimTime = 0.f;
};
