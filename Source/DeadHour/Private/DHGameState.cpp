#include "DHGameState.h"

#include "DHPlayerController.h"
#include "DHAssetSettings.h"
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
}

void ADHGameState::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		// smooth the sun between net updates
		TimeOfDay = FMath::Fmod(TimeOfDay + HoursPerSecond * DeltaSeconds, 24.f);
		PhaseTimeRemaining = FMath::Max(0.f, PhaseTimeRemaining - DeltaSeconds);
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
