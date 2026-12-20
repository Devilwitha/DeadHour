#include "DHHordeDirector.h"

#include "DHCharacter.h"
#include "DHGameState.h"
#include "DHZombie.h"
#include "DHNPC.h"
#include "DHArena.h"
#include "DHCityGenerator.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"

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
	LootersPerCamp = 2;
	HordeBase = 32;
	HordePerDay = 18;
	HordeCap = 180;
	AmbientPerPlayer = 9;   // with 6 a phone player could loot for minutes without meeting one; the night horde runs 60 at once
	WaveMaxAlive = 20;
	CampaignMaxAlive = 26;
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

void ADHHordeDirector::RegisterNPC(ADHNPC* NPC)
{
	NPCs.AddUnique(NPC);
}

ADHNPC* ADHHordeDirector::SpawnNPC(const FVector& Location, EDHNPCKind Kind)
{
	UClass* Class = Kind == EDHNPCKind::Bandit ? ADHBandit::StaticClass() : Kind == EDHNPCKind::Looter ? ADHLooter::StaticClass() : ADHDeer::StaticClass();
	const FTransform At(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location);
	ADHNPC* NPC = GetWorld()->SpawnActorDeferred<ADHNPC>(Class, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (!NPC)
	{
		return nullptr;
	}
	NPC->Kind = Kind;
	NPC->FinishSpawning(At);
	return NPC;
}

void ADHHordeDirector::SpawnBandits(const FVector& Location, int32 Count, const FVector& Goal)
{
	for (int32 i = 0; i < Count; ++i)
	{
		FVector At = Location;
		if (i > 0 && !FindGround(Location + FVector(FMath::FRandRange(-300.f, 300.f), FMath::FRandRange(-300.f, 300.f), 0.f), At))
		{
			continue;
		}
		if (ADHBandit* B = Cast<ADHBandit>(SpawnNPC(At, EDHNPCKind::Bandit)))
		{
			B->PatrolGoal = Goal + FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), 0.f);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("DHTest npc: %d bandits at %s heading for %s"), Count, *Location.ToString(), *Goal.ToString());
}

void ADHHordeDirector::SetCamps(const TArray<FTransform>& InCamps)
{
	Camps = InCamps;
	CampFilledDay.Init(0, Camps.Num());
}

ADHLooter* ADHHordeDirector::SpawnLooter(int32 CampIndex, const FVector& Location)
{
	if (!Camps.IsValidIndex(CampIndex))
	{
		return nullptr;
	}
	const FTransform At(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location);
	ADHLooter* L = GetWorld()->SpawnActorDeferred<ADHLooter>(ADHLooter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
	if (L)
	{
		L->Camp = Camps[CampIndex].GetLocation();
		L->CampIndex = CampIndex;
		L->FinishSpawning(At);
	}
	return L;
}

bool ADHHordeDirector::FindNPCSpot(const TArray<ADHCharacter*>& Players, float MinDist, float MaxDist, FVector& Out) const
{
	if (Players.Num() == 0)
	{
		return false;
	}
	for (int32 Attempt = 0; Attempt < 10; ++Attempt)
	{
		const ADHCharacter* P = Players[FMath::RandRange(0, Players.Num() - 1)];
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Dist = FMath::FRandRange(MinDist, MaxDist);
		const FVector XY = P->GetActorLocation() + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		if (FMath::Abs(XY.X) > CityHalfExtent || FMath::Abs(XY.Y) > CityHalfExtent)
		{
			continue;
		}
		bool bTooClose = false;
		for (const ADHCharacter* Other : Players)
		{
			bTooClose |= FVector::Dist2D(Other->GetActorLocation(), XY) < MinDist * 0.8f;
		}
		if (!bTooClose && FindGround(XY, Out))
		{
			return true;
		}
	}
	return false;
}

void ADHHordeDirector::TickNPCs()
{
	NPCs.RemoveAll([](const TWeakObjectPtr<ADHNPC>& W) { return !W.IsValid() || W->bDead; });
	TArray<ADHCharacter*> Players;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Players.Add(*It);
	}
	if (Players.Num() == 0)
	{
		return;
	}
	// gone far from everyone: let them go (looters stay, they live out here)
	int32 Deer = 0, Bandits = 0;
	TArray<int32, TInlineAllocator<4>> Looters;
	Looters.Init(0, Camps.Num());
	for (const TWeakObjectPtr<ADHNPC>& W : TArray<TWeakObjectPtr<ADHNPC>>(NPCs))
	{
		ADHNPC* N = W.Get();
		if (const ADHLooter* L = Cast<ADHLooter>(N))
		{
			if (Looters.IsValidIndex(L->CampIndex))
			{
				++Looters[L->CampIndex];
			}
			continue;
		}
		float Closest = 1e9f;
		for (const ADHCharacter* P : Players)
		{
			Closest = FMath::Min(Closest, FVector::Dist(P->GetActorLocation(), N->GetActorLocation()));
		}
		if (Closest > 16000.f)
		{
			NPCs.Remove(W);
			N->Destroy();
			continue;
		}
		(N->Kind == EDHNPCKind::Bandit ? Bandits : Deer)++;
	}
	// wildlife keeps away from the horde
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const bool bDaylight = !GS || GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dawn;
	const int32 WantDeer = bHordeActive ? 0 : FMath::Min(MaxDeer, 4 + Players.Num() * 2);
	if (Deer < WantDeer)
	{
		FVector At;
		if (FindNPCSpot(Players, 4500.f, 9000.f, At))
		{
			// a small herd, now and then led by a stag
			const int32 Herd = FMath::Min(WantDeer - Deer, FMath::RandRange(1, 3));
			for (int32 i = 0; i < Herd; ++i)
			{
				FVector Spot = At;
				if (i == 0 || FindGround(At + FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), 0.f), Spot))
				{
					SpawnNPC(Spot, i == 0 && FMath::FRand() < 0.3f ? EDHNPCKind::Stag : EDHNPCKind::Deer);
				}
			}
		}
	}
	// every morning the camps are full again (the dead are replaced), while nobody is there to see them turn up
	const int32 Day = CurrentNight();
	for (int32 c = 0; c < Camps.Num(); ++c)
	{
		if (CampFilledDay[c] >= Day)
		{
			continue;
		}
		if (Looters[c] >= LootersPerCamp)
		{
			CampFilledDay[c] = Day; // full: the ones killed today stay dead until tomorrow
			continue;
		}
		const FVector Fire = Camps[c].GetLocation();
		bool bWatched = false;
		for (const ADHCharacter* P : Players)
		{
			bWatched |= FVector::Dist2D(P->GetActorLocation(), Fire) < 3500.f;
		}
		if (bWatched)
		{
			continue;
		}
		for (int32 i = Looters[c]; i < LootersPerCamp; ++i)
		{
			const float A = FMath::FRandRange(0.f, 2.f * PI);
			FVector Spot;
			if (FindGround(Fire + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * FMath::FRandRange(300.f, 500.f), Spot))
			{
				SpawnLooter(c, Spot);
			}
		}
		CampFilledDay[c] = Day;
		UE_LOG(LogTemp, Log, TEXT("DHTest npc: camp %d topped up to %d looters"), c, LootersPerCamp);
	}

	// bandits hunt by day, from the second day on: a group sets out toward someone
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDaylight && !bHordeActive && CurrentNight() >= DaysBeforeBandits && Now >= NextBanditGroup && Bandits < MaxBanditGroups * 3)
	{
		FVector At;
		if (FindNPCSpot(Players, 7000.f, 11000.f, At))
		{
			const ADHCharacter* Prey = Players[FMath::RandRange(0, Players.Num() - 1)];
			SpawnBandits(At, FMath::RandRange(2, 3) + (CurrentNight() >= 5 ? 1 : 0), Prey->GetActorLocation());
			NextBanditGroup = Now + FMath::FRandRange(90.f, 160.f);
		}
	}
}

