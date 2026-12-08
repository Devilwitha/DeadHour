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
	MaxAlive = 45;
	HordeBase = 25;
	HordePerDay = 15;
	HordeCap = 150;
	AmbientPerPlayer = 3;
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

ADHZombie* ADHHordeDirector::SpawnZombie(const FVector& Location, bool bHorde)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	const FRotator Rot(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
	ADHZombie* Z = GetWorld()->SpawnActor<ADHZombie>(ADHZombie::StaticClass(), Location, Rot, P);
	if (!Z)
	{
		return nullptr;
	}

	EDHZombieType Type = EDHZombieType::Shambler;
	const float R = FMath::FRand();
	if (bHorde)
	{
		// Freaker-style horde: mostly runners, a few brutes
		Type = R < 0.07f ? EDHZombieType::Brute : (R < 0.75f ? EDHZombieType::Runner : EDHZombieType::Shambler);
	}
	else
	{
		Type = R < 0.15f ? EDHZombieType::Runner : EDHZombieType::Shambler;
	}
	Z->Init(Type, bHorde);
	RegisterZombie(Z);
	return Z;
}

void ADHHordeDirector::BeginHorde(int32 Day)
{
	bHordeActive = true;
	HordeToSpawn = FMath::Min(HordeBase + HordePerDay * FMath::Max(0, Day - 1), HordeCap);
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
	if (HordeToSpawn <= 0 || HordeEntryPoints.Num() == 0)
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
		if (FindGround(Entry + Jitter, Loc) && SpawnZombie(Loc, true))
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

	const int32 Budget = FMath::Min(MaxAlive / 2, AmbientPerPlayer * Players.Num());
	int32 ToSpawn = Budget - Zombies.Num();
	for (int32 Attempt = 0; Attempt < 8 && ToSpawn > 0 && Players.Num() > 0; ++Attempt)
	{
		ADHCharacter* P = Players[FMath::RandRange(0, Players.Num() - 1)];
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(3000.f, 6000.f);
		const FVector XY = P->GetActorLocation() + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		// don't spawn in sight of anyone too close
		bool bTooClose = false;
		for (ADHCharacter* Other : Players)
		{
			if (FVector::Dist2D(Other->GetActorLocation(), XY) < 2500.f) bTooClose = true;
		}
		FVector Loc;
		if (!bTooClose && FindGround(XY, Loc) && SpawnZombie(Loc, false))
		{
			ToSpawn--;
		}
	}
}
