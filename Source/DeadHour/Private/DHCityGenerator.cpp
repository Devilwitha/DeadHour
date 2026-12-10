#include "DHCityGenerator.h"

#include "DHEnvironment.h"
#include "DHLootContainer.h"
#include "DHWorkbench.h"
#include "DHTrader.h"
#include "DHBarrel.h"
#include "DHTypes.h"
#include "DHAssetSettings.h"
#include "Engine/StaticMesh.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	/** Block-local point (X/Y from the block center, turned by the block's yaw) to world; Z above the ground. */
	FVector Local(const FVector& C, float Yaw, float X, float Y, float Z = 20.f)
	{
		return FVector(C.X, C.Y, 0.f) + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(X, Y, 0.f)) + FVector(0.f, 0.f, Z);
	}

	/** Size of each prop (from the template models), used for the box stand-ins when a model is missing. */
	FVector PropSize(EDHProp Prop)
	{
		switch (Prop)
		{
		case EDHProp::Warehouse:       return FVector(1480.f, 860.f, 700.f);
		case EDHProp::Container:       return FVector(234.f, 638.f, 260.f);
		case EDHProp::JerseyBarrier:   return FVector(58.f, 246.f, 86.f);
		case EDHProp::Crane:           return FVector(250.f, 250.f, 4800.f);
		case EDHProp::Scaffold:        return FVector(128.f, 308.f, 342.f);
		case EDHProp::ConcreteMixer:   return FVector(136.f, 96.f, 156.f);
		case EDHProp::CableRoll:       return FVector(208.f, 208.f, 115.f);
		case EDHProp::PalletPile:      return FVector(220.f, 227.f, 132.f);
		case EDHProp::Planks:          return FVector(142.f, 434.f, 95.f);
		case EDHProp::WaterTank:       return FVector(212.f, 212.f, 519.f);
		case EDHProp::Antenna:         return FVector(24.f, 24.f, 586.f);
		case EDHProp::AirUnit:         return FVector(47.f, 113.f, 107.f);
		case EDHProp::ElectricBox:     return FVector(84.f, 142.f, 219.f);
		case EDHProp::TrashCan:        return FVector(48.f, 48.f, 53.f);
		case EDHProp::Tyre:            return FVector(82.f, 82.f, 24.f);
		case EDHProp::Bush:            return FVector(112.f, 122.f, 138.f);
		case EDHProp::LampHead:        return FVector(14.f, 104.f, 13.f);
		case EDHProp::FlagStand:       return FVector(114.f, 114.f, 66.f);
		case EDHProp::Flag:            return FVector(4.f, 100.f, 223.f);
		case EDHProp::BigBox:          return FVector(256.f, 128.f, 128.f);
		case EDHProp::Box:             return FVector(110.f, 110.f, 109.f);
		case EDHProp::Barrel:          return FVector(68.f, 68.f, 113.f);
		case EDHProp::PlasticBarrel:   return FVector(60.f, 60.f, 94.f);
		case EDHProp::DestroyedBarrel: return FVector(95.f, 88.f, 58.f);
		case EDHProp::Couch:           return FVector(82.f, 272.f, 115.f);
		case EDHProp::JerryCan:        return FVector(20.f, 36.f, 48.f);
		case EDHProp::Missile:         return FVector(208.f, 50.f, 50.f);
		}
		return FVector(100.f);
	}

	/** Half the height of a loot container (they are placed by their center). */
	float LootHalfHeight(EDHContainer Kind)
	{
		switch (Kind)
		{
		case EDHContainer::Dumpster: return 60.f;
		case EDHContainer::CarTrunk:
		case EDHContainer::Medical:  return 25.f;
		case EDHContainer::Military: return 27.5f;
		default:                     return 30.f;
		}
	}

	void CopyCollision(UPrimitiveComponent* To, const UPrimitiveComponent* From)
	{
		const FName Profile = From->GetCollisionProfileName();
		if (Profile != UCollisionProfile::CustomCollisionProfileName)
		{
			To->SetCollisionProfileName(Profile);
			return;
		}
		To->SetCollisionEnabled(From->GetCollisionEnabled());
		To->SetCollisionObjectType(From->GetCollisionObjectType());
		To->SetCollisionResponseToChannels(From->GetCollisionResponseToChannels());
	}
}

ADHCityGenerator::ADHCityGenerator()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	GroundISM     = MakeISM(TEXT("Ground"), true);
	RoadISM       = MakeISM(TEXT("Road"), false);
	PatchISM      = MakeISM(TEXT("RoadPatches"), false);
	LineISM       = MakeISM(TEXT("Lines"), false);
	CrosswalkISM  = MakeISM(TEXT("Crosswalks"), false);
	SidewalkISM   = MakeISM(TEXT("Sidewalk"), true);
	GrassISM      = MakeISM(TEXT("Grass"), false);
	BuildingISM_A = MakeISM(TEXT("BuildingA"), true);
	BuildingISM_B = MakeISM(TEXT("BuildingB"), true);
	BuildingISM_C = MakeISM(TEXT("BuildingC"), true);
	HospitalISM   = MakeISM(TEXT("Hospital"), true);
	WindowISM     = MakeISM(TEXT("Windows"), false);
	CarISM        = MakeISM(TEXT("Cars"), true);
	DebrisISM     = MakeISM(TEXT("Debris"), true);
	ConcreteISM   = MakeISM(TEXT("Concrete"), true);
	MilitaryISM   = MakeISM(TEXT("Military"), true);
	MetalISM      = MakeISM(TEXT("Metal"), true);
	RedISM        = MakeISM(TEXT("RedTrim"), true);
	LightISM      = MakeISM(TEXT("Lights"), false);
	TrunkISM      = MakeISM(TEXT("TreeTrunks"), true);
	CrownISM      = MakeISM(TEXT("TreeCrowns"), false);
	CrownISM->SetCastShadow(true);
	PropISM       = MakeISM(TEXT("Props"), true);
	// stair ramps of the houses: collision only (their collision settings come from the Blueprint)
	RampISM       = MakeISM(TEXT("HouseRamps"), true);
	RampISM->SetHiddenInGame(true);
	RampISM->SetCastShadow(false);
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
	// the houses' floors are traced for free spots once physics has picked up the new instances
	GetWorldTimerManager().SetTimer(InteriorTimer, this, &ADHCityGenerator::SpawnInteriorLoot, 0.5f, false);
}

void ADHCityGenerator::OnRep_Seed()
{
	BuildGeometry();
}

bool ADHCityGenerator::FindDistrict(EDistrict Kind, FVector& OutCenter) const
{
	const float Pitch = BlockSize + StreetWidth;
	const float Half = GetHalfExtent();
	for (int32 i = 0; i < BlockDistricts.Num(); ++i)
	{
		if (BlockDistricts[i] == (uint8)Kind)
		{
			const int32 bx = i % GridSize;
			const int32 by = i / GridSize;
			OutCenter = FVector(-Half + StreetWidth + bx * Pitch + BlockSize * 0.5f, -Half + StreetWidth + by * Pitch + BlockSize * 0.5f, 0.f);
			return true;
		}
	}
	return false;
}

ADHCityGenerator::EDistrict ADHCityGenerator::GetDistrict(int32 bx, int32 by) const
{
	const int32 Idx = by * GridSize + bx;
	return bx >= 0 && by >= 0 && bx < GridSize && by < GridSize && BlockDistricts.IsValidIndex(Idx) ? (EDistrict)BlockDistricts[Idx] : EDistrict::Residential;
}

ADHCityGenerator* ADHCityGenerator::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ADHCityGenerator> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADHCityGenerator::AddMapShape(const FVector& Center, const FVector2D& Size, float Yaw, uint8 Kind)
{
	MapShapes.Add({ FVector2D(Center.X, Center.Y), Size * 0.5f, Yaw, Kind });
}

bool ADHCityGenerator::FindHouse(FVector& OutCenter, float& OutYaw) const
{
	if (HouseSpots.Num() == 0)
	{
		return false;
	}
	OutCenter = HouseSpots[0].GetLocation();
	OutYaw = HouseSpots[0].Rotator().Yaw;
	return true;
}

void ADHCityGenerator::AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, float Yaw)
{
	ISM->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.f), true);
	// the map shows buildings, walls and lawns
	const FVector2D Foot(Size.X, Size.Y);
	if (ISM == GrassISM)
	{
		AddMapShape(Center, Foot, Yaw, MapGreen);
	}
	else if (Size.Z >= 200.f && (ISM == BuildingISM_A || ISM == BuildingISM_B || ISM == BuildingISM_C))
	{
		AddMapShape(Center, Foot, Yaw, MapBuilding);
	}
	else if (Size.Z >= 200.f && ISM == HospitalISM)
	{
		AddMapShape(Center, Foot, Yaw, MapHospital);
	}
	else if (Size.Z >= 100.f && ISM == MilitaryISM && FMath::Min(Size.X, Size.Y) >= 100.f)
	{
		AddMapShape(Center, Foot, Yaw, MapMilitary);
	}
}

UInstancedStaticMeshComponent* ADHCityGenerator::GetCustomISM(UStaticMesh* Mesh, const UPrimitiveComponent* CollisionFrom)
{
	if (UInstancedStaticMeshComponent** Found = CustomISMLookup.Find(Mesh))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ISM->SetCollisionProfileName(TEXT("BlockAll"));
	if (CollisionFrom)
	{
		CopyCollision(ISM, CollisionFrom);
	}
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
	const FVector Size = Mesh->GetBoundingBox().GetSize() * Fit.GetScale3D();
	AddMapShape(BottomCenter, FVector2D(Size.X, Size.Y), Yaw, MapBuilding);
}