void ADHHordeDirector::RegisterZombie(ADHZombie* Z)
{
	Zombies.AddUnique(Z);
}

void ADHHordeDirector::UnregisterZombie(ADHZombie* Z)
{
	LastWaveDeath = GetWorld()->GetTimeSeconds();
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
	else if (bHorde && Event == EDHNightEvent::Siege)
	{
		// the heavy ones, and bloaters to blow the walls open
		Weights[(int32)EDHZombieType::Brute] = 30.f;
		Weights[(int32)EDHZombieType::Armored] = 25.f;
		Weights[(int32)EDHZombieType::Shambler] = 28.f;
		Weights[(int32)EDHZombieType::Runner] = 12.f;
		Weights[(int32)EDHZombieType::Bloater] = 5.f;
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
		if (FindGround(Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f), Loc))
		{
			if (ADHZombie* Z = SpawnZombie(Loc, false, PickType(CurrentNight() + 2, false)))
			{
				Z->MakeGuard();
				--Count;
			}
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

TArray<float> ADHHordeDirector::RollHordeYaws(int32 Day)
{
	TArray<float> Yaws;
	const int32 Streams = FMath::Clamp(1 + Day / 2, 1, 3);
	const float StartYaw = FMath::FRandRange(0.f, 360.f);
	for (int32 i = 0; i < Streams; ++i)
	{
		Yaws.Add(FRotator::ClampAxis(StartYaw + i * (360.f / Streams)));
	}
	return Yaws;
}

void ADHHordeDirector::BeginHorde(int32 Day, EDHNightEvent InEvent, const TArray<float>& Yaws)
{
	bHordeActive = true;
	HordeEvent = InEvent;
	float Size = HordeBase + HordePerDay * FMath::Max(0, Day - 1);
	if (HordeEvent == EDHNightEvent::BloodMoon) Size *= 1.5f;
	if (HordeEvent == EDHNightEvent::Swarm)     Size *= 1.8f;
	if (HordeEvent == EDHNightEvent::Siege)     Size *= 0.85f; // fewer, but each one is a lot of work
	const float Count = ADHGameState::DifficultyOf(this).Count;
	Size *= Count;
	HordeToSpawn = FMath::Min(FMath::RoundToInt(Size), FMath::RoundToInt(HordeCap * FMath::Max(1.f, Count)));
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

	// The horde enters from 1-3 sides of the city (the ones announced at dusk) and flows through the streets
	HordeEntryPoints.Reset();
	for (const float Yaw : Yaws.Num() > 0 ? Yaws : RollHordeYaws(Day))
	{
		HordeEntryPoints.Add(ADHGameState::HordeEntryPoint(this, Yaw));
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
	// rain drowns out a part of every noise
	if (const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		Radius *= 1.f - 0.3f * GS->Rain;
	}
	for (const TWeakObjectPtr<ADHNPC>& W : NPCs)
	{
		if (ADHNPC* N = W.Get())
		{
			if (FVector::DistSquared(N->GetActorLocation(), Location) < Radius * Radius * 1.5f)
			{
				N->HearNoise(Location);
			}
		}
	}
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

	if (IsCampaign())
	{
		TickCampaign(DeltaSeconds);
		if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
		{
			GS->ZombiesAlive = Zombies.Num();
		}
		return;
	}

	if (IsArena())
	{
		TickWave(DeltaSeconds);
		if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
		{
			GS->ZombiesAlive = Zombies.Num();
			GS->WaveLeft = bWaveActive ? WaveRemaining() : 0;
		}
		return;
	}

	NPCTimer -= DeltaSeconds;
	if (NPCTimer <= 0.f)
	{
		NPCTimer = 4.f;
		TickNPCs();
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

	const int32 PerPlayer = FMath::RoundToInt((AmbientPerPlayer + FMath::Clamp(CurrentNight() - 1, 0, 6)) * ADHGameState::DifficultyOf(this).Count);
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

// ---------------- Last Stand ----------------

void ADHHordeDirector::BeginArena(ADHCityGenerator* InCity, const TArray<ADHArenaBreach*>& InBreaches)
{
	ArenaCity = InCity;
	ArenaBreaches.Reset();
	for (ADHArenaBreach* B : InBreaches)
	{
		ArenaBreaches.Add(B);
	}
	// a doorway without a price is open from the start
	GateOpen.Reset();
	if (InCity)
	{
		for (const ADHCityGenerator::FArenaGate& G : InCity->GetArena().Gates)
		{
			GateOpen.Add(G.Price <= 0);
		}
	}
	// nothing roams the city in Last Stand
	for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
	{
		if (W.IsValid()) W->Destroy();
	}
	Zombies.Reset();
}

void ADHHordeDirector::OpenGate(int32 Index)
{
	if (GateOpen.IsValidIndex(Index))
	{
		GateOpen[Index] = true;
	}
}

bool ADHHordeDirector::IsZoneOpen(int32 Zone) const
{
	const ADHCityGenerator* City = ArenaCity.Get();
	if (!City || Zone < 0 || Zone >= City->GetArena().NumZones)
	{
		return false;
	}
	// the start yard, and every yard an opened gate leads to from there
	const TArray<ADHCityGenerator::FArenaGate>& Gates = City->GetArena().Gates;
	uint32 Open = 1u;
	for (bool bGrew = true; bGrew; )
	{
		bGrew = false;
		for (int32 i = 0; i < Gates.Num(); ++i)
		{
			if (!GateOpen.IsValidIndex(i) || !GateOpen[i]) continue;
			const uint32 Both = (1u << Gates[i].ZoneA) | (1u << Gates[i].ZoneB);
			if ((Open & Both) != 0 && (Open & Both) != Both)
			{
				Open |= Both;
				bGrew = true;
			}
		}
	}
	return (Open & (1u << Zone)) != 0;
}

FVector ADHHordeDirector::ArenaWaypoint(const FVector& From, const FVector& To, int32& InOutBreach) const
{
	const ADHCityGenerator* City = ArenaCity.Get();
	if (!City)
	{
		return To;
	}
	const ADHCityGenerator::FArenaLayout& L = City->GetArena();
	const int32 ZTo = L.ZoneOf(To);
	const int32 ZFrom = L.ZoneOf(From);
	if (ZTo < 0 || ZFrom == ZTo)
	{
		InOutBreach = -1;
		return To;
	}
	// through a doorway at C facing N (the way we go): line up in front of it when off to the side, then straight through
	auto Through = [&From](const FVector& C, const FVector& N)
	{
		const FVector D = From - C;
		const float Along = D.X * N.X + D.Y * N.Y;
		const float Side = FMath::Abs(D.X * -N.Y + D.Y * N.X);
		if (Along < -60.f && Side > 120.f)
		{
			return C - N * 170.f;
		}
		return C + N * 260.f;
	};
	if (ZFrom < 0)
	{
		// outside: in through a breach of a yard the survivors can reach (keep the one picked, unless its yard is shut)
		if (!L.Breaches.IsValidIndex(InOutBreach) || !IsZoneOpen(L.Breaches[InOutBreach].Zone))
		{
			InOutBreach = -1;
			float Best = 1e12f;
			for (int32 i = 0; i < L.Breaches.Num(); ++i)
			{
				if (!IsZoneOpen(L.Breaches[i].Zone)) continue;
				const float Score = FVector::Dist2D(From, L.Breaches[i].Center) + 0.35f * FVector::Dist2D(L.Breaches[i].Center, To);
				if (Score < Best)
				{
					Best = Score;
					InOutBreach = i;
				}
			}
		}
		return L.Breaches.IsValidIndex(InOutBreach) ? Through(L.Breaches[InOutBreach].Center, L.Breaches[InOutBreach].Inward) : To;
	}
	InOutBreach = -1;
	// inside: the first gate on the shortest way through open gates (a handful of yards: a breadth-first search is tiny)
	constexpr int32 MaxZ = ADHCityGenerator::MaxArenaZones;
	if (ZFrom >= MaxZ || ZTo >= MaxZ)
	{
		return To;
	}
	int32 Came[MaxZ];   // gate used to reach each yard
	bool bSeen[MaxZ];
	int32 Queue[MaxZ];
	for (int32 i = 0; i < MaxZ; ++i)
	{
		Came[i] = -1;
		bSeen[i] = false;
		Queue[i] = 0;
	}
	int32 Head = 0, Tail = 0;
	Queue[Tail++] = ZFrom;
	bSeen[ZFrom] = true;
	while (Head < Tail)
	{
		const int32 Z = Queue[Head++];
		for (int32 i = 0; i < L.Gates.Num(); ++i)
		{
			if (!GateOpen.IsValidIndex(i) || !GateOpen[i]) continue;
			const ADHCityGenerator::FArenaGate& G = L.Gates[i];
			const int32 Next = G.ZoneA == Z ? G.ZoneB : G.ZoneB == Z ? G.ZoneA : -1;
			if (Next >= 0 && Next < MaxZ && !bSeen[Next] && Tail < MaxZ)
			{
				bSeen[Next] = true;
				Came[Next] = i;
				Queue[Tail++] = Next;
			}
		}
	}
	if (!bSeen[ZTo])
	{
		return To;
	}
	// walk back from the goal to the gate that leaves our yard
	int32 Z = ZTo;
	for (int32 Steps = 0; Steps < MaxZ && Came[Z] >= 0; ++Steps)
	{
		const ADHCityGenerator::FArenaGate& G = L.Gates[Came[Z]];
		const int32 Prev = G.ZoneA == Z ? G.ZoneB : G.ZoneA;
		if (Prev == ZFrom)
		{
			return Through(G.Center, G.ZoneA == ZFrom ? G.Normal : -G.Normal);
		}
		Z = Prev;
	}
	return To;
}

int32 ADHHordeDirector::StartWave(int32 Wave, int32 Players, float CountScale)
{
	WaveNumber = FMath::Max(1, Wave);
	WavePlayers = FMath::Max(1, Players);
	bWaveActive = true;
	// every fifth wave the fast ones come alone, fewer of them
	bRushWave = WaveNumber % 5 == 0;
	const float W = (float)WaveNumber;
	float Count = (5.f + 2.5f * W + 0.15f * W * W) * (1.f + 0.6f * FMath::Max(0, Players - 1)) * CountScale;
	if (bRushWave)
	{
		Count *= 0.7f;
	}
	WaveToSpawn = FMath::Max(4, FMath::RoundToInt(Count));
	// every tenth wave brings a pack of brutes too (the bosses would not fit through the breaches)
	WaveBrutes = WaveNumber % 10 == 0 ? 2 + WaveNumber / 10 + Players : 0;
	WaveToSpawn += WaveBrutes;
	WaveTotal = WaveToSpawn;
	SpawnAccumulator = 0.f;
	LastWaveDeath = GetWorld()->GetTimeSeconds();
	Watch.Reset();
	return WaveToSpawn;
}

EDHZombieType ADHHordeDirector::PickWaveType(float& OutSpeed) const
{
	const int32 W = WaveNumber;
	// the plain infected walk in the first waves; joggers join from wave 3, runners from wave 6. A runner here
	// (3.5-4.1 m/s) stays slower than a survivor walking (4.3 m/s): there is always a way out
	auto Walk = []() { return FMath::FRandRange(105.f, 145.f); };
	auto Jog  = []() { return FMath::FRandRange(200.f, 250.f); };
	auto Run  = []() { return FMath::FRandRange(350.f, 410.f); };
	if (bRushWave)
	{
		// every fifth wave the fast ones come alone: half of them run in wave 5, all of them from wave 15;
		// leapers join from wave 10
		if (W >= 10 && FMath::FRand() < 0.22f)
		{
			OutSpeed = Run();
			return EDHZombieType::Leaper;
		}
		const bool bRun = FMath::FRand() < FMath::Min(0.25f + 0.05f * W, 1.f);
		OutSpeed = bRun ? Run() : Jog();
		return bRun ? EDHZombieType::Runner : EDHZombieType::Shambler;
	}
	// the specials join one by one, later than at night
	float Weights[(int32)EDHZombieType::MAX] = {};
	Weights[(int32)EDHZombieType::Shambler] = 100.f;
	if (W >= 5)  Weights[(int32)EDHZombieType::Bloater] = 5.f;
	if (W >= 7)  Weights[(int32)EDHZombieType::Armored] = 3.f + W * 0.5f;
	if (W >= 8)  Weights[(int32)EDHZombieType::Spitter] = 4.f;
	if (W >= 9)  Weights[(int32)EDHZombieType::Screamer] = 2.5f;
	if (W >= 10) Weights[(int32)EDHZombieType::Leaper] = 4.f + (W - 10) * 0.4f;
	if (W >= 12) Weights[(int32)EDHZombieType::Brute] = 2.f + (W - 12) * 0.6f;
	float Total = 0.f;
	for (float X : Weights) Total += X;
	float R = FMath::FRandRange(0.f, Total);
	EDHZombieType Picked = EDHZombieType::Shambler;
	for (int32 i = 0; i < (int32)EDHZombieType::MAX; ++i)
	{
		R -= Weights[i];
		if (R <= 0.f && Weights[i] > 0.f)
		{
			Picked = (EDHZombieType)i;
			break;
		}
	}
	OutSpeed = 0.f;
	if (Picked == EDHZombieType::Shambler)
	{
		const float RunShare = FMath::Clamp((W - 5) * 0.08f, 0.f, 0.8f);
		const float JogShare = FMath::Min(FMath::Max(0, W - 2) * 0.2f, 0.85f) * (1.f - RunShare);
		const float Roll = FMath::FRand();
		if (Roll < RunShare)
		{
			OutSpeed = Run();
			return EDHZombieType::Runner;   // the lean ones are the ones that run
		}
		OutSpeed = Roll < RunShare + JogShare ? Jog() : Walk();
	}
	else if (Picked == EDHZombieType::Leaper || Picked == EDHZombieType::Screamer)
	{
		const FDHZombieDef& Def = DHData::GetZombie(Picked);
		OutSpeed = 0.8f * FMath::FRandRange(Def.SpeedMin, Def.SpeedMax);
	}
	return Picked;
}

bool ADHHordeDirector::SpawnAtBreach(EDHZombieType Type, float Speed)
{
	const ADHCityGenerator* City = ArenaCity.Get();
	if (!City)
	{
		return false;
	}
	TArray<FVector> Players;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Players.Add(It->GetActorLocation());
	}
	if (Players.Num() == 0)
	{
		return false;
	}
	// a breach of a reachable yard, the closer to a survivor the likelier
	const TArray<ADHCityGenerator::FArenaBreach>& Breaches = City->GetArena().Breaches;
	TArray<float> Weight;
	float Total = 0.f;
	for (const ADHCityGenerator::FArenaBreach& B : Breaches)
	{
		float Near = 1e9f;
		for (const FVector& P : Players) Near = FMath::Min(Near, FVector::Dist2D(P, B.Center));
		const float Wt = IsZoneOpen(B.Zone) ? 1.f / FMath::Square(1.f + Near / 1500.f) : 0.f;
		Weight.Add(Wt);
		Total += Wt;
	}
	if (Total <= 0.f)
	{
		return false;
	}
	float R = FMath::FRandRange(0.f, Total);
	int32 Pick = -1;
	for (int32 i = 0; i < Weight.Num(); ++i)
	{
		if (Weight[i] <= 0.f) continue;
		Pick = i;
		R -= Weight[i];
		if (R <= 0.f) break;
	}
	if (Pick < 0)
	{
		return false;
	}
	const ADHCityGenerator::FArenaBreach& B = Breaches[Pick];
	const FVector Side(-B.Inward.Y, B.Inward.X, 0.f);
	for (int32 Attempt = 0; Attempt < 3; ++Attempt)
	{
		const FVector XY = B.Center - B.Inward * FMath::FRandRange(300.f, 550.f) + Side * FMath::FRandRange(-300.f, 300.f);
		FVector Loc;
		if (!FindGround(XY, Loc))
		{
			continue;
		}
		if (ADHZombie* Z = SpawnZombie(Loc, true, Type))
		{
			// they head for this hole (they pass the holes' Blockers: ADHArenaBreach::LetThrough)
			Z->ArenaBreach = Pick;
			if (Speed > 0.f)
			{
				Z->SetMoveSpeed(Speed);
			}
			return true;
		}
	}
	return false;
}

void ADHHordeDirector::TickWave(float DeltaSeconds)
{
	if (!bWaveActive)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// one at a time: every 2 s in the first wave, a little sooner every wave (and with more survivors), never
	// more than WaveMaxAlive at once
	if (WaveToSpawn > 0)
	{
		const float Interval = FMath::Max(2.f * FMath::Pow(0.95f, (float)(WaveNumber - 1)), 0.35f) / (1.f + 0.25f * (WavePlayers - 1));
		SpawnAccumulator += DeltaSeconds / Interval;
		while (SpawnAccumulator >= 1.f && WaveToSpawn > 0 && Zombies.Num() < WaveMaxAlive)
		{
			SpawnAccumulator -= 1.f;
			// the brutes come with the second half
			const bool bBrute = WaveBrutes > 0 && WaveToSpawn <= WaveTotal / 2 + WaveBrutes;
			float Speed = 0.f;
			const EDHZombieType Type = bBrute ? EDHZombieType::Brute : PickWaveType(Speed);
			if (!SpawnAtBreach(Type, Speed))
			{
				break;
			}
			--WaveToSpawn;
			if (bBrute) --WaveBrutes;
		}
		SpawnAccumulator = FMath::Min(SpawnAccumulator, 3.f);
	}

	// stuck ones (wedged behind a car, lost outside) climb in again somewhere else: every 5 s check who has not
	// moved for 20 s; and when the last few of a wave dawdle for 40 s, all of them come round again
	WatchTimer -= DeltaSeconds;
	if (WatchTimer > 0.f)
	{
		return;
	}
	WatchTimer = 5.f;
	TArray<FVector> Players;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Players.Add(It->GetActorLocation());
	}
	const bool bStall = WaveToSpawn <= 0 && Zombies.Num() <= 4 && Now - LastWaveDeath > 40.f;
	TArray<ADHZombie*> Redo;
	TMap<TObjectKey<ADHZombie>, TPair<FVector, float>> NewWatch;
	for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
	{
		ADHZombie* Z = W.Get();
		if (!Z || Z->bDead) continue;
		const FVector P = Z->GetActorLocation();
		const TPair<FVector, float>* Old = Watch.Find(Z);
		TPair<FVector, float> Entry(P, Now);
		if (Old && FVector::DistSquared2D(Old->Key, P) < FMath::Square(150.f))
		{
			Entry = *Old; // still where it was
		}
		NewWatch.Add(Z, Entry);
		float Near = 1e9f;
		for (const FVector& Pl : Players) Near = FMath::Min(Near, FVector::Dist2D(Pl, P));
		if ((Now - Entry.Value > 20.f && Near > 900.f) || (bStall && Near > 1200.f) || P.Z < -1000.f)
		{
			Redo.Add(Z);
		}
	}
	Watch = MoveTemp(NewWatch);
	for (ADHZombie* Z : Redo)
	{
		const EDHZombieType Type = Z->Type;
		const float Speed = Z->GetMoveSpeed();
		Zombies.Remove(Z);
		Z->Destroy();
		if (!SpawnAtBreach(Type, Speed))
		{
			++WaveToSpawn;
		}
	}
	if (Redo.Num() > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("Waves: %d stuck infected climb in again%s"), Redo.Num(), bStall ? TEXT(" (wave tail)") : TEXT(""));
		if (bStall)
		{
			LastWaveDeath = Now;
		}
	}
}

// ---------------- Campaign ----------------

namespace
{
	bool IsBigOne(EDHZombieType T)
	{
		return T == EDHZombieType::Brute || T == EDHZombieType::Boss || T == EDHZombieType::Matriarch;
	}

	bool IsCommon(EDHZombieType T)
	{
		return T == EDHZombieType::Shambler || T == EDHZombieType::Runner;
	}

	/** Wanderers walk, a mob runs more often than not. */
	EDHZombieType CommonType(bool bMob)
	{
		return FMath::FRand() < (bMob ? 0.55f : 0.25f) ? EDHZombieType::Runner : EDHZombieType::Shambler;
	}
}

void ADHHordeDirector::BeginCampaign(ADHCityGenerator* InCity)
{
	CampaignCity = InCity;
	bCampaignGo = false;
	bCrescendo = false;
	bFinale = false;
	bCampaignStopped = false;
	bTankSent = false;
	CommonTimer = 0.f;
	MobTimer = FMath::FRandRange(70.f, 100.f);
	SpecialTimer = FMath::FRandRange(20.f, 30.f);
	MobLeft = 0;
	FinaleTanks = 0;
	for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
	{
		if (W.IsValid()) W->Destroy();
	}
	Zombies.Reset();
	// the finale's crossing: the infected come down every street but the one the survivors came along
	FinaleEntries.Reset();
	if (InCity && InCity->GetCampaign().bFinale && InCity->GetCampaign().Route.Num() >= 2)
	{
		const ADHCityGenerator::FCampaignLayout& L = InCity->GetCampaign();
		const FVector C = L.FinaleCenter;
		const FVector Back = (L.Route[L.Route.Num() - 2] - C).GetSafeNormal2D();
		for (const FVector& Dir : { FVector(1.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(0.f, -1.f, 0.f) })
		{
			if (FVector::DotProduct(Dir, Back) < 0.7f)
			{
				FinaleEntries.Add(C + Dir * 3200.f);
			}
		}
	}
}

void ADHHordeDirector::SurvivorSpan(float& OutLead, float& OutRear) const
{
	OutLead = -1.f;
	OutRear = -1.f;
	const ADHCityGenerator* City = CampaignCity.Get();
	if (!City)
	{
		return;
	}
	const ADHCityGenerator::FCampaignLayout& L = City->GetCampaign();
	float Rear = 1e9f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		float Off = 0.f;
		const float S = L.Project(It->GetActorLocation(), nullptr, &Off);
		if (Off > 3000.f) continue;
		OutLead = FMath::Max(OutLead, S);
		Rear = FMath::Min(Rear, S);
	}
	OutRear = OutLead >= 0.f ? Rear : -1.f;
}

ADHZombie* ADHHordeDirector::SpawnOnRoute(float S, EDHZombieType Type, bool bHorde, float Spread)
{
	const ADHCityGenerator* City = CampaignCity.Get();
	if (!City)
	{
		return nullptr;
	}
	const ADHCityGenerator::FCampaignLayout& L = City->GetCampaign();
	if (L.Route.Num() < 2)
	{
		return nullptr;
	}
	S = FMath::Clamp(S, 300.f, FMath::Max(300.f, L.Length - 500.f));
	const FVector P = L.PointAt(S);
	const FVector D = L.DirAt(S);
	const FVector Perp(-D.Y, D.X, 0.f);
	TArray<const ADHCharacter*> Living;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Living.Add(*It);
	}
	const FBox Start = L.StartBox.ExpandBy(FVector(200.f, 200.f, 0.f));
	const FBox End = L.EndBox.ExpandBy(FVector(200.f, 200.f, 0.f));
	for (int32 Attempt = 0; Attempt < 3; ++Attempt)
	{
		const FVector XY = P + Perp * FMath::FRandRange(-Spread, Spread) + D * FMath::FRandRange(-250.f, 250.f);
		if (Start.IsInsideXY(XY) || (!L.bFinale && End.IsInsideXY(XY)))
		{
			continue;
		}
		FVector Loc;
		if (!FindGround(XY, Loc))
		{
			continue;
		}
		// out of sight: nobody closer than 18 m, nobody who sees the spot from closer than 35 m
		bool bSeen = false;
		for (const ADHCharacter* C : Living)
		{
			const float Dist = FVector::Dist(C->GetActorLocation(), Loc);
			if (Dist < 1800.f)
			{
				bSeen = true;
				break;
			}
			if (Dist < 3500.f)
			{
				FHitResult Hit;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(DHCampaignSpawn), false, C);
				if (!GetWorld()->LineTraceSingleByChannel(Hit, C->GetActorLocation() + FVector(0.f, 0.f, 60.f), Loc + FVector(0.f, 0.f, 40.f), ECC_Visibility, Q))
				{
					bSeen = true;
					break;
				}
			}
		}
		if (bSeen)
		{
			continue;
		}
		if (ADHZombie* Z = SpawnZombie(Loc, bHorde, Type))
		{
			return Z;
		}
	}
	return nullptr;
}

