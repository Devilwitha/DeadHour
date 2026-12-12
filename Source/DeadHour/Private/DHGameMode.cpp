#include "DHGameMode.h"
#include "DHStats.h"

#include "DHCharacter.h"
#include "DHCityGenerator.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHHUD.h"
#include "DHLootContainer.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"
#include "DHInventoryComponent.h"
#include "DHTrader.h"
#include "DHBarrel.h"
#include "DHBuildable.h"
#include "DHSaveGame.h"
#include "DHMenu.h"
#include "DHZombie.h"

#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CoreDelegates.h"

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

	// test runs leave the player's saved run alone (unless -DHSaveTest)
	bTestRun = (FCString::Stristr(FCommandLine::Get(), TEXT("DHSeq=")) || FCString::Stristr(FCommandLine::Get(), TEXT("DHTest="))) && !FParse::Param(FCommandLine::Get(), TEXT("DHSaveTest"));
	// main menu "continue": the saved run's city, clock and survivor
	if (GetNetMode() == NM_Standalone && UGameplayStatics::HasOption(OptionsString, TEXT("continue")))
	{
		Loaded = UDHSaveGame::LoadRun();
	}
	City = GetWorld()->SpawnActor<ADHCityGenerator>(ADHCityGenerator::StaticClass(), FTransform::Identity, Params);
	if (City)
	{
		// "-CitySeed=1234" on the command line replays a city (testing, bug reports)
		int32 Seed = CitySeed;
		FParse::Value(FCommandLine::Get(), TEXT("CitySeed="), Seed);
		// the daily run ("?daily=YYYYMMDD" from the main menu, "-DHDaily=" in tests): the day's city for everyone
		int32 Daily = GetNetMode() == NM_Standalone ? UGameplayStatics::GetIntOption(OptionsString, TEXT("daily"), 0) : 0;
		FParse::Value(FCommandLine::Get(), TEXT("DHDaily="), Daily);
		if (Daily > 0)
		{
			Seed = ADHGameState::DailySeed(Daily);
		}
		if (Loaded)
		{
			Seed = Loaded->Seed;
			Daily = Loaded->DailyDate;
		}
		DailyDate = FMath::Max(0, Daily);
		if (Seed == 0)
		{
			Seed = FMath::RandRange(1, 999999);
		}
		RunSeed = Seed;
		UE_LOG(LogTemp, Log, TEXT("City seed %d"), Seed);
		// test runs replay the same spawn point and rolls, and a new daily run starts out the same for everyone
		if (FCString::Stristr(FCommandLine::Get(), TEXT("DHSeq=")) || FCString::Stristr(FCommandLine::Get(), TEXT("DHTest=")) || (DailyDate > 0 && !Loaded))
		{
			FMath::RandInit(Seed);
			FMath::SRandInit(Seed);
		}
		City->ServerGenerate(Seed);
		if (Director)
		{
			Director->SetCityExtent(City->GetHalfExtent());
			Director->SetCamps(City->GetCampSpots());
		}
	}

	const float StartHour = Loaded ? FMath::Fmod(Loaded->TimeOfDay, 24.f) : StartTimeOfDay;
	if (ADHGameState* GS = GetGameState<ADHGameState>())
	{
		GS->TimeOfDay = StartHour;
		GS->DailyDate = DailyDate;
		GS->Phase = PhaseForTime(StartHour);
		GS->HoursPerSecond = HoursPerSecondFor(GS->Phase);
		// building is allowed around the clock (the base game is part of the day)
		GS->bBuildingAllowed = true;
		if (Loaded)
		{
			GS->DayNumber = FMath::Max(1, Loaded->DayNumber);
			GS->NightEvent = Loaded->NightEvent;
			LastEvent = Loaded->NightEvent;
			// dusk (or the midnight checkpoint): the sides that were announced; older saves roll new ones
			if (GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde)
			{
				GS->HordeYaws = Loaded->HordeYaws.Num() > 0 ? Loaded->HordeYaws : ADHHordeDirector::RollHordeYaws(GS->DayNumber);
			}
		}
		// difficulty: the saved run's, else what the player picked in the menu (the host's on a server);
		// test runs play Normal unless -DHDiff=0..3
		const bool bTesting = FCString::Stristr(FCommandLine::Get(), TEXT("DHSeq=")) || FCString::Stristr(FCommandLine::Get(), TEXT("DHTest="));
		int32 Diff = Loaded ? (int32)Loaded->Difficulty : (GetNetMode() != NM_DedicatedServer && !bTesting) ? FDHUserSettings::Get().Difficulty : 1;
		FParse::Value(FCommandLine::Get(), TEXT("DHDiff="), Diff);
		if (DailyDate > 0)
		{
			Diff = (int32)EDHDifficulty::Normal; // the same game for everyone
		}
		GS->Difficulty = (EDHDifficulty)FMath::Clamp(Diff, 0, 3);
		UE_LOG(LogTemp, Log, TEXT("Difficulty %d"), (int32)GS->Difficulty);
	}
	// a clear sky to start with; test runs keep it (their tokens set the weather)
	SetWeather(Loaded ? Loaded->Weather : EDHWeather::Clear, true);
	WeatherUntil = (FCString::Stristr(FCommandLine::Get(), TEXT("DHSeq=")) || FCString::Stristr(FCommandLine::Get(), TEXT("DHTest="))) ? 1e9f : FMath::FRandRange(150.f, 260.f);
	if (Loaded)
	{
		AirdropHour = Loaded->AirdropHour;
	}
	else if (PhaseForTime(StartHour) == EDHPhase::Day)
	{
		ScheduleAirdrop();
	}
	if (GetNetMode() == NM_Standalone && !bTestRun)
	{
		// Android closes apps in the background without asking: save on the way out
		BackgroundHandle = FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddUObject(this, &ADHGameMode::OnAppBackground);
		DeactivateHandle = FCoreDelegates::ApplicationWillDeactivateDelegate.AddUObject(this, &ADHGameMode::OnAppBackground);
	}

	Super::StartPlay();
}

void ADHGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	// (the menus save before they leave: by now the world is coming apart)
	FCoreDelegates::ApplicationWillEnterBackgroundDelegate.Remove(BackgroundHandle);
	FCoreDelegates::ApplicationWillDeactivateDelegate.Remove(DeactivateHandle);
	Super::EndPlay(Reason);
}

void ADHGameMode::HandleMatchHasStarted()
{
	// the first players spawn before the world's BeginPlay: a base rebuilt then would be reset by it
	Super::HandleMatchHasStarted();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ADHCharacter* Char = PC ? Cast<ADHCharacter>(PC->GetPawn()) : nullptr;
	if (!Loaded || !Char)
	{
		Loaded = nullptr;
		return;
	}
	// continue the saved run: everything they had, where they were
	Loaded->ApplySurvivor(Char);
	if (ADHPlayerController* DHPC = Cast<ADHPlayerController>(PC))
	{
		DHPC->ClientNotify(TEXT("Run continued."), FLinearColor(0.6f, 0.9f, 1.f));
	}
	// the interior loot spawns half a second after the city
	TWeakObjectPtr<UDHSaveGame> Save = Loaded;
	FTimerHandle Handle;
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Save]()
	{
		if (Save.IsValid())
		{
			Save->ApplyContainers(GetWorld());
		}
		Loaded = nullptr;
		AutosaveTimer = 0.f;
	}), 1.2f, false);
}

void ADHGameMode::OnAppBackground()
{
	SaveRun();
}

bool ADHGameMode::CanSaveRun() const
{
	if (GetNetMode() != NM_Standalone || bTestRun || Loaded || !GetWorld())
	{
		return false;
	}
	const ADHPlayerController* PC = Cast<ADHPlayerController>(GetWorld()->GetFirstPlayerController());
	const ADHCharacter* Char = PC ? Cast<ADHCharacter>(PC->GetPawn()) : nullptr;
	// over the main menu the run has not started (the saved one must not be overwritten by a fresh city)
	return Char && !Char->bDead && !PC->IsMainMenuOpen();
}

void ADHGameMode::SetDifficulty(EDHDifficulty NewDifficulty)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	if (!GS || Loaded || GS->Difficulty == NewDifficulty)
	{
		return;
	}
	const FDHDifficultyDef& Old = DHData::GetDifficulty(GS->Difficulty);
	const FDHDifficultyDef& New = DHData::GetDifficulty(NewDifficulty);
	GS->Difficulty = NewDifficulty;
	for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
	{
		It->ScaleStats(New.Health / Old.Health, New.Damage / Old.Damage);
	}
	UE_LOG(LogTemp, Log, TEXT("Difficulty %d"), (int32)NewDifficulty);
}