void ADHCityGenerator::AddProp(EDHProp Prop, const FVector& Location, float Yaw, float Scale, float Roll)
{
	const FRotator Rot(0.f, Yaw, Roll);
	if (UStaticMesh* const* Model = PropModels.Find(Prop))
	{
		const FBox Bounds = (*Model)->GetBoundingBox();
		// flags and cranes stand on their pivot (the pole / the mast), everything else on its bounds' center
		const bool bPivot = Prop == EDHProp::Flag || Prop == EDHProp::Crane;
		const FVector Anchor = bPivot ? FVector(0.f, 0.f, Bounds.Min.Z) : FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		const FTransform Fit(FQuat::Identity, -Anchor * Scale, FVector(Scale));
		GetCustomISM(*Model)->AddInstance(Fit * FTransform(Rot, Location), true);
		if (Prop == EDHProp::Container || Prop == EDHProp::Warehouse || Prop == EDHProp::WaterTank)
		{
			const FVector Size = Bounds.GetSize() * Scale;
			AddMapShape(Location, FVector2D(Size.X, Size.Y), Yaw, MapIndustrial);
		}
		return;
	}
	const FVector Size = PropSize(Prop) * Scale;
	if (Prop == EDHProp::Container || Prop == EDHProp::Warehouse || Prop == EDHProp::WaterTank)
	{
		AddMapShape(Location, FVector2D(Size.X, Size.Y), Yaw, MapIndustrial);
	}
	UInstancedStaticMeshComponent* ISM = Prop == EDHProp::Bush ? CrownISM : (Prop == EDHProp::LampHead ? LightISM : PropISM);
	ISM->AddInstance(FTransform(Rot, Location + Rot.RotateVector(FVector(0.f, 0.f, Size.Z * 0.5f)), Size / 100.f), true);
}

void ADHCityGenerator::AddCar(const FVector& Center, float Yaw, float Tilt, bool bFlip)
{
	const FVector Bottom = Center - FVector(0.f, 0.f, 70.f);
	const FRotator Rot(0.f, Yaw, bFlip ? 180.f : Tilt);
	if (CarModels.Num() > 0)
	{
		UStaticMesh* Model = CarModels[Rng.RandRange(0, CarModels.Num() - 1)];
		const FTransform Fit = DHAssets::FitMesh(Model, FVector(450.f, 190.f, 1000000.f), true);
		const float Height = Model->GetBoundingBox().GetSize().Z * Fit.GetScale3D().Z;
		GetCustomISM(Model)->AddInstance(Fit * FTransform(Rot, Bottom + FVector(0.f, 0.f, bFlip ? Height : 0.f)), true);
	}
	else
	{
		CarISM->AddInstance(FTransform(Rot, Center, FVector(4.5f, 1.9f, 1.4f)), true);
	}
}

void ADHCityGenerator::AddLamp(const FVector& Base, const FVector& Out, bool bBroken)
{
	const float Yaw = Out.Rotation().Yaw;
	if (bBroken)
	{
		// bent post, no head
		const FRotator Lean(Rng.FRandRange(-25.f, -10.f), Yaw + Rng.FRandRange(-60.f, 60.f), 0.f);
		MetalISM->AddInstance(FTransform(Lean, Base + Lean.RotateVector(FVector(0.f, 0.f, 260.f)), FVector(0.16f, 0.16f, 5.2f)), true);
		return;
	}
	AddBox(MetalISM, Base + FVector(0.f, 0.f, 325.f), FVector(16.f, 16.f, 650.f), Yaw);
	AddBox(MetalISM, Base + Out * 80.f + FVector(0.f, 0.f, 645.f), FVector(170.f, 10.f, 10.f), Yaw);
	AddProp(EDHProp::LampHead, Base + Out * 150.f + FVector(0.f, 0.f, 627.f), Yaw - 90.f);
}

void ADHCityGenerator::AddTree(const FVector& Base, float Size)
{
	const float Trunk = 300.f * Size;
	TrunkISM->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0.f, 0.f, Trunk * 0.5f), FVector(0.32f, 0.32f, Trunk / 100.f) * FVector(Size, Size, 1.f)), true);
	CrownISM->AddInstance(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), Base + FVector(0.f, 0.f, Trunk + 90.f * Size), FVector(3.6f, 3.2f, 2.8f) * Size), true);
	const FVector Off = FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).Vector() * 90.f * Size;
	CrownISM->AddInstance(FTransform(FRotator::ZeroRotator, Base + Off + FVector(0.f, 0.f, Trunk + 200.f * Size), FVector(2.4f, 2.4f, 2.1f) * Size), true);
}

void ADHCityGenerator::AddLoot(const FVector& Ground, float Yaw, EDHContainer Kind)
{
	LootSpots.Add({ FTransform(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, LootHalfHeight(Kind) + 1.f)), (uint8)Kind });
}

void ADHCityGenerator::AddBoxBuilding(const FVector& BottomCenter, const FVector& Size, float Yaw, UInstancedStaticMeshComponent* ISM, int32 NumLoot)
{
	const FRotator R(0.f, Yaw, 0.f);
	AddBox(ISM, BottomCenter + FVector(0.f, 0.f, Size.Z * 0.5f), Size, Yaw);
	// window bands (visual only)
	const int32 Floors = FMath::Clamp(FMath::FloorToInt(Size.Z / 350.f), 1, 14);
	for (int32 f = 0; f < Floors; ++f)
	{
		const float Z = 200.f + f * 350.f;
		if (Z + 70.f > Size.Z)
		{
			break;
		}
		AddBox(WindowISM, BottomCenter + R.RotateVector(FVector(Size.X * 0.5f + 2.f, 0.f, Z)), FVector(4.f, Size.Y * 0.8f, 140.f), Yaw);
		AddBox(WindowISM, BottomCenter + R.RotateVector(FVector(-Size.X * 0.5f - 2.f, 0.f, Z)), FVector(4.f, Size.Y * 0.8f, 140.f), Yaw);
		AddBox(WindowISM, BottomCenter + R.RotateVector(FVector(0.f, Size.Y * 0.5f + 2.f, Z)), FVector(Size.X * 0.8f, 4.f, 140.f), Yaw);
		AddBox(WindowISM, BottomCenter + R.RotateVector(FVector(0.f, -Size.Y * 0.5f - 2.f, Z)), FVector(Size.X * 0.8f, 4.f, 140.f), Yaw);
	}
	// loot along the walls ("houses" you scavenge)
	for (int32 n = 0; n < NumLoot; ++n)
	{
		const int32 Side = Rng.RandRange(0, 3);
		const FVector Dir = FRotator(0.f, Side * 90.f, 0.f).Vector();
		const FVector Right = FRotator(0.f, Side * 90.f + 90.f, 0.f).Vector();
		const float Depth = (Side % 2 == 0 ? Size.X : Size.Y) * 0.5f;
		const float Width = (Side % 2 == 0 ? Size.Y : Size.X) * 0.35f;
		const FVector P = BottomCenter + R.RotateVector(Dir * (Depth + 90.f) + Right * Rng.FRandRange(-Width, Width));
		const float K = Rng.FRand();
		const EDHContainer Kind = K < 0.12f ? EDHContainer::Medical : (K < 0.35f ? EDHContainer::Dumpster : EDHContainer::Crate);
		AddLoot(P, Yaw + Side * 90.f, Kind);
	}
}

// ---------------------------------------------------------------------------------------------------
// Enterable houses
// ---------------------------------------------------------------------------------------------------

