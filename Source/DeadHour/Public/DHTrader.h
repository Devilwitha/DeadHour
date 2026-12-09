#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHLootContainer.h"
#include "DHTrader.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;

/**
 * Supply locker next to every workbench: press [F] to buy ammo, grenades, armor, medicine,
 * building material and weapons with the cash you earn from kills.
 */
UCLASS()
class DEADHOUR_API ADHTrader : public AActor
{
	GENERATED_BODY()

public:
	ADHTrader();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static constexpr float UseRange = 400.f;
	static bool IsNearAny(const UWorld* World, const FVector& Location);
	static ADHTrader* Spawn(UWorld* World, const FTransform& Xform);

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Cabinet;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Screen;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Shelf;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Lamp;
	UPROPERTY(VisibleAnywhere) UTextRenderComponent* Sign;

private:
	float Age = 0.f;
};

/**
 * Supply drop: falls from the sky once per day somewhere in the city, with a red flare
 * that everyone can see. Rare weapons, grenades, armor and cash inside - and the noise draws the infected.
 */
UCLASS()
class DEADHOUR_API ADHAirdrop : public ADHLootContainer
{
	GENERATED_BODY()

public:
	ADHAirdrop();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Chute;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Flare;
	UPROPERTY(ReplicatedUsing = OnRep_Landed) bool bLanded = false;

	/** Server: drops one over Ground (a point on the street). */
	static ADHAirdrop* Drop(UWorld* World, const FVector& Ground);

protected:
	UFUNCTION() void OnRep_Landed();

private:
	FVector Target = FVector::ZeroVector;
	FVector LastLocation = FVector::ZeroVector;
	float Age = 0.f;
};