void ADHGameMode::SaveRun()
{
	const ADHGameState* GS = GetGameState<ADHGameState>();
	if (GS && GS->Phase != EDHPhase::Horde)
	{
		WriteRun(false);
	}
}

void ADHGameMode::WriteRun(bool bCheckpoint)
{
	if (!CanSaveRun())
	{
		return;
	}
	const ADHCharacter* Char = Cast<ADHCharacter>(GetWorld()->GetFirstPlayerController()->GetPawn());
	UDHSaveGame* Save = NewObject<UDHSaveGame>(this);
	Save->CaptureWorld(GetWorld(), Char);
	Save->Seed = RunSeed;
	Save->DailyDate = DailyDate;
	Save->AirdropHour = AirdropHour;
	if (bCheckpoint)
	{
		// a few seconds of dusk left, then the horde comes again
		Save->TimeOfDay = 23.85f;
	}
	AutosaveTimer = 0.f;
	if (!Save->WriteRun())
	{
		UE_LOG(LogTemp, Warning, TEXT("Saving the run failed"));
	}
}

bool ADHGameMode::IsSoloRun() const
{
	return GetNetMode() == NM_Standalone && bSoloPermadeath;
}

void ADHGameMode::ScheduleAirdrop()
{
	const ADHGameState* GS = GetGameState<ADHGameState>();
	const float Now = GS ? GS->TimeOfDay : 6.f;
	AirdropHour = FMath::Max(Now + 0.75f, FMath::FRandRange(9.5f, 14.f));
}

void ADHGameMode::TrySpawnAirdrop()
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	if (!Director || !City || !GS)
	{
		return;
	}
	TArray<ADHCharacter*> Players;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Players.Add(*It);
	}
	if (Players.Num() == 0)
	{
		return;
	}
	// on open ground a fair walk away from someone, inside the city
	const float Half = City->GetHalfExtent() * 0.85f;
	for (int32 Attempt = 0; Attempt < 40; ++Attempt)
	{
		const ADHCharacter* P = Players[FMath::RandRange(0, Players.Num() - 1)];
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(2500.f, 6000.f);
		FVector XY = P->GetActorLocation() + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		if (FMath::Abs(XY.X) > Half || FMath::Abs(XY.Y) > Half)
		{
			continue;
		}
		FVector Ground;
		if (Director->FindGround(XY, Ground))
		{
			Ground.Z -= 100.f; // FindGround returns a spawn point for a standing zombie
			ADHAirdrop::Drop(GetWorld(), Ground);
			Director->SpawnGuards(Ground, 3 + GS->DayNumber);
			GS->MulticastBanner(TEXT("SUPPLY DROP"), TEXT("A crate is coming down. Follow the red flare - rare weapons inside."), FLinearColor(0.4f, 0.7f, 1.f));
			return;
		}
	}
}

void ADHGameMode::SkipTo(float Hour)
{
	if (ADHGameState* GS = GetGameState<ADHGameState>())
	{
		GS->TimeOfDay = FMath::Fmod(Hour + 0.001f, 24.f);
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS))
			{
				DHPS->bReady = false;
			}
		}
	}
}

void ADHGameMode::SetReady(AController* Player, bool bReady)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	ADHPlayerState* PS = Player ? Player->GetPlayerState<ADHPlayerState>() : nullptr;
	if (!GS || !PS || (GS->Phase != EDHPhase::Day && GS->Phase != EDHPhase::Dusk))
	{
		return;
	}
	PS->bReady = bReady;
}

