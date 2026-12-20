#include "DHGameState.h"

#include "DHPlayerController.h"
#include "DHAssetSettings.h"
#include "DHCityGenerator.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

ADHGameState::ADHGameState()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ADHGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHGameState, TimeOfDay);
	DOREPLIFETIME(ADHGameState, HoursPerSecond);
	DOREPLIFETIME(ADHGameState, Phase);
	DOREPLIFETIME(ADHGameState, DayNumber);
	DOREPLIFETIME(ADHGameState, PhaseTimeRemaining);
	DOREPLIFETIME(ADHGameState, ZombiesAlive);
	DOREPLIFETIME(ADHGameState, HordeRemaining);
	DOREPLIFETIME(ADHGameState, bBuildingAllowed);
	DOREPLIFETIME(ADHGameState, bBossAlive);
	DOREPLIFETIME(ADHGameState, BossHealth);
	DOREPLIFETIME(ADHGameState, BossType);
	DOREPLIFETIME(ADHGameState, NightEvent);
	DOREPLIFETIME(ADHGameState, HordeYaws);
	DOREPLIFETIME(ADHGameState, DailyDate);
	DOREPLIFETIME(ADHGameState, bAirdropActive);
	DOREPLIFETIME(ADHGameState, AirdropLocation);
	DOREPLIFETIME(ADHGameState, ReadyCount);
	DOREPLIFETIME(ADHGameState, LivingPlayers);
	DOREPLIFETIME(ADHGameState, Difficulty);
	DOREPLIFETIME(ADHGameState, Rain);
	DOREPLIFETIME(ADHGameState, Wind);
	DOREPLIFETIME(ADHGameState, Weather);
	DOREPLIFETIME(ADHGameState, Cloud);
	DOREPLIFETIME(ADHGameState, Mist);
	DOREPLIFETIME(ADHGameState, bWaves);
	DOREPLIFETIME(ADHGameState, bCampaign);
	DOREPLIFETIME(ADHGameState, CampaignId);
	DOREPLIFETIME(ADHGameState, ChapterId);
	DOREPLIFETIME(ADHGameState, Stage);
	DOREPLIFETIME(ADHGameState, RouteProgress);
	DOREPLIFETIME(ADHGameState, RouteLength);
	DOREPLIFETIME(ADHGameState, Objective);
	DOREPLIFETIME(ADHGameState, StageTimer);
	DOREPLIFETIME(ADHGameState, Wave);
	DOREPLIFETIME(ADHGameState, WaveLeft);
	DOREPLIFETIME(ADHGameState, WaveBreak);
	DOREPLIFETIME(ADHGameState, KillshotUntil);
	DOREPLIFETIME(ADHGameState, DoubleScoreUntil);
}

bool ADHGameState::IsWaves(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const ADHGameState* GS = World ? World->GetGameState<ADHGameState>() : nullptr;
	return GS && GS->bWaves;
}

bool ADHGameState::IsCampaign(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const ADHGameState* GS = World ? World->GetGameState<ADHGameState>() : nullptr;
	return GS && GS->bCampaign;
}

bool ADHGameState::IsArcade(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const ADHGameState* GS = World ? World->GetGameState<ADHGameState>() : nullptr;
	return GS && (GS->bWaves || GS->bCampaign);
}

void ADHGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		// smooth the sun between net updates
		TimeOfDay = FMath::Fmod(TimeOfDay + HoursPerSecond * DeltaSeconds, 24.f);
		PhaseTimeRemaining = FMath::Max(0.f, PhaseTimeRemaining - DeltaSeconds);
		WaveBreak = FMath::Max(0.f, WaveBreak - DeltaSeconds);
	}
}

const FDHDifficultyDef& ADHGameState::DifficultyOf(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const ADHGameState* GS = World ? World->GetGameState<ADHGameState>() : nullptr;
	return DHData::GetDifficulty(GS ? GS->Difficulty : EDHDifficulty::Normal);
}

void ADHGameState::MulticastHordeStart_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	DHAssets::PlaySound2D(this, DHAssets::Load(UDHAssetSettings::Get()->HordeStartSound));
	// the horde calls out from every side it comes from: screams and growls far off in that direction, one side
	// after the other, so you hear where they are before you see them
	for (int32 i = 0; i < HordeYaws.Num(); ++i)
	{
		for (int32 Voice = 0; Voice < 4; ++Voice)
		{
			const TWeakObjectPtr<ADHGameState> Self(this);
			const float Yaw = HordeYaws[i];
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, [Self, Yaw, Voice]() { if (Self.IsValid()) Self->PlayHordeCall(Yaw, Voice); },
				0.8f + i * 1.6f + Voice * 0.35f + FMath::FRandRange(0.f, 0.2f), false);
		}
	}
}

