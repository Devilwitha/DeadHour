#include "DHGameMode.h"

#include "DHCharacter.h"
#include "DHCityGenerator.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHHUD.h"
#include "DHLootContainer.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"

ADHGameMode::ADHGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = ADHCharacter::StaticClass();
	PlayerControllerClass = ADHPlayerController::StaticClass();
	PlayerStateClass = ADHPlayerState::StaticClass();
	GameStateClass = ADHGameState::StaticClass();
	HUDClass = ADHHUD::StaticClass();
	bDelayedStart = false;
}

void ADHGameMode::StartPlay()
{
	// Everything is generated in code, so the game runs on an empty map.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	Director = GetWorld()->SpawnActor<ADHHordeDirector>(ADHHordeDirector::StaticClass(), FTransform::Identity, Params);

	City = GetWorld()->SpawnActor<ADHCityGenerator>(ADHCityGenerator::StaticClass(), FTransform::Identity, Params);
	if (City)
	{
		const int32 Seed = CitySeed != 0 ? CitySeed : FMath::RandRange(1, 999999);
		City->ServerGenerate(Seed);
		if (Director)
		{
			Director->SetCityExtent(City->GetHalfExtent());
		}
	}

	if (ADHGameState* GS = GetGameState<ADHGameState>())
	{
		GS->TimeOfDay = StartTimeOfDay;
		GS->Phase = PhaseForTime(StartTimeOfDay);
		GS->HoursPerSecond = HoursPerSecondFor(GS->Phase);
		GS->bBuildingAllowed = GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde;
	}

	Super::StartPlay();
}

void ADHGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(NewPlayer))
	{
		PC->ClientNotify(TEXT("Loot the city by day. Fortify at dusk. Survive the horde at midnight."), FLinearColor(1.f, 0.85f, 0.4f));
	}
}

EDHPhase ADHGameMode::PhaseForTime(float H)
{
	if (H >= 6.f && H < 18.f) return EDHPhase::Day;
	if (H >= 18.f)            return EDHPhase::Dusk;
	if (H < 5.f)              return EDHPhase::Horde;
	return EDHPhase::Dawn;
}

float ADHGameMode::HoursPerSecondFor(EDHPhase Phase) const
{
	switch (Phase)
	{
	case EDHPhase::Day:   return 12.f / FMath::Max(1.f, DaySeconds);
	case EDHPhase::Dusk:  return 6.f / FMath::Max(1.f, DuskSeconds);
	case EDHPhase::Horde: return 5.f / FMath::Max(1.f, HordeSeconds);
	case EDHPhase::Dawn:  return 1.f / FMath::Max(1.f, DawnSeconds);
	default:              return 0.01f;
	}
}

float ADHGameMode::PhaseEndHour(EDHPhase Phase) const
{
	switch (Phase)
	{
	case EDHPhase::Day:   return 18.f;
	case EDHPhase::Dusk:  return 24.f;
	case EDHPhase::Horde: return 5.f;
	case EDHPhase::Dawn:  return 6.f;
	default:              return 0.f;
	}
}

void ADHGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ADHGameState* GS = GetGameState<ADHGameState>();
	if (!GS)
	{
		return;
	}

	const float Rate = HoursPerSecondFor(GS->Phase);
	GS->HoursPerSecond = Rate;
	GS->TimeOfDay = FMath::Fmod(GS->TimeOfDay + Rate * DeltaSeconds, 24.f);

	const EDHPhase NewPhase = PhaseForTime(GS->TimeOfDay);
	if (NewPhase != GS->Phase)
	{
		EnterPhase(NewPhase);
	}

	float HoursLeft = PhaseEndHour(GS->Phase) - GS->TimeOfDay;
	if (HoursLeft < 0.f) HoursLeft += 24.f;
	GS->PhaseTimeRemaining = HoursLeft / FMath::Max(KINDA_SMALL_NUMBER, HoursPerSecondFor(GS->Phase));
}