FString ADHGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(NewPlayerController))
	{
		// the client checked the unlock on its own device (its stats live there)
		PC->JoinKit = (uint8)FMath::Clamp(UGameplayStatics::GetIntOption(Options, TEXT("Kit"), 0), 0, DHKit::Count - 1);
	}
	return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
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

	TickWeather(DeltaSeconds);

	// solo autosave (the horde is covered by the checkpoint taken at midnight)
	AutosaveTimer += DeltaSeconds;
	if (AutosaveTimer >= 30.f)
	{
		AutosaveTimer = 0.f;
		SaveRun();
	}

	BaseTimer += DeltaSeconds;
	if (BaseTimer >= 1.f)
	{
		ADHBuildable::ServerTickBase(GetWorld(), BaseTimer);
		BaseTimer = 0.f;
	}

	float HoursLeft = PhaseEndHour(GS->Phase) - GS->TimeOfDay;
	if (HoursLeft < 0.f) HoursLeft += 24.f;
	GS->PhaseTimeRemaining = HoursLeft / FMath::Max(KINDA_SMALL_NUMBER, HoursPerSecondFor(GS->Phase));

	// everyone alive ready -> skip ahead
	int32 Living = 0, Ready = 0;
	for (APlayerState* PS : GS->PlayerArray)
	{
		ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS);
		const ADHCharacter* Pawn = DHPS ? Cast<ADHCharacter>(DHPS->GetPawn()) : nullptr;
		if (Pawn && !Pawn->bDead)
		{
			++Living;
			Ready += DHPS->bReady ? 1 : 0;
		}
	}
	GS->LivingPlayers = Living;
	GS->ReadyCount = Ready;
	if (Living > 0 && Ready == Living && (GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dusk))
	{
		Announce(GS->Phase == EDHPhase::Day ? TEXT("Everyone is ready - skipping to dusk") : TEXT("Everyone is ready - here they come"), FLinearColor(1.f, 0.8f, 0.4f));
		SkipTo(PhaseEndHour(GS->Phase));
	}

	// supply drop during the day
	if (GS->Phase == EDHPhase::Day && AirdropHour > 0.f && GS->TimeOfDay >= AirdropHour)
	{
		AirdropHour = -1.f;
		TrySpawnAirdrop();
	}

	// the whole horde is dead: the night is won early
	if (GS->Phase == EDHPhase::Horde && !bNightCleared && Director && Director->IsHordeCleared() && GetWorld()->GetTimeSeconds() - HordeStartTime > 15.f)
	{
		bNightCleared = true;
		const int32 Bonus = 100 + 50 * GS->DayNumber;
		for (APlayerState* PS : GS->PlayerArray)
		{
			ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS);
			const ADHCharacter* Pawn = DHPS ? Cast<ADHCharacter>(DHPS->GetPawn()) : nullptr;
			if (Pawn && !Pawn->bDead)
			{
				DHPS->AddCash(Bonus);
			}
		}
		GS->MulticastBanner(TEXT("HORDE DESTROYED"), FString::Printf(TEXT("Every last one of them. Clear bonus +$%d"), Bonus), FLinearColor(0.5f, 1.f, 0.5f));
		SkipTo(5.f);
	}
}