void ADHCityGenerator::LoadKits()
{
	Kits.Reset();
	KitClasses.Reset();
	for (const TSoftClassPtr<AActor>& Ptr : UDHAssetSettings::Get()->HouseBlueprints)
	{
		UBlueprintGeneratedClass* Class = Cast<UBlueprintGeneratedClass>(DHAssets::LoadClass(Ptr));
		if (!Class)
		{
			continue;
		}
		FKit Kit;
		TFunction<void(const USCS_Node*, const FTransform&, bool)> Gather = [&](const USCS_Node* Node, const FTransform& Parent, bool bRoot)
		{
			const USceneComponent* Scene = Cast<USceneComponent>(Node->ComponentTemplate);
			// the root's own transform is replaced by the actor's
			const FTransform Xform = (Scene && !bRoot) ? Scene->GetRelativeTransform() * Parent : Parent;
			if (const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(Scene))
			{
				UStaticMesh* Mesh = SMC->GetStaticMesh();
				if (Mesh && SMC->IsVisible())
				{
					const FBox Box = Mesh->GetBoundingBox().TransformBy(Xform);
					const FVector S = Box.GetSize();
					// door leaves are left out so the doorways stay open
					const bool bDoor = S.Z > 220.f && S.Z < 300.f && FMath::Max(S.X, S.Y) > 120.f && FMath::Max(S.X, S.Y) < 190.f && FMath::Min(S.X, S.Y) < 50.f;
					if (!bDoor)
					{
						Kit.Parts.Add({ Mesh, Xform, SMC });
						Kit.Bounds += Box;
						if (S.Z < 60.f && S.X > 300.f && S.Y > 300.f && Box.Max.Z < 520.f && SMC->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
						{
							Kit.Floors.Add(Box);
						}
					}
				}
			}
			else if (const UBoxComponent* Box = Cast<UBoxComponent>(Scene))
			{
				if (Box->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
				{
					const FVector Extent = Box->GetUnscaledBoxExtent();
					Kit.Ramps.Add(FTransform(FQuat::Identity, FVector::ZeroVector, Extent / 50.f) * Xform);
					Kit.RampTemplate = Box;
				}
			}
			for (const USCS_Node* Child : Node->GetChildNodes())
			{
				Gather(Child, Xform, false);
			}
		};
		// parent Blueprints first
		TArray<const UBlueprintGeneratedClass*> Chain;
		for (UClass* C = Class; C; C = C->GetSuperClass())
		{
			if (const UBlueprintGeneratedClass* G = Cast<UBlueprintGeneratedClass>(C))
			{
				Chain.Insert(G, 0);
			}
		}
		for (const UBlueprintGeneratedClass* G : Chain)
		{
			if (G->SimpleConstructionScript)
			{
				for (const USCS_Node* Root : G->SimpleConstructionScript->GetRootNodes())
				{
					Gather(Root, FTransform::Identity, true);
				}
			}
		}
		if (Kit.Parts.Num() == 0 || !Kit.Bounds.IsValid)
		{
			continue;
		}
		if (Kit.RampTemplate)
		{
			CopyCollision(RampISM, Kit.RampTemplate);
		}
		UE_LOG(LogTemp, Log, TEXT("City: house %s, %d parts, %d ramps, %d floors, %.0f x %.0f x %.0f"), *Class->GetName(), Kit.Parts.Num(), Kit.Ramps.Num(), Kit.Floors.Num(),
			Kit.Bounds.GetSize().X, Kit.Bounds.GetSize().Y, Kit.Bounds.GetSize().Z);
		KitClasses.Add(Class);
		Kits.Add(MoveTemp(Kit));
	}
}

FVector2D ADHCityGenerator::KitFootprint(const FKit& Kit, float Yaw) const
{
	const FVector S = Kit.Bounds.GetSize();
	const bool bTurned = FMath::RoundToInt(Yaw / 90.f) % 2 != 0;
	return bTurned ? FVector2D(S.Y, S.X) : FVector2D(S.X, S.Y);
}

void ADHCityGenerator::AddKit(const FKit& Kit, const FVector& BottomCenter, float Yaw)
{
	const FVector Mid = Kit.Bounds.GetCenter();
	const FTransform Place = FTransform(FVector(-Mid.X, -Mid.Y, 0.f)) * FTransform(FRotator(0.f, Yaw, 0.f), BottomCenter);
	for (const FKitPart& Part : Kit.Parts)
	{
		GetCustomISM(Part.Mesh, Part.Template)->AddInstance(Part.Xform * Place, true);
	}
	for (const FTransform& Ramp : Kit.Ramps)
	{
		RampISM->AddInstance(Ramp * Place, true);
	}
	for (const FBox& Floor : Kit.Floors)
	{
		const FVector Top(Floor.GetCenter().X, Floor.GetCenter().Y, Floor.Max.Z);
		const bool bGround = Floor.Max.Z < 120.f;
		InteriorFloors.Add({ FTransform(Top) * Place, FVector2D(Floor.GetExtent().X, Floor.GetExtent().Y), bGround ? 2 : 1 });
	}
	HouseSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), BottomCenter));
	const FVector Size = Kit.Bounds.GetSize();
	AddMapShape(BottomCenter, FVector2D(Size.X, Size.Y), Yaw, MapHouse);
}

// ---------------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------------

void ADHCityGenerator::AssignDistricts()
{
	const int32 N = GridSize;
	const int32 Mid = N / 2;
	BlockDistricts.Init((uint8)EDistrict::Residential, N * N);
	TArray<int32> Ring1, Ring2, Outer;
	for (int32 by = 0; by < N; ++by)
	{
		for (int32 bx = 0; bx < N; ++bx)
		{
			const int32 Ring = FMath::Max(FMath::Abs(bx - Mid), FMath::Abs(by - Mid));
			const int32 Idx = by * N + bx;
			if (Ring == 0)
			{
				BlockDistricts[Idx] = (uint8)EDistrict::Military;
			}
			else if (Ring == 1)
			{
				BlockDistricts[Idx] = (uint8)EDistrict::Downtown;
				Ring1.Add(Idx);
			}
			else if (Ring == 2)
			{
				Ring2.Add(Idx);
			}
			else
			{
				Outer.Add(Idx);
			}
		}
	}
	auto Take = [this](TArray<int32>& From, TArray<int32>& Fallback) -> int32
	{
		TArray<int32>& List = From.Num() > 0 ? From : Fallback;
		if (List.Num() == 0)
		{
			return INDEX_NONE;
		}
		const int32 i = Rng.RandRange(0, List.Num() - 1);
		const int32 Idx = List[i];
		List.RemoveAt(i);
		return Idx;
	};
	auto Set = [this](int32 Idx, EDistrict D) { if (Idx != INDEX_NONE) BlockDistricts[Idx] = (uint8)D; };

	TArray<int32> None;
	Set(Take(Ring1, None), EDistrict::Park);           // a city park next to downtown
	Set(Take(Ring2, Outer), EDistrict::Hospital);
	Set(Take(Outer, Ring2), EDistrict::GasStation);
	// one edge of the city is the industrial zone
	const int32 Side = Rng.RandRange(0, 3);
	for (int32 i = Outer.Num() - 1; i >= 0; --i)
	{
		const int32 bx = Outer[i] % N;
		const int32 by = Outer[i] / N;
		const bool bOnSide = (Side == 0 && bx == 0) || (Side == 1 && bx == N - 1) || (Side == 2 && by == 0) || (Side == 3 && by == N - 1);
		if (bOnSide && Rng.FRand() < 0.75f)
		{
			Set(Outer[i], EDistrict::Industrial);
			Outer.RemoveAt(i);
		}
	}
	TArray<int32> Rest = Ring2;
	Rest.Append(Outer);
	Set(Take(Rest, None), EDistrict::Construction);
	Set(Take(Rest, None), EDistrict::Construction);
	for (int32 Idx : Rest)
	{
		if (Rng.FRand() < 0.1f)
		{
			Set(Idx, EDistrict::Park);
		}
	}
}

void ADHCityGenerator::BuildMilitary(const FVector& C)
{
	// Fortified checkpoint: sandbag ring with a gate in every side, tents, watchtower, containers, high tier crates
	const float R = BlockSize * 0.42f;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const float Yaw = Side * 90.f;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		const FVector Right = FRotator(0.f, Yaw + 90.f, 0.f).Vector();
		AddBox(MilitaryISM, C + Dir * R + Right * (R * 0.55f) + FVector(0, 0, 75.f), FVector(120.f, R * 0.8f, 110.f), Yaw);
		AddBox(MilitaryISM, C + Dir * R - Right * (R * 0.55f) + FVector(0, 0, 75.f), FVector(120.f, R * 0.8f, 110.f), Yaw);
		// chicane of barriers in front of each gate (the middle stays open)
		for (int32 s = -1; s <= 1; s += 2)
		{
			AddProp(EDHProp::JerseyBarrier, C + Dir * (R + 330.f) + Right * (s * 520.f), Yaw);
		}
	}
	for (int32 t = 0; t < 4; ++t)
	{
		const FVector Off((t % 2 ? 1.f : -1.f) * 800.f, (t / 2 ? 1.f : -1.f) * 800.f, 0.f);
		AddBox(MilitaryISM, C + Off + FVector(0, 0, 170.f), FVector(500.f, 350.f, 300.f), 0.f);
		AddBox(MilitaryISM, C + Off + FVector(0, 0, 330.f), FVector(540.f, 390.f, 20.f), 0.f); // tent roof overhang
		AddLoot(C + Off + FVector(0.f, 320.f, 20.f), 0.f, EDHContainer::Military);
		AddProp(EDHProp::PlasticBarrel, C + Off + FVector(t % 2 ? 300.f : -300.f, -240.f, 20.f), Rng.FRandRange(0.f, 360.f));
	}
	// watchtower: pillar, platform with railing, roof on posts
	AddBox(MilitaryISM, C + FVector(0, 0, 400.f), FVector(250.f, 250.f, 800.f));
	AddBox(MetalISM, C + FVector(0, 0, 815.f), FVector(420.f, 420.f, 30.f));
	for (int32 k = 0; k < 4; ++k)
	{
		const FVector D = FRotator(0.f, k * 90.f, 0.f).Vector();
		AddBox(MetalISM, C + D * 200.f + FVector(0, 0, 880.f), FVector(20.f, 420.f, 100.f), k * 90.f);
		AddBox(MetalISM, C + FRotator(0.f, k * 90.f + 45.f, 0.f).Vector() * 270.f + FVector(0, 0, 960.f), FVector(14.f, 14.f, 260.f));
	}
	AddBox(MilitaryISM, C + FVector(0, 0, 1100.f), FVector(460.f, 460.f, 24.f));
	AddLoot(C + FVector(300.f, 0.f, 20.f), 0.f, EDHContainer::Military);
	AddLoot(C + FVector(-300.f, 0.f, 20.f), 0.f, EDHContainer::Medical);
	// armory workbench next to the watchtower
	WorkbenchSpots.Add(FTransform(FRotator::ZeroRotator, C + FVector(0.f, -650.f, 20.f)));
	// barracks containers with crates at their doors
	for (int32 s = -1; s <= 1; s += 2)
	{
		AddProp(EDHProp::Container, C + FVector(s * 1250.f, 0.f, 20.f), s > 0 ? 0.f : 180.f);
		AddLoot(C + FVector(s * 1030.f, 120.f, 20.f), 90.f, EDHContainer::Military);
	}
	// flag, antenna, water tank, ammunition and pallets
	AddProp(EDHProp::FlagStand, C + FVector(450.f, -300.f, 20.f), 0.f);
	AddBox(MetalISM, C + FVector(450.f, -300.f, 380.f), FVector(10.f, 10.f, 700.f));
	AddBox(MilitaryISM, C + FVector(450.f, -255.f, 640.f), FVector(4.f, 90.f, 120.f));
	AddProp(EDHProp::Antenna, C + FVector(-450.f, -300.f, 20.f), 0.f);
	AddProp(EDHProp::WaterTank, C + FVector(-1350.f, 1350.f, 20.f), 0.f);
	AddProp(EDHProp::BigBox, C + FVector(1350.f, 1300.f, 20.f), 0.f);
	AddProp(EDHProp::BigBox, C + FVector(1350.f, 1440.f, 20.f), 0.f);
	AddProp(EDHProp::BigBox, C + FVector(1350.f, 1370.f, 148.f), 8.f);
	AddProp(EDHProp::BigBox, C + FVector(1350.f, -1350.f, 20.f), 90.f);
	for (int32 m = 0; m < 3; ++m)
	{
		AddProp(EDHProp::Missile, C + FVector(1305.f + m * 45.f, -1350.f, 148.f), 90.f);
	}
	AddProp(EDHProp::PalletPile, C + FVector(-1350.f, -1350.f, 20.f), 15.f);
	AddProp(EDHProp::Box, C + FVector(-1350.f, -1060.f, 20.f), 30.f);
}