void ADHGameMode::EnterPhase(EDHPhase NewPhase)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	GS->Phase = NewPhase;
	GS->bBuildingAllowed = NewPhase == EDHPhase::Dusk || NewPhase == EDHPhase::Horde;

	switch (NewPhase)
	{
	case EDHPhase::Day:
		GS->DayNumber++;
		for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
		{
			if (It->Kind != EDHContainer::Bag)
			{
				It->Refill();
			}
		}
		Announce(FString::Printf(TEXT("DAY %d - The city has been restocked. Go loot."), GS->DayNumber), FLinearColor(1.f, 0.9f, 0.5f));
		break;

	case EDHPhase::Dusk:
		Announce(TEXT("DUSK - Build your defences! The horde arrives at midnight."), FLinearColor(1.f, 0.55f, 0.2f));
		break;

	case EDHPhase::Horde:
		if (Director)
		{
			Director->BeginHorde(GS->DayNumber);
		}
		Announce(TEXT("MIDNIGHT - THE HORDE IS COMING"), FLinearColor(1.f, 0.15f, 0.1f));
		GS->MulticastHordeStart();
		break;

	case EDHPhase::Dawn:
		if (Director)
		{
			Director->EndHorde();
		}
		for (APlayerState* PS : GS->PlayerArray)
		{
			ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS);
			APawn* Pawn = PS ? PS->GetPawn() : nullptr;
			if (DHPS && Pawn)
			{
				DHPS->NightsSurvived++;
			}
		}
		Announce(TEXT("DAWN - The sun burns the remaining infected. You survived."), FLinearColor(0.6f, 0.85f, 1.f));
		break;
	}
}

void ADHGameMode::RestartPlayer(AController* NewPlayer)
{
	Super::RestartPlayer(NewPlayer);
	if (NewPlayer)
	{
		if (ADHCharacter* Char = Cast<ADHCharacter>(NewPlayer->GetPawn()))
		{
			Char->GiveStarterKit();
		}
	}
}

AActor* ADHGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Pick the start that is furthest away from every living player (spawn protection in PvP).
	AActor* Best = nullptr;
	float BestScore = -1.f;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		float Closest = 1e9f;
		for (TActorIterator<ADHCharacter> C(GetWorld()); C; ++C)
		{
			if (!C->bDead)
			{
				Closest = FMath::Min(Closest, FVector::Dist(C->GetActorLocation(), It->GetActorLocation()));
			}
		}
		const float Score = Closest + FMath::FRandRange(0.f, 2000.f);
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = *It;
		}
	}
	return Best ? Best : Super::ChoosePlayerStart_Implementation(Player);
}

void ADHGameMode::OnPlayerKilled(AController* Victim, AController* Killer, ADHCharacter* VictimPawn)
{
	const FString VictimName = (Victim && Victim->PlayerState) ? Victim->PlayerState->GetPlayerName() : TEXT("Survivor");
	if (Victim)
	{
		if (ADHPlayerState* PS = Victim->GetPlayerState<ADHPlayerState>())
		{
			PS->Deaths++;
		}
	}

	if (Killer && Killer != Victim && Killer->IsPlayerController())
	{
		if (ADHPlayerState* KPS = Killer->GetPlayerState<ADHPlayerState>())
		{
			KPS->PlayerKills++;
			Announce(FString::Printf(TEXT("%s killed %s"), *KPS->GetPlayerName(), *VictimName), FLinearColor(1.f, 0.35f, 0.3f));
		}
	}
	else
	{
		Announce(FString::Printf(TEXT("%s died"), *VictimName), FLinearColor(0.8f, 0.8f, 0.8f));
	}

	if (Victim)
	{
		TWeakObjectPtr<AController> WeakVictim = Victim;
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakVictim]()
		{
			if (WeakVictim.IsValid() && !WeakVictim->GetPawn())
			{
				RestartPlayer(WeakVictim.Get());
			}
		}), RespawnDelay, false);
	}
}

void ADHGameMode::OnZombieKilled(AController* Killer)
{
	if (Killer)
	{
		if (ADHPlayerState* PS = Killer->GetPlayerState<ADHPlayerState>())
		{
			PS->ZombieKills++;
		}
	}
}

void ADHGameMode::Announce(const FString& Text, const FLinearColor& Color)
{
	if (ADHGameState* GS = GetGameState<ADHGameState>())
	{
		GS->MulticastAnnounce(Text, Color);
	}
}