void ADHGameMode::EnterPhase(EDHPhase NewPhase)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	GS->Phase = NewPhase;
	GS->bBuildingAllowed = true;

	switch (NewPhase)
	{
	case EDHPhase::Day:
		GS->DayNumber++;
		GS->NightEvent = EDHNightEvent::None;
		GS->HordeYaws.Reset();
		for (APlayerState* PS : GS->PlayerArray)
		{
			if (ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS))
			{
				RollContracts(DHPS);
			}
		}
		for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
		{
			if (It->Kind != EDHContainer::Bag && It->Kind != EDHContainer::Airdrop)
			{
				It->Refill();
			}
		}
		for (TActorIterator<ADHBarrel> It(GetWorld()); It; ++It)
		{
			It->Restore();
		}
		ScheduleAirdrop();
		GS->MulticastBanner(FString::Printf(TEXT("DAY %d"), GS->DayNumber), TEXT("The city has been restocked. Loot, earn cash, upgrade your guns."), FLinearColor(1.f, 0.9f, 0.5f));
		SaveRun();
		break;

	case EDHPhase::Dusk:
	{
		// warn about the infected that join the horde tonight
		TArray<FString> New;
		for (int32 i = 0; i < (int32)EDHZombieType::MAX; ++i)
		{
			const FDHZombieDef& Z = DHData::GetZombie((EDHZombieType)i);
			if (Z.FirstNight == GS->DayNumber && GS->DayNumber > 1)
			{
				New.Add(FString(Z.Name).ToUpper() + TEXT("S"));
			}
		}
		GS->NightEvent = RollNightEvent(GS->DayNumber);
		// where the horde comes from is known from now on: the map shows it, the banner says it
		GS->HordeYaws = ADHHordeDirector::RollHordeYaws(GS->DayNumber);
		UE_LOG(LogTemp, Log, TEXT("Horde %d comes from %s"), GS->DayNumber, *GS->HordeFromText(true));
		if (GS->NightEvent != EDHNightEvent::None)
		{
			FString Sub = DHData::NightEventText(GS->NightEvent);
			if (New.Num() > 0)
			{
				Sub += FString::Printf(TEXT("  New: %s."), *FString::Join(New, TEXT(", ")));
			}
			Sub += FString::Printf(TEXT("  Horde from the %s."), *GS->HordeFromText(false));
			GS->MulticastBanner(TEXT("DUSK - ") + DHData::NightEventName(GS->NightEvent), Sub, FLinearColor(1.f, 0.3f, 0.2f));
			break;
		}
		const FString Sub = New.Num() > 0
			? FString::Printf(TEXT("New tonight: %s. The horde comes from the %s."), *FString::Join(New, TEXT(", ")), *GS->HordeFromText(false))
			: FString::Printf(TEXT("The horde comes from the %s at midnight. Build barricades on that side."), *GS->HordeFromText(false));
		GS->MulticastBanner(TEXT("DUSK"), Sub, FLinearColor(1.f, 0.55f, 0.2f));
		break;
	}

	case EDHPhase::Horde:
		// checkpoint: a continued run starts this night over
		WriteRun(true);
		if (Director)
		{
			Director->BeginHorde(GS->DayNumber, GS->NightEvent, GS->HordeYaws);
		}
		HordeStartTime = GetWorld()->GetTimeSeconds();
		bNightCleared = false;
		GS->MulticastBanner(GS->NightEvent != EDHNightEvent::None ? FString::Printf(TEXT("NIGHT %d - %s"), GS->DayNumber, *DHData::NightEventName(GS->NightEvent)) : FString::Printf(TEXT("NIGHT %d"), GS->DayNumber),
			GS->DayNumber % 3 == 0 ? TEXT("The horde is coming - and something big walks with it.") : TEXT("The horde is coming. Kill them all to end the night early."),
			FLinearColor(1.f, 0.15f, 0.1f));
		GS->MulticastHordeStart();
		break;

	case EDHPhase::Dawn:
		if (Director)
		{
			Director->EndHorde();
		}
		{
			const int32 Cash = 100 + 75 * GS->DayNumber;
			const int32 XP = 40 * GS->DayNumber;
			for (APlayerState* PS : GS->PlayerArray)
			{
				ADHPlayerState* DHPS = Cast<ADHPlayerState>(PS);
				ADHCharacter* Pawn = DHPS ? Cast<ADHCharacter>(DHPS->GetPawn()) : nullptr;
				if (DHPS && Pawn && !Pawn->bDead)
				{
					DHPS->NightsSurvived++;
					if (ADHPlayerController* NightPC = Cast<ADHPlayerController>(DHPS->GetPlayerController()))
					{
						NightPC->ClientStat(DHStat::Nights, 1);
						NightPC->ClientStat(DHStat::BestNights, DHPS->NightsSurvived);
						if (GS->Difficulty >= EDHDifficulty::Hard)      NightPC->ClientStat(DHStat::HardNights, 1);
						if (GS->Difficulty == EDHDifficulty::Nightmare) NightPC->ClientStat(DHStat::NightmareNights, 1);
					}
					DHPS->AddCash(Cash);
					DHPS->AddXP(XP);
					DHPS->bSecondWindUsed = false;
					if (const int32 Demo = DHPS->GetPerk(EDHPerk::Demolition))
					{
						Pawn->Inventory->Add(EDHItem::Grenade, Demo);
					}
				}
			}
			GS->MulticastBanner(FString::Printf(TEXT("NIGHT %d SURVIVED"), GS->DayNumber),
				FString::Printf(TEXT("The sun burns the rest of them.  +$%d  +%d XP"), Cash, XP), FLinearColor(0.6f, 0.85f, 1.f));
		}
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
			const ADHPlayerController* KitPC = Cast<ADHPlayerController>(NewPlayer);
			Char->GiveStarterKit(DailyDate > 0 ? 0 : KitPC ? KitPC->GetStarterKit() : 0);
			ADHPlayerState* PS = NewPlayer->GetPlayerState<ADHPlayerState>();
			// wake up next to your bed (a continued run puts them back in HandleMatchHasStarted)
			if (AActor* Bed = (PS && !Loaded) ? PS->SpawnBed.Get() : nullptr)
			{
				const FVector Side = Bed->GetActorRightVector() * 110.f;
				for (const FVector& Spot : { Bed->GetActorLocation() + Side, Bed->GetActorLocation() - Side, Bed->GetActorLocation() + Bed->GetActorForwardVector() * 110.f })
				{
					if (Char->TeleportTo(Spot + FVector(0.f, 0.f, 60.f), FRotator(0.f, Bed->GetActorRotation().Yaw, 0.f)))
					{
						break;
					}
				}
			}
			if (PS && PS->Contracts.Num() == 0)
			{
				RollContracts(PS);
			}
		}
	}
}

