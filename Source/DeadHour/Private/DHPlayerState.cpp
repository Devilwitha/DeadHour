#include "DHPlayerState.h"

#include "DHCharacter.h"
#include "DHPlayerController.h"
#include "DHSurvivalComponent.h"

#include "Net/UnrealNetwork.h"

ADHPlayerState::ADHPlayerState()
{
	PerkLevels.Init(0, (int32)EDHPerk::MAX);
	Cash = 100;
}

void ADHPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHPlayerState, PlayerKills);
	DOREPLIFETIME(ADHPlayerState, ZombieKills);
	DOREPLIFETIME(ADHPlayerState, Deaths);
	DOREPLIFETIME(ADHPlayerState, NightsSurvived);
	DOREPLIFETIME(ADHPlayerState, Cash);
	DOREPLIFETIME(ADHPlayerState, TotalScore);
	DOREPLIFETIME(ADHPlayerState, XP);
	DOREPLIFETIME(ADHPlayerState, Level);
	DOREPLIFETIME(ADHPlayerState, Headshots);
	DOREPLIFETIME(ADHPlayerState, BossKills);
	DOREPLIFETIME(ADHPlayerState, PerkPoints);
	DOREPLIFETIME(ADHPlayerState, PerkLevels);
	DOREPLIFETIME(ADHPlayerState, PerkOffer);
	DOREPLIFETIME(ADHPlayerState, bReady);
}

int32 ADHPlayerState::AddCash(int32 Amount, bool bBounty)
{
	if (bBounty)
	{
		Amount = FMath::RoundToInt(Amount * (1.f + 0.25f * GetPerk(EDHPerk::BountyHunter)));
	}
	Cash = FMath::Max(0, Cash + Amount);
	return Amount;
}

void ADHPlayerState::AddXP(int32 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	XP += Amount;
	TotalScore += Amount;
	bool bLeveled = false;
	while (XP >= DHData::XPForLevel(Level))
	{
		XP -= DHData::XPForLevel(Level);
		Level++;
		PerkPoints++;
		bLeveled = true;
	}
	if (bLeveled)
	{
		if (PerkOffer.Num() == 0)
		{
			RollPerkOffer();
		}
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwner()))
		{
			PC->ClientLevelUp(Level);
		}
	}
}

void ADHPlayerState::RollPerkOffer()
{
	PerkOffer.Reset();
	TArray<uint8> Pool;
	for (int32 i = 0; i < (int32)EDHPerk::MAX; ++i)
	{
		if (GetPerk((EDHPerk)i) < DHData::GetPerk((EDHPerk)i).MaxLevel)
		{
			Pool.Add((uint8)i);
		}
	}
	while (PerkOffer.Num() < 3 && Pool.Num() > 0)
	{
		const int32 Pick = FMath::RandRange(0, Pool.Num() - 1);
		PerkOffer.Add(Pool[Pick]);
		Pool.RemoveAtSwap(Pick);
	}
}

bool ADHPlayerState::ChoosePerk(int32 Index)
{
	if (PerkPoints <= 0 || !PerkOffer.IsValidIndex(Index))
	{
		return false;
	}
	const EDHPerk Perk = (EDHPerk)PerkOffer[Index];
	if (GetPerk(Perk) >= DHData::GetPerk(Perk).MaxLevel)
	{
		return false;
	}
	PerkLevels[(int32)Perk]++;
	PerkPoints--;
	PerkOffer.Reset();
	if (PerkPoints > 0)
	{
		RollPerkOffer();
	}
	// perks that change the body right away
	if (ADHCharacter* Char = Cast<ADHCharacter>(GetPawn()))
	{
		Char->ApplyPerks();
		if (Perk == EDHPerk::Juggernaut)
		{
			Char->Survival->Heal(25.f);
		}
	}
	return true;
}
