#include "DHHordeDirector.h"

#include "DHCharacter.h"
#include "DHGameState.h"
#include "DHZombie.h"

#include "Engine/World.h"
#include "EngineUtils.h"

TWeakObjectPtr<ADHHordeDirector> ADHHordeDirector::Instance;

namespace
{
	constexpr float GridCell = 300.f;
	FIntPoint CellOf(const FVector& L) { return FIntPoint(FMath::FloorToInt(L.X / GridCell), FMath::FloorToInt(L.Y / GridCell)); }
}

ADHHordeDirector::ADHHordeDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
#if PLATFORM_ANDROID || PLATFORM_IOS
	MaxAlive = 60;
	HordeBase = 32;
	HordePerDay = 18;
	HordeCap = 180;
	AmbientPerPlayer = 6;
#endif
}

void ADHHordeDirector::BeginPlay()
{
	Super::BeginPlay();
	Instance = this;
}

void ADHHordeDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Instance.Get() == this)
	{
		Instance.Reset();
	}
	Super::EndPlay(Reason);
}

ADHHordeDirector* ADHHordeDirector::Get(const UObject* WorldContext)
{
	ADHHordeDirector* D = Instance.Get();
	if (D && WorldContext && D->GetWorld() == WorldContext->GetWorld())
	{
		return D;
	}
	return nullptr;
}

void ADHHordeDirector::RegisterZombie(ADHZombie* Z)
{
	Zombies.AddUnique(Z);
}

void ADHHordeDirector::UnregisterZombie(ADHZombie* Z)
{
	Zombies.Remove(Z);
}

void ADHHordeDirector::RebuildGrid()
{
	Grid.Reset();
	for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
	{
		if (ADHZombie* Z = W.Get())
		{
			Grid.Add(CellOf(Z->GetActorLocation()), Z);
		}
	}
}

void ADHHordeDirector::ForEachNearbyZombie(const FVector& Location, float Radius, TFunctionRef<void(ADHZombie*)> Func)
{
	const FIntPoint C = CellOf(Location);
	const int32 R = FMath::CeilToInt(Radius / GridCell);
	TArray<ADHZombie*> Found;
	for (int32 X = -R; X <= R; ++X)
	{
		for (int32 Y = -R; Y <= R; ++Y)
		{
			Found.Reset();
			Grid.MultiFind(FIntPoint(C.X + X, C.Y + Y), Found);
			for (ADHZombie* Z : Found)
			{
				if (IsValid(Z) && !Z->bDead && FVector::DistSquared2D(Z->GetActorLocation(), Location) < Radius * Radius)
				{
					Func(Z);
				}
			}
		}
	}
}

bool ADHHordeDirector::FindGround(const FVector& XY, FVector& OutLocation) const
{
	FHitResult Hit;
	const FVector Start(XY.X, XY.Y, 8000.f);
	const FVector End(XY.X, XY.Y, -500.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHSpawnGround), false);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	// Roof of a building or a wall -> not a valid spawn
	if (Hit.ImpactPoint.Z > 60.f || Hit.GetActor() == nullptr)
	{
		return false;
	}
	OutLocation = Hit.ImpactPoint + FVector(0.f, 0.f, 100.f);
	return true;
}

int32 ADHHordeDirector::CurrentNight() const
{
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	return GS ? GS->DayNumber : 1;
}

int32 ADHHordeDirector::HordeAlive() const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
	{
		if (W.IsValid() && !W->bDead && W->IsHorde()) ++N;
	}
	return N;
}