AActor* ADHGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// Pick the start that is furthest away from every living player (spawn protection in PvP).
	// only the city's starts on the outer ring: the empty map's own one is at the centre, inside whatever stands there
	// (it won about one run in fifteen)
	bool bCityStarts = false;
	for (TActorIterator<APlayerStart> It(GetWorld()); It && !bCityStarts; ++It)
	{
		bCityStarts = It->ActorHasTag(ADHCityGenerator::CityStartTag);
	}
	AActor* Best = nullptr;
	float BestScore = -1.f;
	int32 NumStarts = 0;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		if (bCityStarts && !It->ActorHasTag(ADHCityGenerator::CityStartTag))
		{
			continue;
		}
		++NumStarts;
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
	UE_LOG(LogTemp, Log, TEXT("Player start: %d spots, chose %s"), NumStarts, Best ? *Best->GetActorLocation().ToString() : TEXT("none"));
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
		if (ADHPlayerController* VictimPC = Cast<ADHPlayerController>(Victim))
		{
			VictimPC->ClientStat(DHStat::Deaths, 1);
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
		Announce(FString::Printf(TEXT("%s %s"), *VictimName, VictimPawn ? *ADHPlayerController::DeathCauseText(VictimPawn->DeathCause, VictimPawn->DeathCauseName) : TEXT("died")), FLinearColor(0.8f, 0.8f, 0.8f));
	}

	if (IsSoloRun())
	{
		// permadeath: no continuing this run
		UDHSaveGame::DeleteRun();
		// the run is over: the game over screen shows the record
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(Victim))
		{
			PC->ClientGameOver(VictimPawn ? VictimPawn->DeathCause : 0, VictimPawn ? VictimPawn->DeathCauseName : FString());
		}
		return;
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

void ADHGameMode::OnZombieKilled(AController* Killer, EDHZombieType Type, bool bHeadshot, bool bMelee, bool bBlast, EDHWeaponId Weapon, bool bHorde)
{
	ADHPlayerState* PS = Killer ? Killer->GetPlayerState<ADHPlayerState>() : nullptr;
	if (!PS)
	{
		return;
	}
	const FDHZombieDef& Def = DHData::GetZombie(Type);
	PS->ZombieKills++;
	PS->Headshots += bHeadshot ? 1 : 0;
	float Cash = Def.Cash * (bHeadshot ? 1.5f : 1.f);
	if (bMelee && PS->GetPerk(EDHPerk::IronFist) > 0)
	{
		Cash *= 2.f;
	}
	const ADHGameState* EventGS = GetGameState<ADHGameState>();
	if (bHorde && EventGS && EventGS->Phase == EDHPhase::Horde)
	{
		if (EventGS->NightEvent == EDHNightEvent::BloodMoon) Cash *= 2.f;
		if (EventGS->NightEvent == EDHNightEvent::Swarm)     Cash *= 1.5f;
		if (EventGS->NightEvent == EDHNightEvent::Siege)     Cash *= 1.5f;
	}
	// contracts
	PS->ProgressContract(EDHContractKind::Kills);
	PS->ProgressContract(EDHContractKind::KillType, (uint8)Type);
	if (bHeadshot && !bBlast) PS->ProgressContract(EDHContractKind::Headshots);
	if (bMelee)               PS->ProgressContract(EDHContractKind::MeleeKills);
	if (bBlast)               PS->ProgressContract(EDHContractKind::ExplosiveKills);
	if (Weapon != EDHWeaponId::None) PS->ProgressContract(EDHContractKind::WeaponKills, (uint8)Weapon);
	const int32 Paid = PS->AddCash(FMath::RoundToInt(Cash), true);
	const int32 XP = FMath::RoundToInt(Def.XP * (bHeadshot ? 1.25f : 1.f));
	PS->AddXP(XP);
	if (Type == EDHZombieType::Boss || Type == EDHZombieType::Matriarch)
	{
		PS->BossKills++;
		if (ADHGameState* GS = GetGameState<ADHGameState>())
		{
			GS->MulticastBanner(Type == EDHZombieType::Boss ? TEXT("BEHEMOTH DOWN") : TEXT("MATRIARCH DOWN"), FString::Printf(TEXT("%s killed it.  +$%d"), *PS->GetPlayerName(), Paid), FLinearColor(1.f, 0.85f, 0.2f));
		}
	}
	if (ADHCharacter* Char = Cast<ADHCharacter>(Killer->GetPawn()))
	{
		if (const int32 Vamp = PS->GetPerk(EDHPerk::Vampire))
		{
			Char->Survival->Heal(4.f * Vamp);
		}
	}
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(Killer))
	{
		PC->ClientReward(Paid, XP, bHeadshot);
		const bool bBoss = Type == EDHZombieType::Boss || Type == EDHZombieType::Matriarch;
		PC->ClientKill((bHeadshot ? DHStat::Head : 0) | (bMelee ? DHStat::Melee : 0) | (bBlast ? DHStat::Blast : 0) | (bBoss ? DHStat::Boss : 0));
	}
}

