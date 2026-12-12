#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHHordeDirector.generated.h"

class ADHZombie;
class ADHNPC;
enum class EDHNPCKind : uint8;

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
	/** Yaws: the sides announced at dusk (ADHGameState::HordeYaws); empty picks them now. */
	void BeginHorde(int32 Day, EDHNightEvent Event = EDHNightEvent::None, const TArray<float>& Yaws = TArray<float>());
	/** How many sides the horde comes from on this night (1 to 3) and a random set of them, evenly spread. */
	static TArray<float> RollHordeYaws(int32 Day);
	void EndHorde();
	/** Horde phase: everything spawned and nothing of it left alive. */
	bool IsHordeCleared() const { return bHordeActive && HordeToSpawn <= 0 && PendingBosses.Num() == 0 && HordeAlive() == 0; }
	int32 HordeAlive() const;
	/** Server: a few infected around a point (supply drop guards). */
	void SpawnGuards(const FVector& Center, int32 Count);
	/** Open ground (street level, not a roof) under XY; OutLocation is a standing spawn point 100 cm up. */
	bool FindGround(const FVector& XY, FVector& OutLocation) const;
	/** Which kind of infected to spawn on this night. */
	static EDHZombieType PickType(int32 Night, bool bHorde, EDHNightEvent Event = EDHNightEvent::None);
	void ReportNoise(const FVector& Location, float Radius);

	void RegisterZombie(ADHZombie* Z);
	void UnregisterZombie(ADHZombie* Z);
	void ForEachNearbyZombie(const FVector& Location, float Radius, TFunctionRef<void(ADHZombie*)> Func);

	/** Tuning (per platform defaults set in constructor). */
	UPROPERTY(EditAnywhere, Category = "Horde") int32 MaxAlive = 240;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordeBase = 60;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordePerDay = 40;
	UPROPERTY(EditAnywhere, Category = "Horde") int32 HordeCap = 600;
	/** Roamers per player by day (one more every day up to +6), they come in small groups. */
	UPROPERTY(EditAnywhere, Category = "Ambient") int32 AmbientPerPlayer = 14;

	ADHZombie* SpawnZombie(const FVector& Location, bool bHorde, EDHZombieType Type);

	/** Wildlife and bandits: registered when they appear, kept around the survivors by TickNPCs. */
	void RegisterNPC(ADHNPC* NPC);
	ADHNPC* SpawnNPC(const FVector& Location, EDHNPCKind Kind);
	/** A group of bandits near Location that heads for Goal. */
	void SpawnBandits(const FVector& Location, int32 Count, const FVector& Goal);
	/** The shanty camps outside the city (fire, gate yaw); each keeps LootersPerCamp looters, topped up every morning. */
	void SetCamps(const TArray<FTransform>& InCamps);
	const TArray<FTransform>& GetCamps() const { return Camps; }
	/** A looter living in camp CampIndex, at Location (near the camp unless given). */
	class ADHLooter* SpawnLooter(int32 CampIndex, const FVector& Location);
	UPROPERTY(EditAnywhere, Category = "NPC") int32 LootersPerCamp = 3;
	UPROPERTY(EditAnywhere, Category = "NPC") int32 MaxDeer = 7;
	/** Bandit groups out at once by day, from DaysBeforeBandits on. */
	UPROPERTY(EditAnywhere, Category = "NPC") int32 MaxBanditGroups = 2;
	UPROPERTY(EditAnywhere, Category = "NPC") int32 DaysBeforeBandits = 2;

protected:
	int32 CurrentNight() const;
	void TickAmbient();
	void TickHorde(float DeltaSeconds);
	void RebuildGrid();
	void TickNPCs();
	bool FindNPCSpot(const TArray<class ADHCharacter*>& Players, float MinDist, float MaxDist, FVector& Out) const;

	static TWeakObjectPtr<ADHHordeDirector> Instance;

	TArray<TWeakObjectPtr<ADHZombie>> Zombies;
	TMultiMap<FIntPoint, ADHZombie*> Grid;
	float CityHalfExtent = 15000.f;
	bool bHordeActive = false;
	int32 HordeToSpawn = 0;
	int32 HordeTotal = 0;
	/** Bosses that still walk in with the second half of the horde. */
	TArray<EDHZombieType> PendingBosses;
	EDHNightEvent HordeEvent = EDHNightEvent::None;
	TArray<FVector> HordeEntryPoints;
	float SpawnAccumulator = 0.f;
	float AmbientTimer = 0.f;
	float GridTimer = 0.f;
	TArray<TWeakObjectPtr<ADHNPC>> NPCs;
	TArray<FTransform> Camps;
	/** Day each camp was last topped up with looters. */
	TArray<int32> CampFilledDay;
	float NPCTimer = 3.f;
	float NextBanditGroup = 0.f;
};
