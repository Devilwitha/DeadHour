#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class UPointLightComponent;

UENUM()
enum class EDHProjectile : uint8
{
	/** Frag grenade: bounces, explodes after its fuse. */
	Grenade,
	/** Spitter acid: bursts on impact and leaves a burning puddle. */
	Acid,
	/** 40mm grenade from the KA-5C GL: flat arc, goes off on impact once it has armed (3 m). */
	Launcher,
	/** Bottle with a burning rag: shatters on whatever it hits into a pool of fire. */
	Molotov,
	/** Bounces, goes off after its fuse and blinds whoever sees it. */
	Flash,
	/** Bounces, then pours out a smoke cloud. */
	Smoke
};

/** Thrown / spat projectile. Server authoritative, movement replicated. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHProjectile : public AActor
{
	GENERATED_BODY()

public:
	ADHProjectile();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Clients keep simulating the flight between net updates. */
	virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

	/** Server: spawns and launches. Instigator gets the kills. */
	static ADHProjectile* Launch(UWorld* World, EDHProjectile Kind, const FVector& Start, const FVector& Velocity, AActor* Owner, AController* InstigatorController);

	UPROPERTY(VisibleAnywhere) USphereComponent* Collision;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	UPROPERTY(VisibleAnywhere) UProjectileMovementComponent* Movement;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;
	/** The molotov's burning rag. */
	UPROPERTY(Transient) class UDHFireComponent* Rag = nullptr;

	UPROPERTY(ReplicatedUsing = OnRep_Kind) EDHProjectile Kind = EDHProjectile::Grenade;

protected:
	UFUNCTION() void OnRep_Kind();
	UFUNCTION() void OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity);
	UFUNCTION() void OnStop(const FHitResult& Hit);
	void ApplyLook();
	void Detonate(const FVector& Location);

	TWeakObjectPtr<AController> InstigatorController;
	FVector LaunchLocation = FVector::ZeroVector;
	float Fuse = 2.2f;
	float LastBounceSound = -1.f;
	bool bDone = false;
};

/** Acid puddle left by a spitter: burns survivors standing in it. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHHazard : public AActor
{
	GENERATED_BODY()

public:
	ADHHazard();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Pool;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;

	static constexpr float Radius = 170.f;

private:
	float Age = 0.f;
	float NextDamage = 0.f;
};