void ADHGameMode::RollContracts(ADHPlayerState* PS)
{
	const ADHGameState* GS = GetGameState<ADHGameState>();
	if (!PS || !GS)
	{
		return;
	}
	TArray<EDHWeaponId> Weapons;
	if (const ADHCharacter* Char = Cast<ADHCharacter>(PS->GetPawn()))
	{
		for (int32 i = 0; i < 2; ++i)
		{
			if (Char->Slots[i] != EDHWeaponId::None) Weapons.AddUnique(Char->Slots[i]);
		}
	}
	PS->RollContracts(GS->DayNumber, Weapons);
}

EDHNightEvent ADHGameMode::RollNightEvent(int32 Night)
{
	if (ForcedEvent != EDHNightEvent::MAX)
	{
		const EDHNightEvent E = ForcedEvent;
		ForcedEvent = EDHNightEvent::MAX;
		LastEvent = E;
		return E;
	}
	// from night 2, a bit less than every second night; never the same twice in a row
	if (Night < 2 || FMath::FRand() > 0.45f)
	{
		LastEvent = EDHNightEvent::None;
		return EDHNightEvent::None;
	}
	TArray<EDHNightEvent> Pool = { EDHNightEvent::BloodMoon, EDHNightEvent::Fog, EDHNightEvent::Swarm };
	if (Night >= 3)
	{
		Pool.Add(EDHNightEvent::Toxic);
	}
	if (Night >= 4)
	{
		Pool.Add(EDHNightEvent::Siege); // once there is a base worth besieging (and riot infected)
	}
	Pool.Remove(LastEvent);
	LastEvent = Pool[FMath::RandRange(0, Pool.Num() - 1)];
	return LastEvent;
}

// ----------------------------------------------------------------------------
// Weather
// ----------------------------------------------------------------------------