void ADHHordeDirector::CampaignGo()
{
	if (bCampaignGo || !CampaignCity.IsValid())
	{
		return;
	}
	bCampaignGo = true;
	// the first stretch is not empty: wanderers spread over the next 25 to 90 m
	float Lead = 0.f, Rear = 0.f;
	SurvivorSpan(Lead, Rear);
	const int32 Want = FMath::RoundToInt((CampaignMaxAlive * 0.4f) * ADHGameState::DifficultyOf(this).Count);
	for (int32 n = 0; n < Want; )
	{
		const float S = FMath::Max(Lead, 0.f) + FMath::FRandRange(2500.f, 9000.f);
		const int32 Group = FMath::RandRange(1, 3);
		for (int32 g = 0; g < Group; ++g, ++n)
		{
			SpawnOnRoute(S + g * 80.f, CommonType(false), false, 550.f);
		}
	}
	CommonTimer = 4.f;
	UE_LOG(LogTemp, Log, TEXT("Campaign: the director starts (%d infected about)"), Zombies.Num());
}

void ADHHordeDirector::StartCrescendo()
{
	bCrescendo = true;
	StreamTimer = 0.f;
	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		GS->MulticastHordeStart();
	}
}

void ADHHordeDirector::EndCrescendo()
{
	bCrescendo = false;
	MobTimer = FMath::FRandRange(60.f, 100.f);
}