void ADHCityGenerator::BuildDowntown(float MinX, float MinY, float DistFromCenter)
{
	const float LotSize = BlockSize * 0.5f;
	for (int32 lx = 0; lx < 2; ++lx)
	{
		for (int32 ly = 0; ly < 2; ++ly)
		{
			const FVector LotCenter(MinX + LotSize * (lx + 0.5f), MinY + LotSize * (ly + 0.5f), 20.f);
			const float Roll = Rng.FRand();
			if (Roll < 0.12f)
			{
				// small plaza: planters, benches, a kiosk crate
				for (int32 k = 0; k < 4; ++k)
				{
					const FVector P = LotCenter + FRotator(0.f, k * 90.f + 45.f, 0.f).Vector() * 520.f;
					AddBox(ConcreteISM, P + FVector(0.f, 0.f, 25.f), FVector(200.f, 200.f, 50.f));
					AddProp(EDHProp::Bush, P + FVector(0.f, 0.f, 50.f), Rng.FRandRange(0.f, 360.f));
					AddBox(ConcreteISM, LotCenter + FRotator(0.f, k * 90.f, 0.f).Vector() * 520.f + FVector(0.f, 0.f, 22.f), FVector(60.f, 220.f, 45.f), k * 90.f);
				}
				AddLoot(LotCenter, Rng.FRandRange(0.f, 360.f), EDHContainer::Crate);
				continue;
			}
			// tower: taller towards the center, alley margin to the next lot
			const float Margin = Rng.FRandRange(220.f, 380.f);
			const FVector Size(LotSize - Margin * 2.f, LotSize - Margin * 2.f, Rng.FRandRange(1400.f, 2400.f) + (1.f - DistFromCenter) * Rng.FRandRange(0.f, 3500.f));
			UInstancedStaticMeshComponent* Target = Roll < 0.45f ? BuildingISM_A : (Roll < 0.75f ? BuildingISM_B : BuildingISM_C);
			const int32 NumLoot = Rng.RandRange(1, 2);
			if (BuildingModels.Num() > 0)
			{
				UStaticMesh* Model = BuildingModels[Rng.RandRange(0, BuildingModels.Num() - 1)];
				AddFitted(Model, LotCenter, Size, Rng.RandRange(0, 3) * 90.f);
				for (int32 n = 0; n < NumLoot; ++n)
				{
					const int32 Side = Rng.RandRange(0, 3);
					const FVector Dir = FRotator(0.f, Side * 90.f, 0.f).Vector();
					const FVector Right = FRotator(0.f, Side * 90.f + 90.f, 0.f).Vector();
					const float K = Rng.FRand();
					AddLoot(LotCenter + Dir * (Size.X * 0.5f + 90.f) + Right * Rng.FRandRange(-Size.X * 0.35f, Size.X * 0.35f), Side * 90.f,
						K < 0.12f ? EDHContainer::Medical : (K < 0.35f ? EDHContainer::Dumpster : EDHContainer::Crate));
				}
			}
			else
			{
				AddBoxBuilding(LotCenter, Size, 0.f, Target, NumLoot);
			}
			// collapsed corner / rubble pile on some buildings
			if (Rng.FRand() < 0.25f)
			{
				AddBox(DebrisISM, LotCenter + FVector(Size.X * 0.5f + 120.f, Rng.FRandRange(-300.f, 300.f), 40.f), FVector(240.f, 400.f, 120.f), Rng.FRandRange(0.f, 40.f));
			}
		}
	}
}

void ADHCityGenerator::BuildResidential(const FVector& C)
{
	// two strips of land, each a house at one end and a yard at the other
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	const float HalfB = BlockSize * 0.5f;
	for (int32 Strip = 0; Strip < 2; ++Strip)
	{
		const float Outward = Strip == 0 ? -1.f : 1.f;     // street side of this strip (local Y)
		const float SY = Outward * HalfB * 0.5f;
		const float End = Rng.RandBool() ? 1.f : -1.f;      // house end (local X)
		float HouseLen = 1700.f;
		const float Inset = 260.f;
		if (Kits.Num() > 0)
		{
			const FKit& Kit = Kits[Rng.RandRange(0, Kits.Num() - 1)];
			const FVector S = Kit.Bounds.GetSize();
			const float KitYaw = Yaw + (S.X >= S.Y ? 0.f : 90.f) + (Rng.RandBool() ? 180.f : 0.f);
			HouseLen = FMath::Max(S.X, S.Y);
			AddKit(Kit, Local(C, Yaw, End * (HalfB - Inset - HouseLen * 0.5f), SY), KitYaw);
			if (Rng.FRand() < 0.5f)
			{
				const float K = Rng.FRand();
				AddLoot(Local(C, Yaw, End * (HalfB - Inset - HouseLen - 90.f), SY + Rng.FRandRange(-400.f, 400.f)), Yaw + 90.f, K < 0.3f ? EDHContainer::Dumpster : EDHContainer::Crate);
			}
		}
		else
		{
			const FVector Size(Rng.FRandRange(1400.f, 1700.f), Rng.FRandRange(1100.f, 1500.f), Rng.FRandRange(600.f, 1100.f));
			HouseLen = Size.X;
			AddBoxBuilding(Local(C, Yaw, End * (HalfB - Inset - Size.X * 0.5f), SY), Size, Yaw, Rng.RandBool() ? BuildingISM_A : BuildingISM_C, Rng.RandRange(1, 2));
		}

		// the yard
		const float Far = -End * (HalfB - 150.f);
		const float Near = End * (HalfB - Inset - HouseLen - 150.f);
		const float YardMid = (Far + Near) * 0.5f;
		const float YardLen = FMath::Abs(Near - Far);
		auto YardX = [&](float t) { return YardMid + (Near - Far) * 0.5f * t; };   // t=-1 far end, t=1 house end
		if (YardLen < 500.f)
		{
			continue;
		}
		// hedge along the street
		for (float x = -YardLen * 0.5f + 80.f; x < YardLen * 0.5f - 80.f; x += 160.f)
		{
			if (Rng.FRand() < 0.7f)
			{
				AddProp(EDHProp::Bush, Local(C, Yaw, YardMid + x, SY + Outward * (HalfB * 0.5f - 230.f)), Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.85f, 1.1f));
			}
		}
		// middle: a car on the drive, sometimes a workbench garage instead
		if (Rng.FRand() < 0.08f && YardLen > 1200.f)
		{
			WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), Local(C, Yaw, YardX(0.f) - 115.f, SY - Outward * 200.f)));
		}
		else if (Rng.FRand() < 0.7f)
		{
			AddCar(Local(C, Yaw, YardX(0.f), SY + Rng.FRandRange(-250.f, 150.f), 90.f), Yaw + Rng.FRandRange(-12.f, 12.f) + (Rng.RandBool() ? 0.f : 180.f), Rng.FRand() < 0.2f ? 4.f : 0.f);
		}
		// far end: a shed or junk
		if (Rng.FRand() < 0.4f)
		{
			const FVector Shed = Local(C, Yaw, YardX(-0.75f), SY - Outward * 300.f);
			AddBox(BuildingISM_A, Shed + FVector(0.f, 0.f, 130.f), FVector(300.f, 260.f, 260.f), Yaw);
			AddLoot(Shed + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(0.f, Outward * 210.f, 0.f)), Yaw, EDHContainer::Crate);
		}
		else
		{
			const FVector Junk = Local(C, Yaw, YardX(-0.7f), SY);
			const float J = Rng.FRand();
			if (J < 0.35f)
			{
				AddProp(EDHProp::Couch, Junk, Yaw + Rng.FRandRange(-30.f, 30.f));
			}
			else if (J < 0.7f)
			{
				for (int32 t = 0; t < 3; ++t)
				{
					AddProp(EDHProp::Tyre, Junk + FVector(Rng.FRandRange(-20.f, 20.f), Rng.FRandRange(-20.f, 20.f), t * 24.f), Rng.FRandRange(0.f, 360.f));
				}
			}
			else
			{
				AddProp(EDHProp::PalletPile, Junk, Yaw + Rng.FRandRange(-20.f, 20.f));
			}
		}
		// house end: bins
		const FVector Bins = Local(C, Yaw, YardX(0.85f), SY - Outward * 500.f);
		AddProp(EDHProp::TrashCan, Bins, 0.f);
		AddProp(EDHProp::TrashCan, Bins + FRotator(0.f, Yaw + 90.f, 0.f).Vector() * 70.f, 30.f);
	}
}