EDHZombieType ADHHordeDirector::PickType(int32 Night, bool bHorde, EDHNightEvent Event)
{
	// weights per type, specials join the mix on their first night and grow more common after
	float Weights[(int32)EDHZombieType::MAX] = {};
	auto Unlocked = [Night](EDHZombieType T) { return Night >= DHData::GetZombie(T).FirstNight; };
	auto Grow = [Night](EDHZombieType T) { return 1.f + 0.25f * FMath::Max(0, Night - DHData::GetZombie(T).FirstNight); };
	if (bHorde && Event == EDHNightEvent::Swarm)
	{
		Weights[(int32)EDHZombieType::Runner] = 72.f;
		Weights[(int32)EDHZombieType::Leaper] = 28.f;
	}
	else if (bHorde)
	{
		// Freaker-style horde: mostly runners
		Weights[(int32)EDHZombieType::Runner] = 62.f;
		Weights[(int32)EDHZombieType::Shambler] = 24.f;
		Weights[(int32)EDHZombieType::Brute] = 4.f + Night * 0.8f;
		if (Unlocked(EDHZombieType::Bloater))  Weights[(int32)EDHZombieType::Bloater] = 4.f * Grow(EDHZombieType::Bloater);
		if (Unlocked(EDHZombieType::Spitter))  Weights[(int32)EDHZombieType::Spitter] = 4.f * Grow(EDHZombieType::Spitter);
		if (Unlocked(EDHZombieType::Armored))  Weights[(int32)EDHZombieType::Armored] = 4.f * Grow(EDHZombieType::Armored);
		if (Unlocked(EDHZombieType::Screamer)) Weights[(int32)EDHZombieType::Screamer] = 1.5f * Grow(EDHZombieType::Screamer);
		if (Unlocked(EDHZombieType::Leaper))   Weights[(int32)EDHZombieType::Leaper] = 5.f * Grow(EDHZombieType::Leaper);
		if (Event == EDHNightEvent::Toxic)
		{
			Weights[(int32)EDHZombieType::Spitter] = FMath::Max(Weights[(int32)EDHZombieType::Spitter], 4.f) * 4.f;
			Weights[(int32)EDHZombieType::Bloater] = FMath::Max(Weights[(int32)EDHZombieType::Bloater], 4.f) * 3.f;
		}
	}
	else
	{
		Weights[(int32)EDHZombieType::Shambler] = 80.f;
		Weights[(int32)EDHZombieType::Runner] = 15.f;
		if (Night >= 3)
		{
			Weights[(int32)EDHZombieType::Bloater] = 3.f;
			Weights[(int32)EDHZombieType::Spitter] = 3.f;
		}
		if (Night >= 4)
		{
			Weights[(int32)EDHZombieType::Leaper] = 4.f;
		}
		if (Night >= 5)
		{
			Weights[(int32)EDHZombieType::Armored] = 3.f;
			Weights[(int32)EDHZombieType::Screamer] = 1.f;
		}
	}
	float Total = 0.f;
	for (float W : Weights) Total += W;
	float R = FMath::FRandRange(0.f, Total);
	for (int32 i = 0; i < (int32)EDHZombieType::MAX; ++i)
	{
		R -= Weights[i];
		if (R <= 0.f && Weights[i] > 0.f)
		{
			return (EDHZombieType)i;
		}
	}
	return EDHZombieType::Shambler;
}

void ADHHordeDirector::SpawnGuards(const FVector& Center, int32 Count)
{
	for (int32 Attempt = 0; Attempt < Count * 3 && Count > 0; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(700.f, 1600.f);
		FVector Loc;
		if (FindGround(Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f), Loc) && SpawnZombie(Loc, false, PickType(CurrentNight() + 2, false)))
		{
			--Count;
		}
	}
}

ADHZombie* ADHHordeDirector::SpawnZombie(const FVector& Location, bool bHorde, EDHZombieType Type)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	const FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	ADHZombie* Z = GetWorld()->SpawnActor<ADHZombie>(ADHZombie::StaticClass(), Location, Rot, P);
	if (!Z)
	{
		return nullptr;
	}

	Z->Init(Type, bHorde, CurrentNight());
	if (bHorde && HordeEvent == EDHNightEvent::BloodMoon && bHordeActive)
	{
		Z->BoostSpeed(1.15f);
	}
	RegisterZombie(Z);
	return Z;
}