void ADHHordeDirector::StartFinale(float Seconds)
{
	bFinale = true;
	bCrescendo = false;
	FinaleStart = GetWorld()->GetTimeSeconds();
	FinaleLength = FMath::Max(30.f, Seconds);
	FinaleTanks = 0;
	StreamTimer = 0.f;
	SpecialTimer = 8.f;
	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		GS->MulticastHordeStart();
	}
}

void ADHHordeDirector::CampaignMob(int32 Count)
{
	float Lead = 0.f, Rear = 0.f;
	SurvivorSpan(Lead, Rear);
	MobLeft = Count;
	MobS = Rear - FMath::FRandRange(2500.f, 3500.f);
	if (MobS < 400.f)
	{
		MobS = Lead + FMath::FRandRange(2800.f, 3800.f);
	}
	StreamTimer = 0.f;
	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		GS->MulticastHordeStart();
	}
	UE_LOG(LogTemp, Log, TEXT("Campaign: a mob of %d at %.0f m"), Count, MobS / 100.f);
}

FVector ADHHordeDirector::CampaignWaypoint(const FVector& From, const FVector& To) const
{
	const ADHCityGenerator* City = CampaignCity.Get();
	if (!City || FVector::DistSquared2D(From, To) < FMath::Square(1500.f))
	{
		return To;
	}
	const ADHCityGenerator::FCampaignLayout& L = City->GetCampaign();
	if (L.Route.Num() < 2)
	{
		return To;
	}
	float OffFrom = 0.f;
	const float SFrom = L.Project(From, nullptr, &OffFrom);
	const float STo = L.Project(To);
	// off the route (down a side street, round a corner): back onto it first
	if (OffFrom > 800.f)
	{
		return L.PointAt(SFrom);
	}
	if (FMath::Abs(STo - SFrom) < 900.f)
	{
		return To;
	}
	// along the streets, a few metres ahead (round the corners, not into the houses)
	return L.PointAt(SFrom + FMath::Sign(STo - SFrom) * 700.f);
}