void ADHCityGenerator::BuildIndustrial(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	// warehouse at the back
	if (UStaticMesh* const* WH = PropModels.Find(EDHProp::Warehouse))
	{
		AddFitted(*WH, P(-550.f, 900.f), FVector(2500.f, 1450.f, 0.f), Yaw);
	}
	else
	{
		AddBoxBuilding(P(-550.f, 900.f), FVector(2500.f, 1400.f, 900.f), Yaw, BuildingISM_B, 0);
	}
	AddLoot(P(-1250.f, 60.f), Yaw, EDHContainer::Crate);
	AddLoot(P(200.f, 60.f), Yaw, Rng.FRand() < 0.15f ? EDHContainer::Military : EDHContainer::Crate);
	AddLoot(P(1500.f, 1650.f), Yaw + 90.f, EDHContainer::Dumpster);
	// container yard at the front, two rows with gaps
	for (const float Row : { -1550.f, -650.f })
	{
		for (float X = -1700.f; X <= 1701.f; X += 485.f)
		{
			if (Rng.FRand() < 0.25f)
			{
				continue;
			}
			AddProp(EDHProp::Container, P(X, Row), Yaw + (Rng.RandBool() ? 0.f : 180.f) + Rng.FRandRange(-3.f, 3.f));
			if (Rng.FRand() < 0.3f)
			{
				AddProp(EDHProp::Container, P(X, Row, 280.f), Yaw + Rng.FRandRange(-4.f, 4.f));
			}
			if (Rng.FRand() < 0.18f)
			{
				AddLoot(P(X, Row > -1000.f ? -150.f : -1100.f), Yaw, EDHContainer::Crate);
			}
		}
	}
	// open corner: pallets, barrels, cable drums, sometimes a workbench
	AddProp(EDHProp::PalletPile, P(1200.f, 400.f), Yaw + Rng.FRandRange(-20.f, 20.f));
	AddProp(EDHProp::PalletPile, P(1500.f, 1250.f), Yaw + Rng.FRandRange(-20.f, 20.f));
	AddProp(EDHProp::CableRoll, P(1800.f, 300.f), 0.f);
	for (int32 b = 0; b < 4; ++b)
	{
		AddProp(Rng.RandBool() ? EDHProp::Barrel : EDHProp::PlasticBarrel, P(1700.f + (b % 2) * 75.f, 800.f + (b / 2) * 75.f), Rng.FRandRange(0.f, 360.f));
	}
	if (Rng.FRand() < 0.5f)
	{
		BarrelSpots.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), P(1100.f, -150.f)));
	}
	if (Rng.FRand() < 0.6f)
	{
		WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw + 90.f, 0.f), P(1350.f, 650.f)));
	}
}

void ADHCityGenerator::BuildConstruction(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	// unfinished concrete frame: slabs on pillars, the top storey only half poured
	const FVector Frame(-700.f, 500.f, 0.f);
	const FVector2D FrameSize(1800.f, 1500.f);
	const int32 Storeys = Rng.RandRange(2, 4);
	AddBox(ConcreteISM, P(Frame.X, Frame.Y, 35.f), FVector(FrameSize.X, FrameSize.Y, 30.f), Yaw);
	AddMapShape(P(Frame.X, Frame.Y), FrameSize, Yaw, MapFrame);
	for (int32 f = 1; f <= Storeys; ++f)
	{
		const bool bTop = f == Storeys;
		const float W = bTop ? FrameSize.X * 0.5f : FrameSize.X;
		AddBox(ConcreteISM, P(Frame.X - (FrameSize.X - W) * 0.5f, Frame.Y, 20.f + f * 380.f), FVector(W, FrameSize.Y, 30.f), Yaw);
	}
	for (int32 ix = 0; ix < 3; ++ix)
	{
		for (int32 iy = 0; iy < 3; ++iy)
		{
			const float X = Frame.X + (ix - 1) * (FrameSize.X * 0.5f - 40.f);
			const float Y = Frame.Y + (iy - 1) * (FrameSize.Y * 0.5f - 40.f);
			const float H = (ix == 2 ? Storeys - 1 : Storeys) * 380.f;
			AddBox(ConcreteISM, P(X, Y, 20.f + H * 0.5f), FVector(50.f, 50.f, H), Yaw);
			if (ix == 2 && Rng.FRand() < 0.6f)
			{
				// rebar sticking out of the unfinished pillars
				AddBox(MetalISM, P(X, Y, 20.f + H + 60.f), FVector(8.f, 8.f, 120.f), Yaw);
			}
		}
	}
	// scaffolding along the front, two levels
	for (int32 i = 0; i < 5; ++i)
	{
		for (int32 Level = 0; Level < 2; ++Level)
		{
			if (Level == 1 && Rng.FRand() < 0.3f)
			{
				continue;
			}
			AddProp(EDHProp::Scaffold, P(Frame.X - 620.f + i * 310.f, Frame.Y - FrameSize.Y * 0.5f - 90.f, 20.f + Level * 342.f), Yaw + 90.f);
		}
	}
	// the crane, site office, materials
	AddProp(EDHProp::Crane, P(1250.f, 1250.f), Yaw + 90.f * Rng.RandRange(0, 3));
	AddProp(EDHProp::Container, P(1450.f, -1450.f), Yaw + 90.f);
	AddProp(EDHProp::ConcreteMixer, P(600.f, -350.f), Yaw + Rng.FRandRange(0.f, 360.f));
	for (int32 k = 0; k < 3; ++k)
	{
		AddProp(EDHProp::CableRoll, P(1300.f + k * 230.f, -700.f + Rng.FRandRange(-40.f, 40.f)), Rng.FRandRange(0.f, 360.f));
	}
	AddProp(EDHProp::Planks, P(300.f, -1250.f), Yaw + Rng.FRandRange(-10.f, 10.f));
	AddProp(EDHProp::Planks, P(520.f, -1250.f), Yaw + Rng.FRandRange(-10.f, 10.f));
	AddProp(EDHProp::PalletPile, P(-300.f, -1300.f), Yaw + Rng.FRandRange(-20.f, 20.f));
	AddProp(EDHProp::PalletPile, P(-1600.f, -900.f), Yaw + Rng.FRandRange(-20.f, 20.f));
	AddBox(DebrisISM, P(-1300.f, -1500.f, 50.f), FVector(380.f, 300.f, 100.f), Yaw + Rng.FRandRange(-20.f, 20.f));
	// barriers along two street sides, with gaps
	for (int32 Edge = 0; Edge < 2; ++Edge)
	{
		for (float T = -1750.f; T <= 1750.f; T += 260.f)
		{
			if (FMath::Fmod(T + 1750.f, 1300.f) > 700.f)
			{
				continue;   // a gap every few barriers
			}
			if (Edge == 0)
			{
				AddProp(EDHProp::JerseyBarrier, P(T, -BlockSize * 0.5f + 200.f), Yaw + 90.f);
			}
			else
			{
				AddProp(EDHProp::JerseyBarrier, P(BlockSize * 0.5f - 200.f, T), Yaw);
			}
		}
	}
	AddLoot(P(-1300.f, -500.f), Yaw, EDHContainer::Crate);
	AddLoot(P(Frame.X, Frame.Y, 50.f), Yaw, EDHContainer::Crate);
	AddLoot(P(900.f, 150.f), Yaw, EDHContainer::Crate);
	AddLoot(P(-1650.f, -1650.f), Yaw, EDHContainer::Dumpster);
	if (Rng.FRand() < 0.5f)
	{
		WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), P(1250.f, -1050.f)));
	}
}