void ADHHordeDirector::BeginHorde(int32 Day, EDHNightEvent InEvent)
{
	bHordeActive = true;
	HordeEvent = InEvent;
	float Size = HordeBase + HordePerDay * FMath::Max(0, Day - 1);
	if (HordeEvent == EDHNightEvent::BloodMoon) Size *= 1.5f;
	if (HordeEvent == EDHNightEvent::Swarm)     Size *= 1.8f;
	HordeToSpawn = FMath::Min(FMath::RoundToInt(Size), HordeCap);
	HordeTotal = HordeToSpawn;
	// every third night a boss comes with the horde: Behemoth, then the Matriarch, from night 9 both
	PendingBosses.Reset();
	if (Day % 3 == 0)
	{
		const bool bMatriarch = (Day / 3) % 2 == 0;
		PendingBosses.Add(bMatriarch ? EDHZombieType::Matriarch : EDHZombieType::Boss);
		if (Day >= 9)
		{
			PendingBosses.Add(bMatriarch ? EDHZombieType::Boss : EDHZombieType::Matriarch);
		}
	}
	SpawnAccumulator = 0.f;

	// The horde enters from 1-3 sides of the city and flows through the streets
	HordeEntryPoints.Reset();
	const int32 Streams = FMath::Clamp(1 + Day / 2, 1, 3);
	const float StartAngle = FMath::FRandRange(0.f, 360.f);
	for (int32 i = 0; i < Streams; ++i)
	{
		const float Angle = FMath::DegreesToRadians(StartAngle + i * (360.f / Streams));
		const float Dist = CityHalfExtent + 2500.f;
		HordeEntryPoints.Add(FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f));
	}
}

void ADHHordeDirector::EndHorde()
{
	bHordeActive = false;
	HordeToSpawn = 0;
	PendingBosses.Reset();
	HordeEvent = EDHNightEvent::None;
	// Sunrise: every infected burns (day roamers get respawned by the ambient system)
	TArray<TWeakObjectPtr<ADHZombie>> Copy = Zombies;
	for (const TWeakObjectPtr<ADHZombie>& W : Copy)
	{
		if (ADHZombie* Z = W.Get())
		{
			Z->Burn();
		}
	}
}

void ADHHordeDirector::ReportNoise(const FVector& Location, float Radius)
{
	ForEachNearbyZombie(Location, FMath::Min(Radius, 3000.f), [&Location](ADHZombie* Z) { Z->HearNoise(Location); });
	// grid query is capped for perf; far ones get a linear pass
	if (Radius > 3000.f)
	{
		for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
		{
			ADHZombie* Z = W.Get();
			if (Z && !Z->bDead && FVector::DistSquared(Z->GetActorLocation(), Location) < Radius * Radius)
			{
				Z->HearNoise(Location);
			}
		}
	}
}

void ADHHordeDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Zombies.RemoveAll([](const TWeakObjectPtr<ADHZombie>& W) { return !W.IsValid() || W->bDead; });

	GridTimer -= DeltaSeconds;
	if (GridTimer <= 0.f)
	{
		GridTimer = 0.15f;
		RebuildGrid();
	}

	if (bHordeActive)
	{
		TickHorde(DeltaSeconds);
	}
	else
	{
		AmbientTimer -= DeltaSeconds;
		if (AmbientTimer <= 0.f)
		{
			AmbientTimer = 2.f;
			TickAmbient();
		}
	}

	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		GS->ZombiesAlive = Zombies.Num();
		GS->HordeRemaining = HordeToSpawn;
	}
}

