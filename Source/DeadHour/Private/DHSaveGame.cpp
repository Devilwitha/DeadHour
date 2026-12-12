#include "DHSaveGame.h"

#include "DHBuildable.h"
#include "DHCharacter.h"
#include "DHGameState.h"
#include "DHInventoryComponent.h"
#include "DHLootContainer.h"
#include "DHMenu.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"
#include "DHWorkbench.h"

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* GRunSlot = TEXT("DeadHourRun");

	bool IsCityContainer(const ADHLootContainer* C)
	{
		return C && !C->IsActorBeingDestroyed() && C->Kind != EDHContainer::Bag && C->Kind != EDHContainer::Airdrop;
	}
}

void UDHSaveGame::CaptureWorld(UWorld* World, const ADHCharacter* Char)
{
	Version = CurrentVersion;
	SavedAt = FDateTime::Now();
	if (!World || !Char)
	{
		return;
	}
	if (const ADHGameState* GS = World->GetGameState<ADHGameState>())
	{
		TimeOfDay = GS->TimeOfDay;
		DayNumber = GS->DayNumber;
		NightEvent = GS->NightEvent;
		HordeYaws = GS->HordeYaws;
		Weather = GS->Weather;
		Difficulty = GS->Difficulty;
	}
	const ADHPlayerState* PS = Char->GetPlayerState<ADHPlayerState>();

	Pieces.Reset();
	for (TActorIterator<ADHBuildable> It(World); It; ++It)
	{
		if (It->IsActorBeingDestroyed() || It->Health <= 0.f)
		{
			continue;
		}
		FDHSavedPiece& P = Pieces.AddDefaulted_GetRef();
		It->SaveTo(P);
		P.bBed = PS && PS->SpawnBed.Get() == *It;
	}
	Workbenches.Reset();
	for (TActorIterator<ADHWorkbench> It(World); It; ++It)
	{
		if (It->bPlayerBuilt && !It->IsActorBeingDestroyed())
		{
			Workbenches.Add(It->GetActorTransform());
		}
	}
	Looted.Reset();
	for (TActorIterator<ADHLootContainer> It(World); It; ++It)
	{
		if (IsCityContainer(*It) && It->bEmpty)
		{
			FDHSavedContainer& C = Looted.AddDefaulted_GetRef();
			C.Location = It->GetActorLocation();
			C.Kind = It->Kind;
		}
	}

	Location = Char->GetActorLocation();
	View = Char->GetController() ? Char->GetController()->GetControlRotation() : Char->GetActorRotation();
	Slots = { Char->Slots[0], Char->Slots[1] };
	MagAmmo = { Char->MagAmmo[0], Char->MagAmmo[1] };
	Mods = { Char->Mods[0], Char->Mods[1] };
	ActiveSlot = Char->ActiveSlot;
	MeleeItem = Char->MeleeItem;
	Items = Char->Inventory->Items;
	const UDHSurvivalComponent* S = Char->Survival;
	Health = S->Health;
	Hunger = S->Hunger;
	Thirst = S->Thirst;
	Stamina = S->Stamina;
	Armor = S->Armor;
	bBleeding = S->bBleeding;
	bInfected = S->bInfected;

	if (PS)
	{
		PlayerKills = PS->PlayerKills;
		ZombieKills = PS->ZombieKills;
		Deaths = PS->Deaths;
		NightsSurvived = PS->NightsSurvived;
		Cash = PS->Cash;
		StarterKit = PS->StarterKit;
		TotalScore = PS->TotalScore;
		XP = PS->XP;
		Level = PS->Level;
		Headshots = PS->Headshots;
		BossKills = PS->BossKills;
		PerkPoints = PS->PerkPoints;
		PerkLevels = PS->PerkLevels;
		PerkOffer = PS->PerkOffer;
		Contracts = PS->Contracts;
		bSecondWindUsed = PS->bSecondWindUsed;
	}
}