void ADHGameMode::SetWeather(EDHWeather NewWeather, bool bInstant)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	if (!GS)
	{
		return;
	}
	float Duration = 120.f;
	switch (NewWeather)
	{
	case EDHWeather::Clear:
		TargetCloud = 0.12f; TargetRain = 0.f; TargetWind = FMath::FRandRange(0.15f, 0.4f); TargetMist = 0.f;
		Duration = FMath::FRandRange(120.f, 240.f);
		break;
	case EDHWeather::Cloudy:
		TargetCloud = 0.7f; TargetRain = 0.f; TargetWind = FMath::FRandRange(0.35f, 0.6f); TargetMist = 0.f;
		Duration = FMath::FRandRange(90.f, 180.f);
		break;
	case EDHWeather::Rain:
		TargetCloud = 0.9f; TargetRain = FMath::FRandRange(0.45f, 0.7f); TargetWind = FMath::FRandRange(0.35f, 0.6f); TargetMist = 0.1f;
		Duration = FMath::FRandRange(90.f, 180.f);
		break;
	case EDHWeather::Storm:
		TargetCloud = 1.f; TargetRain = 1.f; TargetWind = FMath::FRandRange(0.8f, 1.f); TargetMist = 0.15f;
		Duration = FMath::FRandRange(70.f, 140.f);
		break;
	case EDHWeather::Fog:
		TargetCloud = 0.55f; TargetRain = 0.f; TargetWind = 0.05f; TargetMist = 0.85f;
		Duration = FMath::FRandRange(90.f, 160.f);
		break;
	default:
		break;
	}
	if (GS->Weather != NewWeather && !bInstant)
	{
		if (NewWeather == EDHWeather::Storm) Announce(TEXT("A storm is rolling in"), FLinearColor(0.7f, 0.8f, 1.f));
		if (NewWeather == EDHWeather::Fog)   Announce(TEXT("Fog is rising"), FLinearColor(0.8f, 0.85f, 0.9f));
	}
	GS->Weather = NewWeather;
	WeatherUntil = GetWorld()->GetTimeSeconds() + Duration;
	if (bInstant)
	{
		GS->Cloud = TargetCloud;
		GS->Rain = TargetRain;
		GS->Wind = TargetWind;
		GS->Mist = TargetMist;
	}
	UE_LOG(LogTemp, Log, TEXT("DHTest weather: %s for %.0f s"), *DHData::WeatherName(NewWeather), Duration);
}

EDHWeather ADHGameMode::RollWeather() const
{
	const ADHGameState* GS = GetGameState<ADHGameState>();
	const EDHWeather Now = GS ? GS->Weather : EDHWeather::Clear;
	const float Hour = GS ? GS->TimeOfDay : 12.f;
	// clouds come before rain, rain before storms; mist mostly in the early hours
	float Weights[(int32)EDHWeather::MAX] = { 3.f, 2.5f, 1.2f, 0.25f, 0.3f };
	if (Now == EDHWeather::Cloudy) { Weights[(int32)EDHWeather::Rain] = 2.5f; Weights[(int32)EDHWeather::Storm] = 0.8f; }
	if (Now == EDHWeather::Rain)   { Weights[(int32)EDHWeather::Storm] = 1.2f; Weights[(int32)EDHWeather::Cloudy] = 2.f; }
	if (Now == EDHWeather::Storm)  { Weights[(int32)EDHWeather::Rain] = 2.5f; Weights[(int32)EDHWeather::Storm] = 0.f; }
	if (Hour >= 3.f && Hour < 10.f) { Weights[(int32)EDHWeather::Fog] = 2.f; }
	if (Now != EDHWeather::Clear) { Weights[(int32)Now] *= 0.4f; }
	float Total = 0.f;
	for (float W : Weights) Total += W;
	float Pick = FMath::FRandRange(0.f, Total);
	for (int32 i = 0; i < (int32)EDHWeather::MAX; ++i)
	{
		Pick -= Weights[i];
		if (Pick <= 0.f)
		{
			return (EDHWeather)i;
		}
	}
	return EDHWeather::Clear;
}

void ADHGameMode::TickWeather(float DeltaSeconds)
{
	ADHGameState* GS = GetGameState<ADHGameState>();
	if (!GS)
	{
		return;
	}
	if (GetWorld()->GetTimeSeconds() >= WeatherUntil)
	{
		SetWeather(RollWeather());
	}
	// the sky closes in first, then it starts to rain; it clears up after the rain stops
	GS->Cloud = FMath::FInterpConstantTo(GS->Cloud, FMath::Max(TargetCloud, GS->Rain), DeltaSeconds, 0.02f);
	const float RainGoal = (TargetRain > 0.f && GS->Cloud < 0.6f) ? 0.f : TargetRain;
	GS->Rain = FMath::FInterpConstantTo(GS->Rain, RainGoal, DeltaSeconds, 0.025f);
	GS->Wind = FMath::FInterpConstantTo(GS->Wind, TargetWind, DeltaSeconds, 0.02f);
	GS->Mist = FMath::FInterpConstantTo(GS->Mist, TargetMist, DeltaSeconds, 0.015f);
}

void ADHGameMode::Announce(const FString& Text, const FLinearColor& Color)
{
	if (ADHGameState* GS = GetGameState<ADHGameState>())
	{
		GS->MulticastAnnounce(Text, Color);
	}
}
