#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "DHTypes.h"
#include "DHGameMode.generated.h"

class ADHCityGenerator;
class ADHHordeDirector;
class ADHCharacter;

/**
 * Runs the 24h loop:
 *   06:00-18:00  LOOT    - scavenge the city, PvP with other survivors
 *   18:00-24:00  FORTIFY - build barricades, walls and traps
 *   00:00-05:00  HORDE   - massive zombie horde attacks
 *   05:00-06:00  DAWN    - surviving zombies burn, loot respawns at 06:00
 */
UCLASS(Config = Game)
class DEADHOUR_API ADHGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	ADHGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Real seconds each phase lasts. Tweak in DefaultGame.ini under [/Script/DeadHour.DHGameMode]. */
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DaySeconds = 600.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DuskSeconds = 240.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float HordeSeconds = 360.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float DawnSeconds = 30.f;
	UPROPERTY(Config, EditAnywhere, Category = "Cycle") float StartTimeOfDay = 7.f;
	UPROPERTY(Config, EditAnywhere, Category = "World") int32 CitySeed = 0;
	UPROPERTY(Config, EditAnywhere, Category = "Player") float RespawnDelay = 6.f;

	void OnPlayerKilled(AController* Victim, AController* Killer, ADHCharacter* VictimPawn);
	void OnZombieKilled(AController* Killer);
	void Announce(const FString& Text, const FLinearColor& Color);

	ADHHordeDirector* GetDirector() const { return Director; }

protected:
	static EDHPhase PhaseForTime(float Hours);
	float HoursPerSecondFor(EDHPhase Phase) const;
	float PhaseEndHour(EDHPhase Phase) const;
	void EnterPhase(EDHPhase NewPhase);

	UPROPERTY() ADHCityGenerator* City = nullptr;
	UPROPERTY() ADHHordeDirector* Director = nullptr;
};
