#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHExplosion.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

UENUM()
enum class EDHBlast : uint8
{
	Frag,
	/** Bloater: sickly yellow-green burst */
	Bile,
	/** Behemoth ground slam: dust ring, no fire */
	Slam
};

/**
 * One explosion. Explode() does the damage on the server and spawns this short-lived replicated
 * actor, which plays the flash, fireball, sound and camera shake on every machine.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHExplosion : public AActor
{
	GENERATED_BODY()

public:
	ADHExplosion();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Server: radial damage with line of sight (walls block it) and falloff, plus knockback.
	 * Instigator gets the kills. Damage to the instigator's own pawn is halved.
	 * @param StructureScale  multiplier for barricades (0 = leave them alone)
	 */
	static void Explode(UWorld* World, const FVector& Location, float Radius, float Damage, AController* Instigator, AActor* Causer,
		EDHBlast Kind = EDHBlast::Frag, float StructureScale = 1.f, bool bHurtZombies = true);

	UPROPERTY(Replicated) float Radius = 500.f;
	UPROPERTY(Replicated) EDHBlast Kind = EDHBlast::Frag;

	UPROPERTY(VisibleAnywhere) UPointLightComponent* Flash;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Ball;

private:
	float Age = 0.f;
};
