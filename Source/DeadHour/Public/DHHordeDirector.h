#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHHordeDirector.generated.h"

class ADHZombie;
class ADHNPC;
class ADHCityGenerator;
class ADHArenaBreach;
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

	// ---------------- Last Stand ----------------
	/** The infected come in waves through this city's arena (its gates start shut); no roamers, no wildlife. */
	void BeginArena(ADHCityGenerator* InCity, const TArray<ADHArenaBreach*>& InBreaches);
	bool IsArena() const { return ArenaCity.IsValid(); }
	void OpenGate(int32 Index);
	/** A yard the survivors can reach: the start, or one behind an opened gate. */
	bool IsZoneOpen(int32 Zone) const;
	/** Where an infected at From walks next on its way to To: in through a breach, then through open gates.
	 *  InOutBreach keeps the breach it picked while it is still outside. */
	FVector ArenaWaypoint(const FVector& From, const FVector& To, int32& InOutBreach) const;
	/** Wave N begins; returns how many infected it holds. */
	int32 StartWave(int32 Wave, int32 Players, float CountScale);
	bool IsWaveCleared() const { return bWaveActive && WaveToSpawn <= 0 && HordeAlive() == 0; }
	int32 WaveRemaining() const { return WaveToSpawn + HordeAlive(); }
	void EndWave() { bWaveActive = false; WaveToSpawn = 0; }
	/** Alive at once in a wave (fewer on phones). */
	UPROPERTY(EditAnywhere, Category = "Waves") int32 WaveMaxAlive = 24;

	// ---------------- Campaign ----------------
	/** The infected come along this city's route: wanderers ahead, mobs from behind, specials, the big one. No
	 *  roamers elsewhere, no wildlife, no bandits. */
	void BeginCampaign(ADHCityGenerator* InCity);
	bool IsCampaign() const { return CampaignCity.IsValid(); }
	/** The survivors left the start room: from now on it sends them infected. */
	void CampaignGo();
	/** The alarm: they keep coming until EndCrescendo. */
	void StartCrescendo();
	void EndCrescendo();
	/** The finale: from every street at once, the big one twice, for about Seconds (until CampaignStop). */
	void StartFinale(float Seconds);
	/** The chapter is over: nothing more comes. */
	void CampaignStop() { bCampaignStopped = true; bCrescendo = false; bFinale = false; }
	/** Where an infected at From heads next on its way to To: along the route's streets, not into a wall. */
	FVector CampaignWaypoint(const FVector& From, const FVector& To) const;
	/** Tests: a mob of Count right now. */
	void CampaignMob(int32 Count);
	/** Infected alive at once in a campaign (fewer on phones). */
	UPROPERTY(EditAnywhere, Category = "Campaign") int32 CampaignMaxAlive = 40;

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

	void TickWave(float DeltaSeconds);
	/** OutSpeed: how fast this one goes (0: as fast as its kind). */
	EDHZombieType PickWaveType(float& OutSpeed) const;
	bool SpawnAtBreach(EDHZombieType Type, float Speed = 0.f);
	TWeakObjectPtr<ADHCityGenerator> ArenaCity;
	TArray<TWeakObjectPtr<ADHArenaBreach>> ArenaBreaches;

	void TickCampaign(float DeltaSeconds);
	/** One infected near S along the route (Spread: how far off the middle of the street), out of sight. */
	ADHZombie* SpawnOnRoute(float S, EDHZombieType Type, bool bHorde, float Spread = 450.f);
	/** Where the survivors are along the route: the one in front, the one at the back (-1 without any). */
	void SurvivorSpan(float& OutLead, float& OutRear) const;
	/** The finale's streets: points down each open street from its crossing. */
	TArray<FVector> FinaleEntries;
	TWeakObjectPtr<ADHCityGenerator> CampaignCity;
	bool bCampaignGo = false;
	bool bCrescendo = false;
	bool bFinale = false;
	bool bCampaignStopped = false;
	bool bTankSent = false;
	float CommonTimer = 0.f;
	float MobTimer = 0.f;
	float SpecialTimer = 0.f;
	/** A mob still to come in (Mob left, from where along the route). */
	int32 MobLeft = 0;
	float MobS = 0.f;
	float StreamTimer = 0.f;
	float FinaleStart = 0.f;
	float FinaleLength = 150.f;
	int32 FinaleTanks = 0;
	float CampaignWatch = 0.f;
	TArray<bool> GateOpen;
	bool bWaveActive = false;
	bool bRushWave = false;
	int32 WaveNumber = 0;
	int32 WaveToSpawn = 0;
	/** Brutes still to come in this wave (with its second half). */
	int32 WaveBrutes = 0;
	int32 WaveTotal = 0;
	int32 WavePlayers = 1;
	float LastWaveDeath = 0.f;
	float WatchTimer = 0.f;
	/** Where each infected stood when it last moved, to find the ones stuck somewhere. */
	TMap<TObjectKey<ADHZombie>, TPair<FVector, float>> Watch;
};
