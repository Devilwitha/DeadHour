#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "DHTypes.h"
#include "DHGameMode.generated.h"

class ADHCityGenerator;
class ADHHordeDirector;
class ADHCharacter;
class ADHPlayerState;
class UDHSaveGame;

/**
 * Runs the 24h loop:
 *   06:00-18:00  LOOT    - scavenge the city, PvP with other survivors, one supply drop
 *   18:00-24:00  FORTIFY - build barricades, walls and traps, shop at the trader
 *   00:00-05:00  HORDE   - massive zombie horde attacks, a Behemoth every third night
 *   05:00-06:00  DAWN    - surviving zombies burn, rewards, loot respawns at 06:00
 * Everyone ready ([N]) skips ahead; killing the whole horde ends the night early.
 * Single player is a run: when you die it is over and your record is kept.
 */
UCLASS(Config = Game)
class DEADHOUR_API ADHGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	ADHGameMode();

	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	/** Always pick a start: the spot cached at login predates the city (it is the world origin). */
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void PostLogin(APlayerController* NewPlayer) override;
	/** Reads the joining player's starting kit (?Kit=n in the join URL). */
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
	virtual void HandleMatchHasStarted() override;

	/** Real seconds each phase lasts. Tweak in DefaultGame.ini under [/Script/DeadHour.DHGameMode]. */
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DaySeconds = 720.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DuskSeconds = 240.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float HordeSeconds = 300.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DawnSeconds = 60.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float StartTimeOfDay = 9.f;
	/** Single player: dying ends the run (game over screen with your record). Off = respawn like in multiplayer. */
	UPROPERTY(Config, EditAnywhere, Category = "Player") bool bSoloPermadeath = true;
	UPROPERTY(Config, EditAnywhere, Category = "World") int32 CitySeed = 0;
	UPROPERTY(Config, EditAnywhere, Category = "Player") float RespawnDelay = 6.f;

	void OnPlayerKilled(AController* Victim, AController* Killer, ADHCharacter* VictimPawn);
	void OnZombieKilled(AController* Killer, EDHZombieType Type, bool bHeadshot, bool bMelee, bool bBlast = false, EDHWeaponId Weapon = EDHWeaponId::None, bool bHorde = false);
	/** New contracts for every survivor (at sunrise and when someone joins). */
	void RollContracts(ADHPlayerState* PS);
	/** Debug: force tonight's event. */
	void ForceNightEvent(EDHNightEvent Event) { ForcedEvent = Event; }
	/** Switches the weather; Rain, Wind, Cloud and Mist blend over to it unless bInstant. */
	void SetWeather(EDHWeather NewWeather, bool bInstant = false);
	/** A player pressed [N]: skip to the next phase once everyone alive is ready. */
	void SetReady(AController* Player, bool bReady);
	void Announce(const FString& Text, const FLinearColor& Color);

	ADHHordeDirector* GetDirector() const { return Director; }

	/** Solo: saves the run now if it can be (alive, not over the main menu, not during the horde). */
	void SaveRun();
	/** Main menu over a fresh city: a new difficulty, the infected already out there follow it. */
	void SetDifficulty(EDHDifficulty NewDifficulty);

	// ---------------- Last Stand ("?waves", "-DHWaves") ----------------
	bool IsWaves() const { return bWaves; }
	/** A gate was bought open. */
	void ArenaGateOpened(int32 Index, ADHCharacter* By);
	/** A survivor's hit that did not kill: a few points. */
	void OnZombieHit(AController* By);
	/** Tests: the next wave is wave N and starts now. */
	void DebugWave(int32 N);

protected:
	static EDHPhase PhaseForTime(float Hours);
	float HoursPerSecondFor(EDHPhase Phase) const;
	float PhaseEndHour(EDHPhase Phase) const;
	void EnterPhase(EDHPhase NewPhase);
	void SkipTo(float Hour);
	void ScheduleAirdrop();
	void TrySpawnAirdrop();
	bool IsSoloRun() const;

	float AirdropHour = -1.f;
	EDHNightEvent LastEvent = EDHNightEvent::None;
	EDHNightEvent ForcedEvent = EDHNightEvent::MAX;
	EDHNightEvent RollNightEvent(int32 Night);
	float HordeStartTime = 0.f;
	bool bNightCleared = false;
	/** Base pieces (power, crops, fires) update once a second. */
	float BaseTimer = 0.f;

	void TickWeather(float DeltaSeconds);
	EDHWeather RollWeather() const;
	float WeatherUntil = 0.f;
	float TargetRain = 0.f;
	float TargetWind = 0.3f;
	float TargetCloud = 0.15f;
	float TargetMist = 0.f;

	UPROPERTY() ADHCityGenerator* City = nullptr;
	UPROPERTY() ADHHordeDirector* Director = nullptr;

	// ---------------- solo save (DHSaveGame) ----------------
	/** The run being continued ("?continue"), until the survivor has it back. */
	UPROPERTY() UDHSaveGame* Loaded = nullptr;
	int32 RunSeed = 0;
	/** The daily run being played (YYYYMMDD), 0 otherwise: Normal, the first kit, the day's city. */
	int32 DailyDate = 0;
	float AutosaveTimer = 0.f;
	bool bTestRun = false;
	FDelegateHandle BackgroundHandle;
	FDelegateHandle DeactivateHandle;
	bool CanSaveRun() const;
	/** bCheckpoint: midnight, saved as a few seconds before the horde so a continued run fights it from the start. */
	void WriteRun(bool bCheckpoint);
	void OnAppBackground();

	// ---------------- Last Stand ----------------
	bool bWaves = false;
	bool bWaveRunning = false;
	bool bWavesOver = false;
	/** Someone has been in the arena (until then nobody alive is no defeat). */
	bool bWaveSpawned = false;
	float WaveTimer = 0.f;
	float WaveStartTime = 0.f;
	/** Last hit points per survivor (a shotgun blast pays once). */
	TMap<TObjectKey<AController>, float> HitPointsTime;
	void BeginWaves();
	void TickWaves(float DeltaSeconds);
	void StartNextWave();
};