void ADHHordeDirector::TickCampaign(float DeltaSeconds)
{
	ADHCityGenerator* City = CampaignCity.Get();
	ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	if (!City || !GS || !bCampaignGo || bCampaignStopped)
	{
		return;
	}
	const ADHCityGenerator::FCampaignLayout& L = City->GetCampaign();
	const DHCampaign::FChapter& Def = DHCampaign::GetChapter(L.Campaign, L.Chapter);
	float Lead = 0.f, Rear = 0.f;
	SurvivorSpan(Lead, Rear);
	if (Lead < 0.f)
	{
		return;
	}
	TArray<FVector> Living;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->bDead) Living.Add(It->GetActorLocation());
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// more of them with more survivors and on the harder settings
	const float Scale = ADHGameState::DifficultyOf(this).Count * (1.f + 0.3f * FMath::Max(0, Living.Num() - 1));
	auto Behind = [&](float Min, float Max)
	{
		const float S = Rear - FMath::FRandRange(Min, Max);
		return S >= 400.f ? S : Lead + FMath::FRandRange(Min, Max);
	};

	// the ones left far behind (or fallen through the world) go
	CampaignWatch -= DeltaSeconds;
	if (CampaignWatch <= 0.f)
	{
		CampaignWatch = 2.f;
		TArray<TWeakObjectPtr<ADHZombie>> Copy = Zombies;
		for (const TWeakObjectPtr<ADHZombie>& W : Copy)
		{
			ADHZombie* Z = W.Get();
			if (!Z || Z->bDead || IsBigOne(Z->Type)) continue;
			const FVector P = Z->GetActorLocation();
			float Near = 1e9f;
			for (const FVector& C : Living) Near = FMath::Min(Near, FVector::Dist(C, P));
			const float ZS = L.Project(P);
			if (Near > 9000.f || (ZS < Rear - 4500.f && Near > 4000.f) || P.Z < -1000.f)
			{
				UnregisterZombie(Z);
				Z->Destroy();
			}
		}
	}

	// wanderers on the way ahead
	CommonTimer -= DeltaSeconds;
	if (CommonTimer <= 0.f)
	{
		CommonTimer = 1.5f;
		int32 Wanderers = 0;
		for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
		{
			Wanderers += W.IsValid() && !W->IsHorde() ? 1 : 0;
		}
		const int32 Want = FMath::RoundToInt(CampaignMaxAlive * 0.4f * Scale);
		const float S = Lead + FMath::FRandRange(2500.f, 5500.f);
		if (Wanderers < Want && Zombies.Num() < CampaignMaxAlive && S < L.Length - 500.f && !bFinale)
		{
			const int32 Group = FMath::RandRange(2, 4);
			for (int32 g = 0; g < Group; ++g)
			{
				SpawnOnRoute(S + g * 70.f, CommonType(false), false, 550.f);
			}
		}
	}

	// now and then a mob comes running from behind (not while the alarm or the finale sends them anyway)
	if (!bCrescendo && !bFinale)
	{
		MobTimer -= DeltaSeconds;
		if (MobTimer <= 0.f && MobLeft <= 0)
		{
			MobTimer = FMath::FRandRange(90.f, 150.f);
			CampaignMob(FMath::RoundToInt(FMath::FRandRange(10.f, 16.f) * Scale));
		}
	}
	if (MobLeft > 0)
	{
		StreamTimer -= DeltaSeconds;
		while (StreamTimer <= 0.f && MobLeft > 0 && Zombies.Num() < CampaignMaxAlive)
		{
			StreamTimer += 0.25f;
			SpawnOnRoute(MobS + FMath::FRandRange(-300.f, 300.f), CommonType(true), true, 550.f);
			--MobLeft;
		}
		StreamTimer = FMath::Max(StreamTimer, -0.5f);
	}
	// the alarm and the finale: a steady stream
	else if (bCrescendo || bFinale)
	{
		StreamTimer -= DeltaSeconds;
		const float Every = (bFinale ? 0.4f : 0.5f) / FMath::Max(0.6f, Scale);
		while (StreamTimer <= 0.f && Zombies.Num() < CampaignMaxAlive)
		{
			StreamTimer += Every;
			if (bFinale && FinaleEntries.Num() > 0 && FMath::FRand() < 0.7f)
			{
				const FVector E = FinaleEntries[FMath::RandRange(0, FinaleEntries.Num() - 1)];
				FVector Loc;
				if (FindGround(E + FVector(FMath::FRandRange(-400.f, 400.f), FMath::FRandRange(-400.f, 400.f), 0.f), Loc))
				{
					SpawnZombie(Loc, true, CommonType(true));
				}
			}
			else
			{
				SpawnOnRoute(FMath::FRand() < 0.65f ? Behind(2500.f, 3500.f) : Lead + FMath::FRandRange(2200.f, 3200.f), CommonType(true), true, 550.f);
			}
		}
		StreamTimer = FMath::Max(StreamTimer, -0.5f);
	}

	// the specials, a few at a time
	SpecialTimer -= DeltaSeconds;
	if (SpecialTimer <= 0.f)
	{
		SpecialTimer = FMath::FRandRange(20.f, 38.f) / (bFinale || bCrescendo ? 1.6f : 1.f);
		int32 Specials = 0;
		for (const TWeakObjectPtr<ADHZombie>& W : Zombies)
		{
			Specials += W.IsValid() && !IsCommon(W->Type) && !IsBigOne(W->Type) ? 1 : 0;
		}
		TArray<EDHZombieType> Pool;
		for (int32 i = 0; i < (int32)EDHZombieType::MAX; ++i)
		{
			if (Def.Specials & (1u << i)) Pool.Add((EDHZombieType)i);
		}
		const int32 MaxSpecials = 2 + (Living.Num() >= 3 ? 1 : 0) + (bFinale ? 1 : 0);
		if (Specials < MaxSpecials && Pool.Num() > 0)
		{
			const EDHZombieType T = Pool[FMath::RandRange(0, Pool.Num() - 1)];
			const float S = FMath::FRand() < 0.6f ? Lead + FMath::FRandRange(1800.f, 3200.f) : Behind(2000.f, 3000.f);
			if (SpawnOnRoute(S, T, true, 500.f))
			{
				UE_LOG(LogTemp, Log, TEXT("Campaign: special %s"), DHData::GetZombie(T).Name);
			}
		}
	}

	// the big one, once on the way (from behind)
	auto TankBanner = [GS](EDHZombieType T)
	{
		if (T == EDHZombieType::Boss)
		{
			GS->MulticastBanner(TEXT("DER BEHEMOTH"), TEXT("Er stuermt auf euch zu. Auseinander - und aus allen Rohren!"), FLinearColor(1.f, 0.1f, 0.05f));
		}
		else if (T == EDHZombieType::Matriarch)
		{
			GS->MulticastBanner(TEXT("DIE MATRIARCHIN"), TEXT("Sie spuckt Saeure und ruft ihre Brut. Rein in den Nahkampf!"), FLinearColor(0.75f, 0.25f, 1.f));
		}
		else
		{
			GS->MulticastBanner(TEXT("EIN BRUTE"), TEXT("Er walzt alles nieder. Zusammenbleiben und feuern!"), FLinearColor(1.f, 0.3f, 0.1f));
		}
		GS->MulticastHordeStart();
	};
	if (!bTankSent && !bFinale && Lead >= L.TankS)
	{
		if (ADHZombie* Tank = SpawnOnRoute(Behind(2600.f, 3400.f), Def.Tank, true, 300.f))
		{
			bTankSent = true;
			TankBanner(Def.Tank);
			UE_LOG(LogTemp, Log, TEXT("Campaign: the tank (%s) at %.0f m"), DHData::GetZombie(Def.Tank).Name, L.Project(Tank->GetActorLocation()) / 100.f);
		}
	}
	// the finale: the big one twice
	if (bFinale && FinaleEntries.Num() > 0)
	{
		const float T = (Now - FinaleStart) / FinaleLength;
		if ((FinaleTanks == 0 && T > 0.3f) || (FinaleTanks == 1 && T > 0.7f))
		{
			const FVector E = FinaleEntries[FMath::RandRange(0, FinaleEntries.Num() - 1)];
			FVector Loc;
			if (FindGround(E, Loc) && SpawnZombie(Loc + FVector(0.f, 0.f, 120.f), true, Def.Tank))
			{
				++FinaleTanks;
				TankBanner(Def.Tank);
				UE_LOG(LogTemp, Log, TEXT("Campaign: finale tank %d"), FinaleTanks);
			}
		}
	}
}