void ADHCityGenerator::BuildPark(const FVector& C)
{
	// lawns with a cross of paths, trees, a monument in the middle
	const float Lawn = (BlockSize - 500.f) * 0.5f - 180.f;
	const float Q = Lawn * 0.5f + 180.f;
	const int32 KioskQuad = Rng.FRand() < 0.5f ? Rng.RandRange(0, 3) : INDEX_NONE;
	for (int32 k = 0; k < 4; ++k)
	{
		const FVector Quad = C + FVector((k % 2 ? 1.f : -1.f) * Q, (k / 2 ? 1.f : -1.f) * Q, 22.f);
		AddBox(GrassISM, Quad, FVector(Lawn, Lawn, 4.f));
		TArray<FVector> Trees;
		if (k == KioskQuad)
		{
			// kiosk towards the outer corner of this lawn, its counter facing the park center
			const FVector Kiosk(Quad.X + (k % 2 ? 1.f : -1.f) * Lawn * 0.25f, Quad.Y + (k / 2 ? 1.f : -1.f) * Lawn * 0.25f, 24.f);
			AddBox(BuildingISM_C, Kiosk + FVector(0.f, 0.f, 140.f), FVector(300.f, 300.f, 280.f));
			AddBox(RedISM, Kiosk + FVector(0.f, 0.f, 290.f), FVector(360.f, 360.f, 20.f));
			const FVector ToCenter = FVector(C.X - Kiosk.X, C.Y - Kiosk.Y, 0.f).GetSafeNormal();
			AddLoot(Kiosk + ToCenter * 260.f, ToCenter.Rotation().Yaw, Rng.FRand() < 0.4f ? EDHContainer::Medical : EDHContainer::Crate);
			Trees.Add(Kiosk);   // keeps the trees clear of it
		}
		const int32 NumTrees = Rng.RandRange(3, 4);
		for (int32 Try = 0; Try < 20 && Trees.Num() < NumTrees; ++Try)
		{
			const FVector T = Quad + FVector(Rng.FRandRange(-Lawn * 0.4f, Lawn * 0.4f), Rng.FRandRange(-Lawn * 0.4f, Lawn * 0.4f), 2.f);
			bool bFree = true;
			for (const FVector& O : Trees)
			{
				bFree &= FVector::DistSquared2D(O, T) > FMath::Square(500.f);
			}
			if (bFree)
			{
				Trees.Add(T);
				AddTree(T, Rng.FRandRange(0.85f, 1.3f));
			}
		}
		// bushes along the paths
		for (int32 b = 0; b < 3; ++b)
		{
			const bool bAlongX = Rng.RandBool();
			const FVector Edge = bAlongX
				? FVector(Quad.X + Rng.FRandRange(-Lawn * 0.4f, Lawn * 0.4f), C.Y + (k / 2 ? 1.f : -1.f) * 280.f, 24.f)
				: FVector(C.X + (k % 2 ? 1.f : -1.f) * 280.f, Quad.Y + Rng.FRandRange(-Lawn * 0.4f, Lawn * 0.4f), 24.f);
			AddProp(EDHProp::Bush, Edge, Rng.FRandRange(0.f, 360.f), Rng.FRandRange(0.9f, 1.2f));
		}
		// a bench facing the path
		const float BenchYaw = (k % 2 ? 0.f : 180.f);
		const FVector Bench = FVector(C.X + (k % 2 ? 1.f : -1.f) * 300.f, Quad.Y, 20.f);
		AddBox(MetalISM, Bench + FVector(0.f, 0.f, 22.f), FVector(50.f, 180.f, 44.f), BenchYaw);
		AddBox(MetalISM, Bench + FRotator(0.f, BenchYaw, 0.f).Vector() * 25.f + FVector(0.f, 0.f, 70.f), FVector(8.f, 180.f, 50.f), BenchYaw);
		AddLamp(C + FVector((k % 2 ? 1.f : -1.f) * 230.f, (k / 2 ? 1.f : -1.f) * 900.f, 20.f), FVector((k % 2 ? -1.f : 1.f), 0.f, 0.f), Rng.FRand() < 0.15f);
	}
	// monument
	AddBox(ConcreteISM, C + FVector(0.f, 0.f, 80.f), FVector(420.f, 420.f, 120.f));
	AddBox(ConcreteISM, C + FVector(0.f, 0.f, 440.f), FVector(110.f, 110.f, 600.f));
	AddLoot(C + FVector(300.f, 0.f, 20.f), 90.f, EDHContainer::Crate);
}

void ADHCityGenerator::BuildHospital(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	AddBoxBuilding(P(0.f, 650.f), FVector(3200.f, 1700.f, 1500.f), Yaw, HospitalISM, 0);
	// red cross on the front, entrance canopy
	AddBox(RedISM, P(0.f, -206.f, 1150.f), FVector(320.f, 10.f, 100.f), Yaw);
	AddBox(RedISM, P(0.f, -206.f, 1150.f), FVector(100.f, 10.f, 320.f), Yaw);
	AddBox(ConcreteISM, P(0.f, -420.f, 400.f), FVector(1000.f, 440.f, 30.f), Yaw);
	AddBox(MetalISM, P(-450.f, -600.f, 210.f), FVector(30.f, 30.f, 380.f), Yaw);
	AddBox(MetalISM, P(450.f, -600.f, 210.f), FVector(30.f, 30.f, 380.f), Yaw);
	AddLoot(P(-300.f, -380.f), Yaw, EDHContainer::Medical);
	AddLoot(P(300.f, -380.f), Yaw, EDHContainer::Medical);
	AddLoot(P(1200.f, -400.f), Yaw, EDHContainer::Medical);
	// ambulances
	AddCar(P(-1150.f, -850.f, 90.f), Yaw + 90.f + Rng.FRandRange(-15.f, 15.f));
	AddCar(P(1300.f, -700.f, 90.f), Yaw + Rng.FRandRange(-30.f, 30.f), 0.f, Rng.FRand() < 0.3f);
	// triage tents
	for (int32 s = -1; s <= 1; s += 2)
	{
		const FVector Tent = P(s * 1150.f, -1450.f);
		AddBox(MilitaryISM, Tent + FVector(0.f, 0.f, 150.f), FVector(500.f, 350.f, 300.f), Yaw);
		AddBox(HospitalISM, Tent + FVector(0.f, 0.f, 310.f), FVector(540.f, 390.f, 20.f), Yaw);
		AddLoot(P(s * 1150.f, -1110.f), Yaw, EDHContainer::Medical);
	}
	AddProp(EDHProp::JerseyBarrier, P(-300.f, -1800.f), Yaw + 90.f);
	AddProp(EDHProp::JerseyBarrier, P(300.f, -1800.f), Yaw + 90.f);
	AddLoot(P(1700.f, 1700.f), Yaw, EDHContainer::Dumpster);
}

void ADHCityGenerator::BuildGasStation(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	// canopy over three pump islands
	AddBox(MetalISM, P(0.f, -1150.f, 545.f), FVector(1900.f, 1000.f, 50.f), Yaw);
	AddBox(RedISM, P(0.f, -1150.f, 545.f), FVector(1920.f, 1020.f, 26.f), Yaw);
	AddMapShape(P(0.f, -1150.f), FVector2D(1920.f, 1020.f), Yaw, MapFrame);
	for (int32 k = 0; k < 4; ++k)
	{
		AddBox(MetalISM, P((k % 2 ? 1.f : -1.f) * 800.f, -1150.f + (k / 2 ? 1.f : -1.f) * 350.f, 270.f), FVector(40.f, 40.f, 500.f), Yaw);
	}
	for (int32 i = -1; i <= 1; ++i)
	{
		const float X = i * 500.f;
		AddBox(ConcreteISM, P(X, -1150.f, 27.f), FVector(160.f, 420.f, 15.f), Yaw);
		AddBox(RedISM, P(X, -1150.f, 120.f), FVector(70.f, 110.f, 170.f), Yaw);
		AddProp(EDHProp::JerryCan, P(X + 60.f, -1350.f, 35.f), Yaw + Rng.FRandRange(-40.f, 40.f));
		if (Rng.FRand() < 0.5f)
		{
			AddCar(P(X + 250.f, -1150.f + Rng.FRandRange(-60.f, 60.f), 90.f), Yaw + 90.f + Rng.FRandRange(-6.f, 6.f));
		}
	}
	// the shop with an awning
	AddBox(BuildingISM_C, P(0.f, 1000.f, 245.f), FVector(1600.f, 900.f, 450.f), Yaw);
	AddBox(WindowISM, P(0.f, 548.f, 220.f), FVector(1300.f, 4.f, 200.f), Yaw);
	AddBox(RedISM, P(0.f, 450.f, 390.f), FVector(1600.f, 200.f, 20.f), Yaw);
	AddLoot(P(-500.f, 420.f), Yaw, EDHContainer::Crate);
	AddLoot(P(500.f, 420.f), Yaw, Rng.FRand() < 0.35f ? EDHContainer::Medical : EDHContainer::Crate);
	AddLoot(P(1300.f, 1650.f), Yaw, EDHContainer::Dumpster);
	// price sign at the corner
	AddBox(MetalISM, P(1750.f, -1800.f, 470.f), FVector(40.f, 40.f, 900.f), Yaw);
	AddBox(RedISM, P(1750.f, -1800.f, 1000.f), FVector(40.f, 400.f, 250.f), Yaw + 45.f);
	// fuel drums: these go off
	for (int32 b = 0; b < 4; ++b)
	{
		BarrelSpots.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), P(-1100.f + (b % 2) * 90.f, 650.f + (b / 2) * 90.f)));
	}
	BarrelSpots.Add(FTransform(FRotator::ZeroRotator, P(1050.f, -500.f)));
	// garage bench beside the shop
	WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), P(1150.f, 900.f)));
	// parking at the back
	AddCar(P(-1450.f, 1400.f, 90.f), Yaw + 90.f + Rng.FRandRange(-8.f, 8.f));
	if (Rng.RandBool())
	{
		AddCar(P(-950.f, 1450.f, 90.f), Yaw + 90.f + Rng.FRandRange(-8.f, 8.f), 0.f, Rng.FRand() < 0.25f);
	}
}

