#include "DHCityGenerator.h"

#include "DHEnvironment.h"
#include "DHLootContainer.h"
#include "DHWorkbench.h"
#include "DHTrader.h"
#include "DHBarrel.h"
#include "DHTypes.h"
#include "DHAssetSettings.h"
#include "Engine/StaticMesh.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "Net/UnrealNetwork.h"

ADHCityGenerator::ADHCityGenerator()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	GroundISM     = MakeISM(TEXT("Ground"), true);
	RoadISM       = MakeISM(TEXT("Road"), false);
	LineISM       = MakeISM(TEXT("Lines"), false);
	SidewalkISM   = MakeISM(TEXT("Sidewalk"), true);
	BuildingISM_A = MakeISM(TEXT("BuildingA"), true);
	BuildingISM_B = MakeISM(TEXT("BuildingB"), true);
	BuildingISM_C = MakeISM(TEXT("BuildingC"), true);
	WindowISM     = MakeISM(TEXT("Windows"), false);
	CarISM        = MakeISM(TEXT("Cars"), true);
	DebrisISM     = MakeISM(TEXT("Debris"), true);
	MilitaryISM   = MakeISM(TEXT("Military"), true);
}

UInstancedStaticMeshComponent* ADHCityGenerator::MakeISM(const TCHAR* Name, bool bCollision)
{
	UInstancedStaticMeshComponent* ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	ISM->SetupAttachment(RootComponent);
	ISM->SetMobility(EComponentMobility::Movable);
	if (bCollision)
	{
		ISM->SetCollisionProfileName(TEXT("BlockAll"));
	}
	else
	{
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetCastShadow(false);
	}
	return ISM;
}

void ADHCityGenerator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHCityGenerator, Seed);
}

float ADHCityGenerator::GetHalfExtent() const
{
	return (GridSize * (BlockSize + StreetWidth) + StreetWidth) * 0.5f;
}

void ADHCityGenerator::ServerGenerate(int32 InSeed)
{
	Seed = InSeed;
	BuildGeometry();
	SpawnGameplayActors();
}

void ADHCityGenerator::OnRep_Seed()
{
	BuildGeometry();
}

void ADHCityGenerator::AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, float Yaw)
{
	ISM->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.f), true);
}

UInstancedStaticMeshComponent* ADHCityGenerator::GetCustomISM(UStaticMesh* Mesh)
{
	if (UInstancedStaticMeshComponent** Found = CustomISMLookup.Find(Mesh))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ISM->SetCollisionProfileName(TEXT("BlockAll"));
	ISM->SetupAttachment(RootComponent);
	ISM->RegisterComponent();
	CustomISMs.Add(ISM);
	CustomISMLookup.Add(Mesh, ISM);
	return ISM;
}

void ADHCityGenerator::AddFitted(UStaticMesh* Mesh, const FVector& BottomCenter, const FVector& Footprint, float Yaw)
{
	const FTransform Fit = DHAssets::FitMesh(Mesh, FVector(Footprint.X, Footprint.Y, 1000000.f), true);
	const FTransform Place(FRotator(0.f, Yaw, 0.f), BottomCenter);
	GetCustomISM(Mesh)->AddInstance(Fit * Place, true);
}