void UDHSaveGame::ApplySurvivor(ADHCharacter* Char) const
{
	if (!Char || !Char->HasAuthority())
	{
		return;
	}
	ADHPlayerState* PS = Char->GetPlayerState<ADHPlayerState>();
	if (PS)
	{
		PS->PlayerKills = PlayerKills;
		PS->ZombieKills = ZombieKills;
		PS->Deaths = Deaths;
		PS->NightsSurvived = NightsSurvived;
		PS->Cash = Cash;
		PS->StarterKit = StarterKit;
		PS->TotalScore = TotalScore;
		PS->XP = XP;
		PS->Level = FMath::Max(1, Level);
		PS->Headshots = Headshots;
		PS->BossKills = BossKills;
		PS->PerkPoints = PerkPoints;
		if (PerkLevels.Num() > 0)
		{
			PS->PerkLevels = PerkLevels;
			PS->PerkLevels.SetNumZeroed(FMath::Max(PS->PerkLevels.Num(), (int32)EDHPerk::MAX));
		}
		PS->PerkOffer = PerkOffer;
		if (Contracts.Num() > 0)
		{
			PS->Contracts = Contracts;
		}
		PS->bSecondWindUsed = bSecondWindUsed;
	}
	Char->ApplyPerks();

	Char->Inventory->Items = Items;
	for (int32 i = 0; i < 2; ++i)
	{
		if (Slots.IsValidIndex(i))   Char->Slots[i] = Slots[i];
		if (MagAmmo.IsValidIndex(i)) Char->MagAmmo[i] = FMath::Max(0, MagAmmo[i]);
		if (Mods.IsValidIndex(i))    Char->Mods[i] = Mods[i];
	}
	Char->ActiveSlot = Char->Slots[FMath::Min<int32>(ActiveSlot, 1)] != EDHWeaponId::None ? FMath::Min<int32>(ActiveSlot, 1) : 0;
	Char->MeleeItem = MeleeItem;
	UDHSurvivalComponent* S = Char->Survival;
	S->Health = FMath::Clamp(Health, 1.f, S->MaxHealth);
	S->Hunger = FMath::Clamp(Hunger, 0.f, 100.f);
	S->Thirst = FMath::Clamp(Thirst, 0.f, 100.f);
	S->Stamina = FMath::Clamp(Stamina, 0.f, 100.f);
	S->Armor = FMath::Clamp(Armor, 0.f, 100.f);
	S->bBleeding = bBleeding;
	S->bInfected = bInfected;
	Char->OnRep_Weapons_Public();

	// back where they saved (a little higher if something stands there now)
	const FRotator Yaw(0.f, View.Yaw, 0.f);
	for (const float Up : { 0.f, 60.f, 160.f })
	{
		if (Char->TeleportTo(Location + FVector(0.f, 0.f, Up), Yaw))
		{
			break;
		}
	}
	if (AController* C = Char->GetController())
	{
		C->SetControlRotation(View);
	}

	// the base, owned by the survivor again (turret and claymore kills count for them)
	UWorld* World = Char->GetWorld();
	for (const FDHSavedPiece& P : Pieces)
	{
		ADHBuildable* B = World->SpawnActorDeferred<ADHBuildable>(ADHBuildable::StaticClass(), P.Xform, Char, Char, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!B)
		{
			continue;
		}
		B->Piece = P.Piece;
		B->HealthScale = P.HealthScale;
		B->FinishSpawning(P.Xform);
		B->LoadFrom(P);
		if (P.bBed && PS)
		{
			PS->SpawnBed = B;
		}
	}
	for (const FTransform& Xform : Workbenches)
	{
		// saved where it stands (its box center), not by its floor point like Spawn()
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ADHWorkbench* Bench = World->SpawnActor<ADHWorkbench>(ADHWorkbench::StaticClass(), Xform, Params))
		{
			Bench->bPlayerBuilt = true;
		}
	}
}

void UDHSaveGame::ApplyContainers(UWorld* World) const
{
	if (!World || Looted.Num() == 0)
	{
		return;
	}
	TArray<ADHLootContainer*> Live;
	for (TActorIterator<ADHLootContainer> It(World); It; ++It)
	{
		if (IsCityContainer(*It))
		{
			Live.Add(*It);
		}
	}
	// the same seed builds the same city: every container stands where it stood
	int32 Matched = 0;
	for (const FDHSavedContainer& Saved : Looted)
	{
		int32 Best = INDEX_NONE;
		float BestDist = FMath::Square(40.f);
		for (int32 i = 0; i < Live.Num(); ++i)
		{
			if (Live[i] && Live[i]->Kind == Saved.Kind)
			{
				const float D = FVector::DistSquared(Live[i]->GetActorLocation(), Saved.Location);
				if (D < BestDist)
				{
					BestDist = D;
					Best = i;
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			continue;
		}
		Live[Best]->TakeAll();
		Live[Best] = nullptr;
		++Matched;
	}
	UE_LOG(LogTemp, Log, TEXT("Run loaded: %d of %d looted containers matched"), Matched, Looted.Num());
}

UDHSaveGame* UDHSaveGame::LoadRun()
{
	if (!UGameplayStatics::DoesSaveGameExist(GRunSlot, 0))
	{
		return nullptr;
	}
	UDHSaveGame* Save = Cast<UDHSaveGame>(UGameplayStatics::LoadGameFromSlot(GRunSlot, 0));
	return (Save && Save->Version == CurrentVersion && Save->Seed != 0) ? Save : nullptr;
}

bool UDHSaveGame::HasRun()
{
	return LoadRun() != nullptr;
}

void UDHSaveGame::DeleteRun()
{
	if (UGameplayStatics::DoesSaveGameExist(GRunSlot, 0))
	{
		UGameplayStatics::DeleteGameInSlot(GRunSlot, 0);
	}
}

bool UDHSaveGame::WriteRun()
{
	return UGameplayStatics::SaveGameToSlot(this, GRunSlot, 0);
}

FText UDHSaveGame::DescribeRun()
{
	const UDHSaveGame* Save = LoadRun();
	if (!Save)
	{
		return FText::GetEmpty();
	}
	const int32 Minutes = FMath::FloorToInt(FMath::Fmod(Save->TimeOfDay, 24.f) * 60.f);
	const FString Clock = FString::Printf(TEXT("%02d:%02d"), Minutes / 60, Minutes % 60);
	const bool bNight = Save->TimeOfDay < 6.f;
	FString Info = FString::Printf(TEXT("%s %d  -  %s  -  $%d"), bNight ? TEXT("Nacht") : TEXT("Tag"), Save->DayNumber, *Clock, Save->Cash);
	if (Save->Difficulty != EDHDifficulty::Normal)
	{
		Info += TEXT("  -  ") + DHMenuText::Difficulty((int32)Save->Difficulty).ToString();
	}
	if (Save->DailyDate > 0)
	{
		Info = FString::Printf(TEXT("Tageslauf %s  -  "), *ADHGameState::DateText(Save->DailyDate)) + Info;
	}
	return FText::FromString(Info);
}
