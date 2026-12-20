#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "DHTypes.h"
#include "DHGameState.generated.h"

UCLASS()
class DEADHOUR_API ADHGameState : public AGameState
{
	GENERATED_BODY()

public:
	ADHGameState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** 0..24 hours. Clients extrapolate locally between replication updates. */
	UPROPERTY(Replicated, BlueprintReadOnly) float TimeOfDay = 8.f;
	/** In-game hours per real second, set by the game mode for the current phase. */
	UPROPERTY(Replicated, BlueprintReadOnly) float HoursPerSecond = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) EDHPhase Phase = EDHPhase::Day;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 DayNumber = 1;
	UPROPERTY(Replicated, BlueprintReadOnly) float PhaseTimeRemaining = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ZombiesAlive = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 HordeRemaining = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bBuildingAllowed = false;
	/** Behemoth health bar. */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bBossAlive = false;
	UPROPERTY(Replicated, BlueprintReadOnly) float BossHealth = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) EDHZombieType BossType = EDHZombieType::Boss;
	/** Tonight's special event (rolled at dusk, cleared at dawn). */
	UPROPERTY(Replicated, BlueprintReadOnly) EDHNightEvent NightEvent = EDHNightEvent::None;
	/** Dusk until dawn: the sides the horde comes from tonight, as world yaw seen from the city centre
	 *  (0 = north = +X, 90 = east = +Y, like the map). Empty by day. */
	UPROPERTY(Replicated, BlueprintReadOnly) TArray<float> HordeYaws;
	/** "N + SW" (bShort) or "NORTH and SOUTH-WEST". */
	FString HordeFromText(bool bShort) const;
	/** Where the horde comes in from the side at Yaw (the director spawns it around there). */
	static FVector HordeEntryPoint(const UObject* WorldContext, float Yaw);
	/** The daily run being played (YYYYMMDD of the day it belongs to), 0 for any other game. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 DailyDate = 0;
	/** Today on this device as YYYYMMDD (local time). */
	static int32 TodayDate();
	/** The city of a day's daily run: the same everywhere. */
	static int32 DailySeed(int32 Date);
	/** "12.12." */
	static FString DateText(int32 Date);
	/** Local player: one voice of the horde's call at midnight, far off toward the side at Yaw. */
	void PlayHordeCall(float Yaw, int32 Voice);
	static FString CompassName(float Yaw, bool bShort);
	/** Supply drop marker. */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bAirdropActive = false;
	UPROPERTY(Replicated, BlueprintReadOnly) FVector_NetQuantize AirdropLocation = FVector::ZeroVector;
	/** Players who want to skip ahead / living players. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ReadyCount = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 LivingPlayers = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) EDHDifficulty Difficulty = EDHDifficulty::Normal;
	/** The running game's difficulty factors (Normal without a game state). */
	static const FDHDifficultyDef& DifficultyOf(const UObject* WorldContext);

	// ---------------- Last Stand (the wave mode, "?waves") ----------------
	/** The game is Last Stand: an arena instead of the city, waves instead of days, points to spend in it. */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bWaves = false;
	/** The wave being fought (0 before the first). */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Wave = 0;
	/** Infected of this wave still to come or still alive. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 WaveLeft = 0;
	/** Seconds until the next wave while there is a breather, 0 while one is on. */
	UPROPERTY(Replicated, BlueprintReadOnly) float WaveBreak = 0.f;
	/** Power-ups that last (server world time, see GetServerWorldTimeSeconds): every hit kills / points count
	 *  twice until then. */
	UPROPERTY(Replicated) float KillshotUntil = 0.f;
	UPROPERTY(Replicated) float DoubleScoreUntil = 0.f;
	float KillshotLeft() const { return FMath::Max(0.f, KillshotUntil - GetServerWorldTimeSeconds()); }
	float DoubleScoreLeft() const { return FMath::Max(0.f, DoubleScoreUntil - GetServerWorldTimeSeconds()); }
	/** True in a Last Stand game (false without a game state). */
	static bool IsWaves(const UObject* WorldContext);

	// ---------------- Campaign ("?campaign=C?chapter=N") ----------------
	/** The game is a chapter of a campaign: from a safe room along a route through the city to the next one. */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bCampaign = false;
	UPROPERTY(Replicated) uint8 CampaignId = 0;
	UPROPERTY(Replicated) uint8 ChapterId = 0;
	/** What the survivors are up to (DHStage). */
	UPROPERTY(Replicated) uint8 Stage = 0;
	/** How far the survivor in front got along the route, and how long it is (cm). */
	UPROPERTY(Replicated) float RouteProgress = 0.f;
	UPROPERTY(Replicated) float RouteLength = 0.f;
	/** Where they are heading: the end room's door, the gate, the radio, the rescue. */
	UPROPERTY(Replicated) FVector_NetQuantize Objective = FVector::ZeroVector;
	/** Seconds left: until the alarm gate is up, until the rescue comes, until the chapter starts over. */
	UPROPERTY(Replicated) float StageTimer = 0.f;
	/** True in a campaign (false without a game state). */
	static bool IsCampaign(const UObject* WorldContext);
	/** Last Stand or a campaign: no hunger or thirst, no building, no bags of loot from the dead. */
	static bool IsArcade(const UObject* WorldContext);

	bool IsNight() const { return TimeOfDay >= 19.5f || TimeOfDay < 5.5f; }
	/** Weather: 0 dry .. 1 downpour (fills rain barrels and waters the planters). */
	UPROPERTY(Replicated, BlueprintReadOnly) float Rain = 0.f;
	/** Weather: 0 calm .. 1 storm (wind turbines). */
	UPROPERTY(Replicated, BlueprintReadOnly) float Wind = 0.5f;
	/** The weather the server rolled; Rain, Wind, Cloud and Mist blend towards it. */
	UPROPERTY(Replicated, BlueprintReadOnly) EDHWeather Weather = EDHWeather::Clear;
	/** Weather: 0 blue sky .. 1 overcast (dims the sun and the solar panels). */
	UPROPERTY(Replicated, BlueprintReadOnly) float Cloud = 0.15f;
	/** Weather: 0 clear air .. 1 thick mist. */
	UPROPERTY(Replicated, BlueprintReadOnly) float Mist = 0.f;
	/** How far anyone sees and hears in this weather: 1 when clear, less in rain and mist. */
	float SenseFactor() const { return 1.f - 0.25f * Rain - 0.4f * Mist; }

	/** Kill feed / phase announcements to everyone. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastAnnounce(const FString& Text, FLinearColor Color);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastHordeStart();

	/** Big text in the middle of the screen for everyone (night start, boss, night cleared). */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastBanner(const FString& Title, const FString& Subtitle, FLinearColor Color);
};
