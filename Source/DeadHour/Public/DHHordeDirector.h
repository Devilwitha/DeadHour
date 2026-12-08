#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHHordeDirector.generated.h"

class ADHZombie;

/**
 * Server-only. Keeps a few infected roaming near players during the day and
 * unleashes the midnight horde from the city edges. The horde grows every night.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHHordeDirector : public AActor
{
	GENERATED_BODY()

public:
	ADHHordeDirector();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	static ADHHordeDirector* Get(const UObject* WorldContext);

	void SetCityExtent(float HalfExtent) { CityHalfExtent = HalfExtent; }
	void BeginHorde(int32 Day);
	void EndHorde();
	void ReportNoise(const FVector& Location, float Radius);

	void RegisterZombie(ADHZombie* Z);
	void UnregisterZombie(ADHZombie* Z);
	void ForEachNearbyZombie(const FVector& Location, float Radius, TFunctionRef<void(ADHZombie*)> Func);

	/** Tuning (per platform defaults set in constructor). */
	UPROPERTY(EditAnywhere, Category = "Horde") int32 MaxAlive = 180;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordeBase = 40;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordePerDay = 30;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordeCap = 500;
	UPROPERTY(EditAnywhere, Category = "Ambient") int32 AmbientPerPlayer = 6;

protected:
	ADHZombie* SpawnZombie(const FVector& Location, bool bHorde);
	bool FindGround(const FVector& XY, FVector& OutLocation) const;
	void TickAmbient();
	void TickHorde(float DeltaSeconds);
	void RebuildGrid();

	static TWeakObjectPtr<ADHHordeDirector> Instance;

	TArray<TWeakObjectPtr<ADHZombie>> Zombies;
	TMultiMap<FIntPoint, ADHZombie*> Grid;
	float CityHalfExtent = 15000.f;
	bool bHordeActive = false;
	int32 HordeToSpawn = 0;
	TArray<FVector> HordeEntryPoints;
	float SpawnAccumulator = 0.f;
	float AmbientTimer = 0.f;
	float GridTimer = 0.f;
};
