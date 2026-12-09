#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHBarrel.generated.h"

class UStaticMeshComponent;

/**
 * Red fuel barrel on the street. A few hits and it blows up: lure the horde past it.
 * The city puts new ones back every morning.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHBarrel : public AActor
{
	GENERATED_BODY()

public:
	ADHBarrel();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Server: spawn one standing on the ground at Location. */
	static ADHBarrel* Spawn(UWorld* World, const FVector& Location, float Yaw);
	/** Server: a fresh barrel in the morning. */
	void Restore();

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Body;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Visual;
	UPROPERTY(ReplicatedUsing = OnRep_Exploded) bool bExploded = false;

protected:
	UFUNCTION() void OnRep_Exploded();
	void ApplyVisuals();
	void Blow(AController* Credit);
	float Health = 30.f;
	bool bFuse = false;
};