void ADHHordeDirector::TickHorde(float DeltaSeconds)
{
	if (HordeEntryPoints.Num() == 0)
	{
		return;
	}
	// bosses walk in with the second half of the horde
	if (PendingBosses.Num() > 0 && HordeToSpawn <= HordeTotal / 2)
	{
		const EDHZombieType BossType = PendingBosses[0];
		const FVector Entry = HordeEntryPoints[FMath::RandRange(0, HordeEntryPoints.Num() - 1)];
		FVector Loc;
		if (FindGround(Entry, Loc) && SpawnZombie(Loc + FVector(0.f, 0.f, 120.f), true, BossType))
		{
			PendingBosses.RemoveAt(0);
			if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
			{
				if (BossType == EDHZombieType::Matriarch)
				{
					GS->MulticastBanner(TEXT("THE MATRIARCH"), TEXT("She spits acid from afar and calls her children. Get close and finish her."), FLinearColor(0.75f, 0.25f, 1.f));
				}
				else
				{
					GS->MulticastBanner(TEXT("THE BEHEMOTH"), TEXT("A giant infected leads the horde. Keep your distance, it charges."), FLinearColor(1.f, 0.1f, 0.05f));
				}
			}
		}
	}
	if (HordeToSpawn <= 0)
	{
		return;
	}
	// trickle-spawn so there's no hitch, ~12 per second
	SpawnAccumulator += DeltaSeconds * 12.f;
	while (SpawnAccumulator >= 1.f && HordeToSpawn > 0 && Zombies.Num() < MaxAlive)
	{
		SpawnAccumulator -= 1.f;
		const FVector Entry = HordeEntryPoints[FMath::RandRange(0, HordeEntryPoints.Num() - 1)];
		const FVector Jitter(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0.f);
		FVector Loc;
		if (FindGround(Entry + Jitter, Loc) && SpawnZombie(Loc, true, PickType(CurrentNight(), true, HordeEvent)))
		{
			HordeToSpawn--;
		}
	}
	SpawnAccumulator = FMath::Min(SpawnAccumulator, 5.f);
}

void ADHHordeDirector::TickAmbient()
{
	TArray<ADHCharacter*> Players;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Players.Add(*It);
	}

	// despawn roamers that are far from everyone
	TArray<TWeakObjectPtr<ADHZombie>> Copy = Zombies;
	for (const TWeakObjectPtr<ADHZombie>& W : Copy)
	{
		ADHZombie* Z = W.Get();
		if (!Z || Z->IsHorde()) continue;
		float Closest = 1e9f;
		for (ADHCharacter* P : Players)
		{
			Closest = FMath::Min(Closest, FVector::Dist(P->GetActorLocation(), Z->GetActorLocation()));
		}
		if (Closest > 12000.f)
		{
			UnregisterZombie(Z);
			Z->Destroy();
		}
	}

	const int32 PerPlayer = AmbientPerPlayer + FMath::Clamp(CurrentNight() - 1, 0, 6);
	const int32 Budget = FMath::Min(MaxAlive / 2, PerPlayer * Players.Num());
	int32 ToSpawn = Budget - Zombies.Num();
	// a player who just (re)spawned gets a moment to look around before roamers turn up nearby
	const float Now = GetWorld()->GetTimeSeconds();
	auto IsFresh = [Now](const ADHCharacter* C) { return Now - C->CreationTime < 20.f; };
	for (int32 Attempt = 0; Attempt < 12 && ToSpawn > 0 && Players.Num() > 0; ++Attempt)
	{
		ADHCharacter* P = Players[FMath::RandRange(0, Players.Num() - 1)];
		if (IsFresh(P))
		{
			continue;
		}
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(3000.f, 6000.f);
		const FVector XY = P->GetActorLocation() + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		// don't spawn in sight of anyone too close
		bool bTooClose = false;
		for (ADHCharacter* Other : Players)
		{
			if (FVector::Dist2D(Other->GetActorLocation(), XY) < (IsFresh(Other) ? 6000.f : 2500.f)) bTooClose = true;
		}
		FVector Loc;
		if (bTooClose || !FindGround(XY, Loc))
		{
			continue;
		}
		// roamers walk in small groups of one to three
		const int32 Group = FMath::Min(ToSpawn, FMath::RandRange(1, 3));
		for (int32 g = 0; g < Group; ++g)
		{
			FVector At = Loc;
			if (g > 0 && !FindGround(XY + FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 0.f), At))
			{
				continue;
			}
			if (SpawnZombie(At, false, PickType(CurrentNight(), false)))
			{
				ToSpawn--;
			}
		}
	}
}