void ADHCityGenerator::BuildGeometry()
{
	if (bGenerated || Seed == 0)
	{
		return;
	}
	bGenerated = true;

	// Lighting / sky is local to every machine
	if (GetNetMode() != NM_DedicatedServer)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ADHEnvironment>(ADHEnvironment::StaticClass(), FTransform::Identity, P);
	}

	UStaticMesh* Cube = DHAssets::Mesh(EDHShape::Cube);
	for (UInstancedStaticMeshComponent* ISM : { GroundISM, RoadISM, LineISM, SidewalkISM, BuildingISM_A, BuildingISM_B, BuildingISM_C, WindowISM, CarISM, DebrisISM, MilitaryISM })
	{
		ISM->SetStaticMesh(Cube);
	}
	DHAssets::Tint(GroundISM,     FLinearColor(0.20f, 0.22f, 0.15f));
	DHAssets::Tint(RoadISM,       FLinearColor(0.06f, 0.06f, 0.065f));
	DHAssets::Tint(LineISM,       FLinearColor(0.55f, 0.50f, 0.30f));
	DHAssets::Tint(SidewalkISM,   FLinearColor(0.32f, 0.31f, 0.29f));
	DHAssets::Tint(BuildingISM_A, FLinearColor(0.38f, 0.30f, 0.24f));
	DHAssets::Tint(BuildingISM_B, FLinearColor(0.30f, 0.31f, 0.33f));
	DHAssets::Tint(BuildingISM_C, FLinearColor(0.42f, 0.40f, 0.34f));
	DHAssets::Tint(WindowISM,     FLinearColor(0.03f, 0.035f, 0.04f));
	DHAssets::Tint(CarISM,        FLinearColor(0.25f, 0.12f, 0.08f)); // rusted wrecks
	DHAssets::Tint(DebrisISM,     FLinearColor(0.45f, 0.45f, 0.42f));
	DHAssets::Tint(MilitaryISM,   FLinearColor(0.40f, 0.36f, 0.24f));

	// Custom models from Project Settings > Dead Hour Assets (optional)
	BuildingModels.Reset();
	CarModels.Reset();
	for (const TSoftObjectPtr<UStaticMesh>& M : UDHAssetSettings::Get()->BuildingMeshes)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(M)) BuildingModels.Add(Loaded);
	}
	for (const TSoftObjectPtr<UStaticMesh>& M : UDHAssetSettings::Get()->CarMeshes)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(M)) CarModels.Add(Loaded);
	}

	FRandomStream Rng(Seed);
	auto AddCar = [this, &Rng](const FVector& Center, float Yaw)
	{
		if (CarModels.Num() > 0)
		{
			UStaticMesh* Model = CarModels[Rng.RandRange(0, CarModels.Num() - 1)];
			AddFitted(Model, Center - FVector(0.f, 0.f, 70.f), FVector(450.f, 190.f, 0.f), Yaw);
		}
		else
		{
			AddBox(CarISM, Center, FVector(450.f, 190.f, 140.f), Yaw);
		}
	};
	LootSpots.Reset();
	PlayerSpawnSpots.Reset();
	WorkbenchSpots.Reset();
	BarrelSpots.Reset();

	const float Pitch = BlockSize + StreetWidth;
	const float Half = GetHalfExtent();
	const int32 Mid = GridSize / 2;

	// Ground (big enough for the horde to gather outside the city)
	AddBox(GroundISM, FVector(0.f, 0.f, -50.f), FVector(Half * 2.f + 16000.f, Half * 2.f + 16000.f, 100.f));

	// Streets + center lines
	for (int32 i = 0; i <= GridSize; ++i)
	{
		const float Coord = -Half + StreetWidth * 0.5f + i * Pitch;
		AddBox(RoadISM, FVector(Coord, 0.f, 1.f), FVector(StreetWidth, Half * 2.f, 2.f));
		AddBox(RoadISM, FVector(0.f, Coord, 1.f), FVector(Half * 2.f, StreetWidth, 2.f));
		for (float D = -Half; D < Half; D += 600.f)
		{
			AddBox(LineISM, FVector(Coord, D, 2.5f), FVector(15.f, 250.f, 1.f));
			AddBox(LineISM, FVector(D, Coord, 2.5f), FVector(250.f, 15.f, 1.f));
		}
		// player spawns along the outer ring and a few inner intersections
		for (int32 j = 0; j <= GridSize; ++j)
		{
			const bool bOuter = i == 0 || i == GridSize || j == 0 || j == GridSize;
			if (bOuter && (i + j) % 2 == 0)
			{
				const float Other = -Half + StreetWidth * 0.5f + j * Pitch;
				PlayerSpawnSpots.Add(FVector(Coord, Other, 120.f));
			}
		}
	}

	// Blocks
	for (int32 bx = 0; bx < GridSize; ++bx)
	{
		for (int32 by = 0; by < GridSize; ++by)
		{
			const float MinX = -Half + StreetWidth + bx * Pitch;
			const float MinY = -Half + StreetWidth + by * Pitch;
			const FVector BlockCenter(MinX + BlockSize * 0.5f, MinY + BlockSize * 0.5f, 0.f);
			const bool bMilitary = FMath::Abs(bx - Mid) <= 0 && FMath::Abs(by - Mid) <= 0;
			const float DistFromCenter = FVector2D(bx - Mid, by - Mid).Size() / FMath::Max(1, Mid);

			// sidewalk slab
			AddBox(SidewalkISM, BlockCenter + FVector(0.f, 0.f, 10.f), FVector(BlockSize, BlockSize, 20.f));

			if (bMilitary)
			{
				// Fortified military checkpoint: sandbag ring with gaps, tents, high tier crates
				const float R = BlockSize * 0.42f;
				for (int32 Side = 0; Side < 4; ++Side)
				{
					const float Yaw = Side * 90.f;
					const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
					const FVector Right = FRotator(0.f, Yaw + 90.f, 0.f).Vector();
					AddBox(MilitaryISM, BlockCenter + Dir * R + Right * (R * 0.55f) + FVector(0, 0, 75.f), FVector(120.f, R * 0.8f, 110.f), Yaw);
					AddBox(MilitaryISM, BlockCenter + Dir * R - Right * (R * 0.55f) + FVector(0, 0, 75.f), FVector(120.f, R * 0.8f, 110.f), Yaw);
				}
				for (int32 t = 0; t < 4; ++t)
				{
					const FVector Off((t % 2 ? 1.f : -1.f) * 800.f, (t / 2 ? 1.f : -1.f) * 800.f, 0.f);
					AddBox(MilitaryISM, BlockCenter + Off + FVector(0, 0, 170.f), FVector(500.f, 350.f, 300.f), 0.f);
					LootSpots.Add({ FTransform(FRotator::ZeroRotator, BlockCenter + Off + FVector(0.f, 320.f, 48.f)), (uint8)EDHContainer::Military });
				}
				// watchtower
				AddBox(MilitaryISM, BlockCenter + FVector(0, 0, 400.f), FVector(250.f, 250.f, 800.f));
				LootSpots.Add({ FTransform(FRotator::ZeroRotator, BlockCenter + FVector(300.f, 0.f, 48.f)), (uint8)EDHContainer::Military });
				LootSpots.Add({ FTransform(FRotator::ZeroRotator, BlockCenter + FVector(-300.f, 0.f, 48.f)), (uint8)EDHContainer::Medical });
				// armory workbench next to the watchtower
				WorkbenchSpots.Add(FTransform(FRotator::ZeroRotator, BlockCenter + FVector(0.f, -650.f, 20.f)));
				continue;
			}

			// 2x2 lots per block
			const float LotSize = BlockSize * 0.5f;
			for (int32 lx = 0; lx < 2; ++lx)
			{
				for (int32 ly = 0; ly < 2; ++ly)
				{
					const FVector LotCenter(MinX + LotSize * (lx + 0.5f), MinY + LotSize * (ly + 0.5f), 20.f);
					const float Roll = Rng.FRand();
					if (Roll < 0.14f)
					{
						// Empty lot / parking: wrecks and a dumpster
						for (int32 c = 0; c < 3; ++c)
						{
							const FVector P = LotCenter + FVector(Rng.FRandRange(-600.f, 600.f), Rng.FRandRange(-600.f, 600.f), 70.f);
							AddCar(P, Rng.FRandRange(0.f, 360.f));
						}
						LootSpots.Add({ FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), LotCenter + FVector(0.f, 0.f, 60.f)), (uint8)EDHContainer::Dumpster });
						// some lots are makeshift garages with a workbench at the back
						if (Rng.FRand() < 0.5f)
						{
							WorkbenchSpots.Add(FTransform(FRotator(0.f, 90.f * Rng.RandRange(0, 3), 0.f), LotCenter + FVector(-LotSize * 0.38f, 0.f, 0.f)));
						}
						continue;
					}

					// Building: taller towards the center, alley margin to the next lot
					const float Margin = Rng.FRandRange(180.f, 380.f);
					const FVector Size(LotSize - Margin * 2.f, LotSize - Margin * 2.f, Rng.FRandRange(700.f, 1800.f) + (1.f - DistFromCenter) * Rng.FRandRange(0.f, 3500.f));
					UInstancedStaticMeshComponent* Target = Roll < 0.45f ? BuildingISM_A : (Roll < 0.75f ? BuildingISM_B : BuildingISM_C);
					const bool bCustomBuilding = BuildingModels.Num() > 0;
					if (bCustomBuilding)
					{
						UStaticMesh* Model = BuildingModels[Rng.RandRange(0, BuildingModels.Num() - 1)];
						AddFitted(Model, LotCenter, Size, Rng.RandRange(0, 3) * 90.f);
					}
					else
					{
						AddBox(Target, LotCenter + FVector(0.f, 0.f, Size.Z * 0.5f), Size);
					}

					// Collapsed corner / rubble pile on some buildings
					if (Rng.FRand() < 0.25f)
					{
						AddBox(DebrisISM, LotCenter + FVector(Size.X * 0.5f + 120.f, Rng.FRandRange(-300.f, 300.f), 60.f), FVector(300.f, 400.f, 120.f), Rng.FRandRange(0.f, 40.f));
					}

					// Window bands (visual only) on the street-facing sides
					const int32 Floors = bCustomBuilding ? 0 : FMath::Clamp(FMath::FloorToInt(Size.Z / 350.f), 1, 14);
					for (int32 f = 0; f < Floors; ++f)
					{
						const float Z = LotCenter.Z + 200.f + f * 350.f;
						AddBox(WindowISM, LotCenter + FVector(Size.X * 0.5f + 2.f, 0.f, Z - LotCenter.Z), FVector(4.f, Size.Y * 0.8f, 140.f));
						AddBox(WindowISM, LotCenter + FVector(-Size.X * 0.5f - 2.f, 0.f, Z - LotCenter.Z), FVector(4.f, Size.Y * 0.8f, 140.f));
						AddBox(WindowISM, LotCenter + FVector(0.f, Size.Y * 0.5f + 2.f, Z - LotCenter.Z), FVector(Size.X * 0.8f, 4.f, 140.f));
						AddBox(WindowISM, LotCenter + FVector(0.f, -Size.Y * 0.5f - 2.f, Z - LotCenter.Z), FVector(Size.X * 0.8f, 4.f, 140.f));
					}

					// Loot along the building front ("houses" you scavenge)
					const int32 NumLoot = Rng.RandRange(1, 2);
					for (int32 n = 0; n < NumLoot; ++n)
					{
						const int32 Side = Rng.RandRange(0, 3);
						const FVector Dir = FRotator(0.f, Side * 90.f, 0.f).Vector();
						const FVector Right = FRotator(0.f, Side * 90.f + 90.f, 0.f).Vector();
						const FVector P = LotCenter + Dir * (Size.X * 0.5f + 90.f) + Right * Rng.FRandRange(-Size.X * 0.35f, Size.X * 0.35f) + FVector(0.f, 0.f, 32.f);
						const float K = Rng.FRand();
						const EDHContainer Kind = K < 0.12f ? EDHContainer::Medical : (K < 0.35f ? EDHContainer::Dumpster : EDHContainer::Crate);
						LootSpots.Add({ FTransform(FRotator(0.f, Side * 90.f, 0.f), P), (uint8)Kind });
					}
				}
			}
		}
	}

	// Wrecked cars and barricades on the streets (cover for PvP, obstacles for the horde)
	for (int32 i = 0; i <= GridSize; ++i)
	{
		const float Coord = -Half + StreetWidth * 0.5f + i * Pitch;
		for (int32 n = 0; n < GridSize * 2; ++n)
		{
			const bool bAlongY = Rng.RandBool();
			const float Along = Rng.FRandRange(-Half + 600.f, Half - 600.f);
			const float Lane = Rng.FRandRange(-StreetWidth * 0.3f, StreetWidth * 0.3f);
			const FVector P = bAlongY ? FVector(Coord + Lane, Along, 70.f) : FVector(Along, Coord + Lane, 70.f);
			const float Yaw = (bAlongY ? 90.f : 0.f) + Rng.FRandRange(-35.f, 35.f);
			if (Rng.FRand() < 0.8f)
			{
				AddCar(P, Yaw);
				if (Rng.FRand() < 0.2f)
				{
					// a fuel barrel beside the wreck
					const FVector Side = FRotator(0.f, Yaw + 90.f, 0.f).Vector() * (Rng.RandBool() ? 210.f : -210.f);
					BarrelSpots.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(P.X, P.Y, 0.f) + Side));
				}
				if (Rng.FRand() < 0.35f)
				{
					const FVector Back = FRotator(0.f, Yaw, 0.f).Vector() * -275.f;
					LootSpots.Add({ FTransform(FRotator(0.f, Yaw, 0.f), P + Back + FVector(0.f, 0.f, -45.f)), (uint8)EDHContainer::CarTrunk });
				}
			}
			else
			{
				AddBox(DebrisISM, P + FVector(0.f, 0.f, -20.f), FVector(80.f, 300.f, 100.f), Yaw); // concrete barrier
			}
		}
	}
}