void ADHCityGenerator::BuildStreetFurniture(const FVector& C, EDistrict District)
{
	if (District == EDistrict::Military)
	{
		return;
	}
	const float HalfB = BlockSize * 0.5f;
	for (int32 Side = 0; Side < 4; ++Side)
	{
		const float SideYaw = Side * 90.f;
		const FVector Out = FRotator(0.f, SideYaw, 0.f).Vector();
		const FVector Along = FRotator(0.f, SideYaw + 90.f, 0.f).Vector();
		for (int32 n = 0; n < 4; ++n)
		{
			const float T = -HalfB * 0.75f + n * HalfB * 0.5f;
			const FVector Base = FVector(C.X, C.Y, 20.f) + Out * (HalfB - 70.f) + Along * T;
			const float R = Rng.FRand();
			if (R < 0.1f)
			{
				continue;   // knocked down long ago
			}
			AddLamp(Base, Out, R < 0.22f);
			if (Rng.FRand() < 0.25f)
			{
				AddProp(EDHProp::TrashCan, Base + Along * 90.f, Rng.FRandRange(0.f, 360.f));
			}
		}
		if (Rng.FRand() < 0.2f)
		{
			AddProp(EDHProp::ElectricBox, FVector(C.X, C.Y, 20.f) + Out * (HalfB - 95.f) + Along * Rng.FRandRange(-HalfB * 0.6f, HalfB * 0.6f), SideYaw);
		}
	}
}

void ADHCityGenerator::BuildStreets()
{
	const float Pitch = BlockSize + StreetWidth;
	const float Half = GetHalfExtent();
	const int32 Mid = GridSize / 2;
	auto Coord = [&](int32 i) { return -Half + StreetWidth * 0.5f + i * Pitch; };
	const float HalfSW = StreetWidth * 0.5f;

	// asphalt, center lines, player spawns along the outer ring
	for (int32 i = 0; i <= GridSize; ++i)
	{
		const float Co = Coord(i);
		AddBox(RoadISM, FVector(Co, 0.f, 1.f), FVector(StreetWidth, Half * 2.f, 2.f));
		AddBox(RoadISM, FVector(0.f, Co, 1.f), FVector(Half * 2.f, StreetWidth, 2.f));
		for (float D = -Half; D < Half; D += 600.f)
		{
			AddBox(LineISM, FVector(Co, D, 2.5f), FVector(15.f, 250.f, 1.f));
			AddBox(LineISM, FVector(D, Co, 2.5f), FVector(250.f, 15.f, 1.f));
		}
		for (int32 j = 0; j <= GridSize; ++j)
		{
			const bool bOuter = i == 0 || i == GridSize || j == 0 || j == GridSize;
			if (bOuter && (i + j) % 2 == 0)
			{
				PlayerSpawnSpots.Add(FVector(Co, Coord(j), 120.f));
				ClearSpots.Add(FVector(Co, Coord(j), 0.f));   // no wreck on top of a fresh spawn
			}
		}
	}
	// zebra crossings around downtown
	for (int32 i = FMath::Max(0, Mid - 1); i <= FMath::Min(GridSize, Mid + 2); ++i)
	{
		for (int32 j = FMath::Max(0, Mid - 1); j <= FMath::Min(GridSize, Mid + 2); ++j)
		{
			const FVector X(Coord(i), Coord(j), 2.6f);
			for (int32 Dir = 0; Dir < 4; ++Dir)
			{
				const FVector Fwd = FRotator(0.f, Dir * 90.f, 0.f).Vector();
				const FVector Across = FRotator(0.f, Dir * 90.f + 90.f, 0.f).Vector();
				for (float A = -HalfSW + 110.f; A <= HalfSW - 110.f; A += 120.f)
				{
					AddBox(CrosswalkISM, X + Fwd * (HalfSW + 300.f) + Across * A, FVector(380.f, 55.f, 1.f), Dir * 90.f);
				}
			}
		}
	}
	// patched / broken asphalt
	for (int32 n = 0; n < GridSize * 9; ++n)
	{
		const float Co = Coord(Rng.RandRange(0, GridSize));
		const float Along = Rng.FRandRange(-Half, Half);
		const float Lane = Rng.FRandRange(-HalfSW * 0.8f, HalfSW * 0.8f);
		const bool bAlongY = Rng.RandBool();
		const FVector Pos = bAlongY ? FVector(Co + Lane, Along, 2.2f) : FVector(Along, Co + Lane, 2.2f);
		AddBox(PatchISM, Pos, FVector(Rng.FRandRange(150.f, 500.f), Rng.FRandRange(120.f, 380.f), 1.f), Rng.FRandRange(0.f, 180.f));
	}

	// roadblocks: checkpoints on the streets that lead to the military base, random barricades elsewhere;
	// every one leaves a gap wide enough for a car (and the horde)
	auto Barricade = [&](bool bAlongY, float LineCo, float AlongPos, bool bCheckpoint)
	{
		const float BarrierYaw = bAlongY ? 90.f : 0.f;   // long side across the road
		auto At = [&](float Across, float AlongOff) { return bAlongY ? FVector(LineCo + Across, AlongPos + AlongOff, 0.f) : FVector(AlongPos + AlongOff, LineCo + Across, 0.f); };
		if (bCheckpoint)
		{
			for (int32 s = -1; s <= 1; s += 2)
			{
				for (int32 n = 0; n < 2; ++n)
				{
					AddProp(EDHProp::JerseyBarrier, At(s * (HalfSW - 123.f - n * 246.f), Rng.FRandRange(-15.f, 15.f)), BarrierYaw + Rng.FRandRange(-4.f, 4.f));
				}
				AddBox(MilitaryISM, At(s * (HalfSW - 150.f), 260.f) + FVector(0.f, 0.f, 50.f), bAlongY ? FVector(300.f, 120.f, 100.f) : FVector(120.f, 300.f, 100.f));
			}
			ClearSpots.Add(At(0.f, 0.f));
			return;
		}
		const float Gap = Rng.RandBool() ? 1.f : -1.f;
		for (int32 n = 0; n < 3; ++n)
		{
			AddProp(EDHProp::JerseyBarrier, At(Gap * (HalfSW - 123.f - n * 246.f), Rng.FRandRange(-40.f, 40.f)), BarrierYaw + Rng.FRandRange(-12.f, 12.f));
		}
		for (int32 t = 0; t < 2; ++t)
		{
			AddProp(EDHProp::Tyre, At(Gap * (HalfSW - 200.f), -200.f) + FVector(Rng.FRandRange(-30.f, 30.f), Rng.FRandRange(-30.f, 30.f), t * 24.f), Rng.FRandRange(0.f, 360.f));
		}
		ClearSpots.Add(At(-Gap * (HalfSW - 330.f), 0.f));
	};
	for (int32 i = 0; i <= GridSize; ++i)
	{
		for (int32 k = 0; k < GridSize; ++k)
		{
			for (int32 Axis = 0; Axis < 2; ++Axis)
			{
				const bool bAlongY = Axis == 0;
				const bool bInner = i == Mid || i == Mid + 1;
				const bool bApproach = bInner && (k == Mid - 1 || k == Mid + 1);
				if (bApproach)
				{
					// checkpoint near the base end of the segment
					const float BaseEnd = k < Mid ? Coord(k + 1) - HalfSW - 500.f : Coord(k) + HalfSW + 500.f;
					Barricade(bAlongY, Coord(i), BaseEnd, true);
				}
				else if (Rng.FRand() < 0.1f)
				{
					const float SegMid = (Coord(k) + Coord(k + 1)) * 0.5f;
					Barricade(bAlongY, Coord(i), SegMid + Rng.FRandRange(-BlockSize * 0.3f, BlockSize * 0.3f), false);
				}
			}
		}
	}

	// wrecked cars and barriers on the streets (cover for PvP, obstacles for the horde)
	auto IsClear = [&](const FVector& Pos)
	{
		for (const FVector& S : ClearSpots)
		{
			if (FVector::DistSquared2D(S, Pos) < FMath::Square(700.f))
			{
				return false;
			}
		}
		return true;
	};
	for (int32 i = 0; i <= GridSize; ++i)
	{
		const float Co = Coord(i);
		for (int32 n = 0; n < GridSize * 2; ++n)
		{
			const bool bAlongY = Rng.RandBool();
			const float Along = Rng.FRandRange(-Half + 600.f, Half - 600.f);
			const float Lane = Rng.FRandRange(-StreetWidth * 0.3f, StreetWidth * 0.3f);
			const FVector Pos = bAlongY ? FVector(Co + Lane, Along, 70.f) : FVector(Along, Co + Lane, 70.f);
			const float Yaw = (bAlongY ? 90.f : 0.f) + Rng.FRandRange(-35.f, 35.f);
			const float Kind = Rng.FRand();
			const float Damage = Rng.FRand();
			if (!IsClear(Pos))
			{
				continue;
			}
			if (Kind < 0.8f)
			{
				const bool bFlip = Damage < 0.12f;
				AddCar(Pos, Yaw, (!bFlip && Damage < 0.45f) ? Rng.FRandRange(-9.f, 9.f) : 0.f, bFlip);
				if (Rng.FRand() < 0.2f)
				{
					// a fuel barrel beside the wreck
					const FVector Side = FRotator(0.f, Yaw + 90.f, 0.f).Vector() * (Rng.RandBool() ? 210.f : -210.f);
					BarrelSpots.Add(FTransform(FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f), FVector(Pos.X, Pos.Y, 0.f) + Side));
				}
				if (!bFlip && Rng.FRand() < 0.35f)
				{
					const FVector Back = FRotator(0.f, Yaw, 0.f).Vector() * -275.f;
					AddLoot(FVector(Pos.X, Pos.Y, 0.f) + Back, Yaw, EDHContainer::CarTrunk);
				}
			}
			else
			{
				AddBox(DebrisISM, Pos + FVector(0.f, 0.f, -20.f), FVector(80.f, 300.f, 100.f), Yaw); // concrete barrier
			}
		}
	}
	// pile-ups at a few intersections
	for (int32 n = 0; n < 4; ++n)
	{
		const int32 i = Rng.RandRange(0, GridSize);
		const int32 j = Rng.RandRange(0, GridSize);
		const FVector X(Coord(i), Coord(j), 70.f);
		if (!IsClear(X) || (FMath::Abs(i - Mid) <= 1 && FMath::Abs(j - Mid) <= 1))
		{
			continue;
		}
		const float Base = Rng.FRandRange(0.f, 360.f);
		for (int32 c = 0; c < 3; ++c)
		{
			const FVector Off = FRotator(0.f, Base + c * 120.f, 0.f).Vector() * 300.f;
			AddCar(X + Off, Base + c * 120.f + Rng.FRandRange(60.f, 120.f), Rng.FRandRange(-6.f, 6.f), c == 2 && Rng.FRand() < 0.5f);
		}
		AddBox(DebrisISM, X + FVector(0.f, 0.f, -40.f), FVector(260.f, 200.f, 60.f), Base);
	}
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
	for (UInstancedStaticMeshComponent* ISM : { GroundISM, RoadISM, PatchISM, LineISM, CrosswalkISM, SidewalkISM, GrassISM, BuildingISM_A, BuildingISM_B, BuildingISM_C, HospitalISM,
		WindowISM, CarISM, DebrisISM, ConcreteISM, MilitaryISM, MetalISM, RedISM, LightISM, PropISM, RampISM })
	{
		ISM->SetStaticMesh(Cube);
	}
	TrunkISM->SetStaticMesh(DHAssets::Mesh(EDHShape::Cylinder));
	CrownISM->SetStaticMesh(DHAssets::Mesh(EDHShape::Sphere));
	DHAssets::Tint(GroundISM,     FLinearColor(0.20f, 0.22f, 0.15f));
	DHAssets::Tint(RoadISM,       FLinearColor(0.06f, 0.06f, 0.065f));
	DHAssets::Tint(PatchISM,      FLinearColor(0.035f, 0.035f, 0.04f));
	DHAssets::Tint(LineISM,       FLinearColor(0.55f, 0.50f, 0.30f));
	DHAssets::Tint(CrosswalkISM,  FLinearColor(0.62f, 0.62f, 0.58f));
	DHAssets::Tint(SidewalkISM,   FLinearColor(0.32f, 0.31f, 0.29f));
	DHAssets::Tint(GrassISM,      FLinearColor(0.11f, 0.17f, 0.06f));
	DHAssets::Tint(BuildingISM_A, FLinearColor(0.38f, 0.30f, 0.24f));
	DHAssets::Tint(BuildingISM_B, FLinearColor(0.30f, 0.31f, 0.33f));
	DHAssets::Tint(BuildingISM_C, FLinearColor(0.42f, 0.40f, 0.34f));
	DHAssets::Tint(HospitalISM,   FLinearColor(0.66f, 0.66f, 0.62f));
	DHAssets::Tint(WindowISM,     FLinearColor(0.03f, 0.035f, 0.04f));
	DHAssets::Tint(CarISM,        FLinearColor(0.25f, 0.12f, 0.08f)); // rusted wrecks
	DHAssets::Tint(DebrisISM,     FLinearColor(0.45f, 0.45f, 0.42f));
	DHAssets::Tint(ConcreteISM,   FLinearColor(0.50f, 0.49f, 0.46f));
	DHAssets::Tint(MilitaryISM,   FLinearColor(0.40f, 0.36f, 0.24f));
	DHAssets::Tint(MetalISM,      FLinearColor(0.10f, 0.10f, 0.11f));
	DHAssets::Tint(RedISM,        FLinearColor(0.55f, 0.06f, 0.05f));
	DHAssets::Tint(LightISM,      FLinearColor(1.00f, 0.92f, 0.75f));
	DHAssets::Tint(TrunkISM,      FLinearColor(0.20f, 0.13f, 0.07f));
	DHAssets::Tint(CrownISM,      FLinearColor(0.09f, 0.17f, 0.05f));
	DHAssets::Tint(PropISM,       FLinearColor(0.35f, 0.31f, 0.26f));

	// Custom models from Project Settings > Dead Hour Assets (optional)
	const UDHAssetSettings* Settings = UDHAssetSettings::Get();
	BuildingModels.Reset();
	CarModels.Reset();
	PropModels.Reset();
	for (const TSoftObjectPtr<UStaticMesh>& M : Settings->BuildingMeshes)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(M)) BuildingModels.Add(Loaded);
	}
	for (const TSoftObjectPtr<UStaticMesh>& M : Settings->CarMeshes)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(M)) CarModels.Add(Loaded);
	}
	for (const TPair<EDHProp, TSoftObjectPtr<UStaticMesh>>& Pair : Settings->PropMeshes)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(Pair.Value)) PropModels.Add(Pair.Key, Loaded);
	}
	LoadKits();

	Rng.Initialize(Seed);
	LootSpots.Reset();
	PlayerSpawnSpots.Reset();
	WorkbenchSpots.Reset();
	BarrelSpots.Reset();
	InteriorFloors.Reset();
	HouseSpots.Reset();
	ClearSpots.Reset();
	MapShapes.Reset();

	const float Pitch = BlockSize + StreetWidth;
	const float Half = GetHalfExtent();
	const int32 Mid = GridSize / 2;

	// Ground (big enough for the horde to gather outside the city)
	AddBox(GroundISM, FVector(0.f, 0.f, -50.f), FVector(Half * 2.f + 16000.f, Half * 2.f + 16000.f, 100.f));

	AssignDistricts();
	for (int32 bx = 0; bx < GridSize; ++bx)
	{
		for (int32 by = 0; by < GridSize; ++by)
		{
			const float MinX = -Half + StreetWidth + bx * Pitch;
			const float MinY = -Half + StreetWidth + by * Pitch;
			const FVector BlockCenter(MinX + BlockSize * 0.5f, MinY + BlockSize * 0.5f, 0.f);
			const float DistFromCenter = FVector2D(bx - Mid, by - Mid).Size() / FMath::Max(1, Mid);
			const EDistrict District = (EDistrict)BlockDistricts[by * GridSize + bx];

			// sidewalk slab
			AddBox(SidewalkISM, BlockCenter + FVector(0.f, 0.f, 10.f), FVector(BlockSize, BlockSize, 20.f));
			switch (District)
			{
			case EDistrict::Military:     BuildMilitary(BlockCenter); break;
			case EDistrict::Downtown:     BuildDowntown(MinX, MinY, DistFromCenter); break;
			case EDistrict::Residential:  BuildResidential(BlockCenter); break;
			case EDistrict::Industrial:   BuildIndustrial(BlockCenter); break;
			case EDistrict::Construction: BuildConstruction(BlockCenter); break;
			case EDistrict::Park:         BuildPark(BlockCenter); break;
			case EDistrict::Hospital:     BuildHospital(BlockCenter); break;
			case EDistrict::GasStation:   BuildGasStation(BlockCenter); break;
			}
			BuildStreetFurniture(BlockCenter, District);
		}
	}
	BuildStreets();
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

