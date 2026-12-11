#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHThrowables.generated.h"

class UDHFireComponent;
class UPointLightComponent;
class UAudioComponent;
class UNiagaraComponent;

/** Pool of fire from a molotov: sets the infected alight and burns survivors standing in it. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHFireArea : public AActor
{
	GENERATED_BODY()

public:
	ADHFireArea();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Server: on the ground below Location. */
	static ADHFireArea* Spawn(UWorld* World, const FVector& Location, APawn* InstigatorPawn, AController* Credit);

	static constexpr float Radius = 320.f;
	static constexpr float Duration = 9.f;

protected:
	UPROPERTY(Transient) TArray<UDHFireComponent*> Flames;
	UPROPERTY(Transient) UAudioComponent* Loop = nullptr;
	TWeakObjectPtr<AController> Credit;
	float Age = 0.f;
	float NextDamage = 0.f;
	bool bOut = false;
};

/** Smoke cloud: the infected cannot see through it. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHSmokeCloud : public AActor
{
	GENERATED_BODY()

public:
	ADHSmokeCloud();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	static ADHSmokeCloud* Spawn(UWorld* World, const FVector& Location);

	/** Size of the cloud now: grows for 2 s, thins out over the last 2 s. */
	float CurrentRadius() const;

	/** True if the line from A to B goes through a cloud (or one end is deep inside it and the other is not close). */
	static bool BlocksSight(const UWorld* World, const FVector& A, const FVector& B, FVector* OutCloud = nullptr);

	static constexpr float MaxRadius = 480.f;
	static constexpr float Duration = 20.f;

protected:
	void Puff();
	UPROPERTY(Transient) TArray<UNiagaraComponent*> Puffs;
	UPROPERTY(Transient) UAudioComponent* Hiss = nullptr;
	float Age = 0.f;
	float NextPuff = 0.f;
};

/** Flashbang going off: the server stuns the infected, every client checks whether its own survivor saw it. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHFlashBurst : public AActor
{
	GENERATED_BODY()

public:
	ADHFlashBurst();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static ADHFlashBurst* Spawn(UWorld* World, const FVector& Location, AController* Credit);

	static constexpr float Range = 1500.f;

protected:
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Flash;
	float Age = 0.f;
};