void ADHCityGenerator::SpawnGameplayActors()
{
	if (!HasAuthority())
	{
		return;
	}
	for (const FLootSpot& Spot : LootSpots)
	{
		ADHLootContainer::SpawnContainer(GetWorld(), (EDHContainer)Spot.Kind, Spot.Xform);
	}
	for (const FTransform& Spot : WorkbenchSpots)
	{
		ADHWorkbench::Spawn(GetWorld(), Spot);
		// trader locker beside the bench, its screen facing the same way as the bench front (+Y)
		const FVector Side = Spot.GetRotation().GetForwardVector();
		const FRotator Face(0.f, Spot.Rotator().Yaw + 90.f, 0.f);
		ADHTrader::Spawn(GetWorld(), FTransform(Face, Spot.GetLocation() + Side * 230.f + FVector(0.f, 0.f, 100.f)));
	}
	for (const FTransform& Spot : BarrelSpots)
	{
		ADHBarrel::Spawn(GetWorld(), Spot.GetLocation() + FVector(0.f, 0.f, 57.f), Spot.Rotator().Yaw);
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (const FVector& Spot : PlayerSpawnSpots)
	{
		const FRotator FaceCenter = (-Spot).GetSafeNormal2D().Rotation();
		GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Spot, FaceCenter, P);
	}
}