void ADHCityGenerator::SpawnInteriorLoot()
{
	if (!HasAuthority())
	{
		return;
	}
	FRandomStream R(Seed * 7 + 13);
	UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHInteriorLoot), false);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	int32 Spawned = 0;
	for (const FFloorSpot& Floor : InteriorFloors)
	{
		TArray<FVector> Placed;
		for (int32 Try = 0; Try < 30 && Placed.Num() < Floor.Count; ++Try)
		{
			const FVector LocalP(R.FRandRange(-1.f, 1.f) * FMath::Max(0.f, Floor.Half.X - 90.f), R.FRandRange(-1.f, 1.f) * FMath::Max(0.f, Floor.Half.Y - 90.f), 0.f);
			const FVector P = Floor.Xform.TransformPosition(LocalP);
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 150.f), P - FVector(0.f, 0.f, 40.f), ECC_Visibility, Params))
			{
				continue;
			}
			if (FMath::Abs(Hit.ImpactPoint.Z - P.Z) > 15.f)
			{
				continue;   // a hole, the stairs, or something standing there
			}
			const FVector Center = Hit.ImpactPoint + FVector(0.f, 0.f, 80.f);
			if (World->OverlapAnyTestByObjectType(Center, Floor.Xform.GetRotation(), Objects, FCollisionShape::MakeBox(FVector(65.f, 65.f, 60.f)), Params))
			{
				continue;   // too close to a wall or furniture
			}
			bool bNear = false;
			for (const FVector& Q : Placed)
			{
				bNear |= FVector::DistSquared(Q, Hit.ImpactPoint) < FMath::Square(280.f);
			}
			if (bNear)
			{
				continue;
			}
			Placed.Add(Hit.ImpactPoint);
			const float K = R.FRand();
			const EDHContainer Kind = K < 0.22f ? EDHContainer::Medical : (K < 0.3f ? EDHContainer::Military : EDHContainer::Crate);
			const float Yaw = Floor.Xform.Rotator().Yaw + 90.f * R.RandRange(0, 3);
			ADHLootContainer::SpawnContainer(World, Kind, FTransform(FRotator(0.f, Yaw, 0.f), Hit.ImpactPoint + FVector(0.f, 0.f, LootHalfHeight(Kind) + 1.f)));
			++Spawned;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("City: %d houses, %d floors, %d containers inside"), HouseSpots.Num(), InteriorFloors.Num(), Spawned);
}
