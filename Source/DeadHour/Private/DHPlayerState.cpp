#include "DHPlayerState.h"

#include "DHCharacter.h"
#include "DHGameState.h"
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
	DOREPLIFETIME(ADHPlayerState, StarterKit);
	DOREPLIFETIME(ADHPlayerState, TotalScore);
	DOREPLIFETIME(ADHPlayerState, XP);
	DOREPLIFETIME(ADHPlayerState, Level);
	DOREPLIFETIME(ADHPlayerState, Headshots);
	DOREPLIFETIME(ADHPlayerState, BossKills);
	DOREPLIFETIME(ADHPlayerState, PerkPoints);
	DOREPLIFETIME(ADHPlayerState, PerkLevels);
	DOREPLIFETIME(ADHPlayerState, PerkOffer);
	DOREPLIFETIME(ADHPlayerState, bReady);
	DOREPLIFETIME(ADHPlayerState, Contracts);
}

void ADHPlayerState::RollContracts(int32 Day, const TArray<EDHWeaponId>& Weapons)
{
	Contracts.Reset();
	TArray<EDHContractKind> Kinds;
	for (int32 i = 0; i < (int32)EDHContractKind::MAX; ++i)
	{
		const EDHContractKind K = (EDHContractKind)i;
		if (K == EDHContractKind::WeaponKills && Weapons.Num() == 0)
		{
			continue;
		}
		Kinds.Add(K);
	}
	const int32 D = FMath::Max(1, Day);
	while (Contracts.Num() < 3 && Kinds.Num() > 0)
	{
		const int32 Pick = FMath::RandRange(0, Kinds.Num() - 1);
		FDHContract C;
		C.Kind = Kinds[Pick];
		Kinds.RemoveAtSwap(Pick);
		float Difficulty = 1.f; // reward scale
		switch (C.Kind)
		{
		case EDHContractKind::Kills:
			C.Goal = FMath::Min(25 + 15 * D, 160);
			break;
		case EDHContractKind::Headshots:
			C.Goal = FMath::Min(8 + 5 * D, 60);
			Difficulty = 1.3f;
			break;
		case EDHContractKind::KillType:
		{
			// one of the specials that are around by now
			TArray<EDHZombieType> Types = { EDHZombieType::Runner, EDHZombieType::Brute };
			for (EDHZombieType T : { EDHZombieType::Bloater, EDHZombieType::Spitter, EDHZombieType::Armored, EDHZombieType::Screamer, EDHZombieType::Leaper })
			{
				if (DHData::GetZombie(T).FirstNight <= D) Types.Add(T);
			}
			const EDHZombieType T = Types[FMath::RandRange(0, Types.Num() - 1)];
			C.Param = (uint8)T;
			C.Goal = T == EDHZombieType::Runner ? 12 + 8 * D : T == EDHZombieType::Screamer ? 2 : T == EDHZombieType::Leaper ? 4 + D : 3 + D / 2;
			Difficulty = T == EDHZombieType::Runner ? 1.f : 1.5f;
			break;
		}
		case EDHContractKind::WeaponKills:
			C.Param = (uint8)Weapons[FMath::RandRange(0, Weapons.Num() - 1)];
			C.Goal = FMath::Min(15 + 8 * D, 90);
			break;
		case EDHContractKind::ExplosiveKills:
			C.Goal = FMath::Min(5 + 3 * D, 40);
			Difficulty = 1.3f;
			break;
		case EDHContractKind::MeleeKills:
			C.Goal = FMath::Min(3 + 2 * D, 20);
			Difficulty = 1.5f;
			break;
		case EDHContractKind::LootContainers:
			C.Goal = FMath::Min(6 + 2 * D, 20);
			Difficulty = 0.8f;
			break;
		default:
			break;
		}
		C.RewardCash = FMath::RoundToInt((150.f + 60.f * D) * Difficulty / 10.f) * 10;
		C.RewardXP = FMath::RoundToInt((60.f + 25.f * D) * Difficulty);
		Contracts.Add(C);
	}
}

void ADHPlayerState::ProgressContract(EDHContractKind Kind, uint8 Param, int32 Amount)
{
	for (FDHContract& C : Contracts)
	{
		if (C.Kind != Kind || C.IsDone())
		{
			continue;
		}
		if ((Kind == EDHContractKind::KillType || Kind == EDHContractKind::WeaponKills) && C.Param != Param)
		{
			continue;
		}
		C.Progress = FMath::Min(C.Goal, C.Progress + Amount);
		if (C.IsDone())
		{
			AddCash(C.RewardCash);
			AddXP(C.RewardXP);
			if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwner()))
			{
				PC->ClientContractDone(DHData::ContractText(C), C.RewardCash, C.RewardXP);
			}
		}
	}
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
	TotalScore += FMath::RoundToInt(Amount * ADHGameState::DifficultyOf(this).Score);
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