int32 ADHGameState::TodayDate()
{
	const FDateTime Now = FDateTime::Now();
	return Now.GetYear() * 10000 + Now.GetMonth() * 100 + Now.GetDay();
}

int32 ADHGameState::DailySeed(int32 Date)
{
	// a cheap hash so days next to each other get cities far apart
	uint32 H = (uint32)Date * 2654435761u;
	H ^= H >> 15;
	H *= 2246822519u;
	H ^= H >> 13;
	return 1 + (int32)(H % 999999u);
}

FString ADHGameState::DateText(int32 Date)
{
	return FString::Printf(TEXT("%02d.%02d."), Date % 100, (Date / 100) % 100);
}

FVector ADHGameState::HordeEntryPoint(const UObject* WorldContext, float Yaw)
{
	float Half = 20000.f;
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<ADHCityGenerator> It(World); It; ++It)
		{
			Half = It->GetHalfExtent();
			break;
		}
	}
	// keep in step with ADHHordeDirector::BeginHorde
	const float Rad = FMath::DegreesToRadians(Yaw);
	return FVector(FMath::Cos(Rad), FMath::Sin(Rad), 0.f) * (Half + 2500.f);
}

void ADHGameState::PlayHordeCall(float Yaw, int32 Voice)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Me = PC ? PC->GetPawn() : nullptr;
	if (!Me)
	{
		return;
	}
	const FVector From = Me->GetActorLocation();
	const FVector Entry = HordeEntryPoint(this, Yaw);
	FVector Dir = (Entry - From).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		Dir = FRotator(0.f, Yaw, 0.f).Vector();
	}
	// 26 m off (closer if they come in right here), spread a little sideways and up
	const FVector Side(-Dir.Y, Dir.X, 0.f);
	const FVector At = From + Dir * FMath::Min(2600.f, FVector::Dist2D(Entry, From)) + Side * FMath::FRandRange(-500.f, 500.f) + FVector(0.f, 0.f, 300.f);
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	// two screams and two growls, low and rough
	const bool bScream = Voice % 2 == 0 && Art->ZombieScreams.Num() > 0;
	USoundBase* Sound = DHAssets::LoadRandom(bScream ? Art->ZombieScreams : Voice == 1 && Art->ZombieChaseGrowls.Num() > 0 ? Art->ZombieChaseGrowls : Art->ZombieGrowls);
	const float Pitch = bScream ? FMath::FRandRange(0.78f, 0.92f) : FMath::FRandRange(0.6f, 0.75f);
	DHAssets::PlaySound3D(this, Sound, At, 9000.f, 1.f, Pitch);
}

void ADHGameState::MulticastAnnounce_Implementation(const FString& Text, FLinearColor Color)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ADHPlayerController* PC = Cast<ADHPlayerController>(It->Get());
		if (PC && PC->IsLocalController())
		{
			PC->PushMessage(Text, Color);
		}
	}
}

void ADHGameState::MulticastBanner_Implementation(const FString& Title, const FString& Subtitle, FLinearColor Color)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ADHPlayerController* PC = Cast<ADHPlayerController>(It->Get());
		if (PC && PC->IsLocalController())
		{
			PC->ShowBanner(Title, Subtitle, Color);
		}
	}
}

FString ADHGameState::CompassName(float Yaw, bool bShort)
{
	static const TCHAR* Short[8] = { TEXT("N"), TEXT("NE"), TEXT("E"), TEXT("SE"), TEXT("S"), TEXT("SW"), TEXT("W"), TEXT("NW") };
	static const TCHAR* Long[8] = { TEXT("NORTH"), TEXT("NORTH-EAST"), TEXT("EAST"), TEXT("SOUTH-EAST"), TEXT("SOUTH"), TEXT("SOUTH-WEST"), TEXT("WEST"), TEXT("NORTH-WEST") };
	const int32 Index = FMath::RoundToInt(FRotator::ClampAxis(Yaw) / 45.f) % 8;
	return bShort ? Short[Index] : Long[Index];
}

FString ADHGameState::HordeFromText(bool bShort) const
{
	TArray<FString> Names;
	for (const float Yaw : HordeYaws)
	{
		Names.AddUnique(CompassName(Yaw, bShort));
	}
	if (bShort || Names.Num() < 2)
	{
		return FString::Join(Names, TEXT(" + "));
	}
	const FString Last = Names.Pop();
	return FString::Join(Names, TEXT(", ")) + TEXT(" and ") + Last;
}
