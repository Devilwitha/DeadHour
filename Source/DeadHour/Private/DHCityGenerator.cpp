#include "DHCityGenerator.h"

#include "DHEnvironment.h"
#include "DHLootContainer.h"
#include "DHWorkbench.h"
#include "DHTrader.h"
#include "DHBarrel.h"
#include "DHFire.h"
#include "DHTypes.h"
#include "DHAssetSettings.h"
#include "DHGameState.h"
#include "Components/SpotLightComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Engine/StaticMesh.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/CollisionProfile.h"
#include "Engine/InheritableComponentHandler.h"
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
		case EDHProp::Shelf:           return FVector(45.f, 200.f, 185.f);
		case EDHProp::Chair:           return FVector(82.f, 80.f, 115.f);
		case EDHProp::Bed:             return FVector(113.f, 213.f, 107.f);
		case EDHProp::Chest:           return FVector(88.f, 132.f, 92.f);
		case EDHProp::Cooler:          return FVector(86.f, 53.f, 47.f);
		case EDHProp::AmmoCrate:       return FVector(42.f, 72.f, 22.f);
		case EDHProp::AirConditioner:  return FVector(138.f, 80.f, 75.f);
		case EDHProp::Parasol:         return FVector(270.f, 270.f, 333.f);
		case EDHProp::Searchlight:     return FVector(290.f, 290.f, 779.f);
		case EDHProp::StreetLight:     return FVector(60.f, 200.f, 700.f);
		case EDHProp::Sign:            return FVector(272.f, 48.f, 90.f);
		case EDHProp::Workbench:       return FVector(68.f, 178.f, 126.f);
		case EDHProp::Desk:            return FVector(106.f, 224.f, 118.f);
		case EDHProp::Cabinet:         return FVector(75.f, 239.f, 174.f);
		}
		return FVector(100.f);
	}

	/** How a kind of set dressing is placed and drawn. */
	struct FPropTraits
	{
		/** Placed by the model's origin (wall pieces hang from it) instead of its bottom center. */
		bool bOrigin = false;
		bool bCollision = true;
		bool bShadow = true;
		/** Not drawn beyond this (cm), 0 = always. */
		float Cull = 0.f;
	};
	FPropTraits Traits(EDHProp Prop)
	{
		FPropTraits T;
		switch (Prop)
		{
		case EDHProp::BladeSign:
		case EDHProp::Awning:       T.bOrigin = true; T.bCollision = false; T.Cull = 14000.f; break;
		case EDHProp::WallVent:     T.bOrigin = true; T.bCollision = false; T.Cull = 9000.f; break;
		case EDHProp::DownPipe:     T.bOrigin = true; T.bCollision = false; T.bShadow = false; T.Cull = 9000.f; break;
		case EDHProp::OverheadWire: T.bOrigin = true; T.bCollision = false; T.bShadow = false; T.Cull = 12000.f; break;
		case EDHProp::HangingLamp:  T.bOrigin = true; T.bCollision = false; T.bShadow = false; T.Cull = 6000.f; break;
		case EDHProp::Trash:
		case EDHProp::Cardboard:    T.bCollision = false; T.bShadow = false; T.Cull = 7000.f; break;
		case EDHProp::Fence:
		case EDHProp::RoofStand:    T.bOrigin = true; T.Cull = 15000.f; break;
		case EDHProp::RoofVent:     T.Cull = 20000.f; break;
		case EDHProp::Smoke:        T.bOrigin = true; T.bCollision = false; T.bShadow = false; break;
		case EDHProp::Mountain:
		case EDHProp::Skyscraper:   T.bCollision = false; T.bShadow = false; break;
		case EDHProp::Tree:         T.Cull = 45000.f; break;
		case EDHProp::Bush:         T.Cull = 18000.f; break;
		default: break;
		}
		return T;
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
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // clients turn it on once the city stands (street lights)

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
	// walk-in buildings: walkable slabs under the floor tiles and the stair ramps (hidden), steps, landings
	SlabISM       = MakeISM(TEXT("WalkInSlabs"), true);
	SlabISM->SetHiddenInGame(true);
	SlabISM->SetCastShadow(false);
	StepISM       = MakeISM(TEXT("WalkInSteps"), false);
	StepISM->SetCastShadow(true);
	FloorISM      = MakeISM(TEXT("WalkInFloors"), true);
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
	DOREPLIFETIME(ADHCityGenerator, bArena);
	DOREPLIFETIME(ADHCityGenerator, ArenaMap);
	DOREPLIFETIME(ADHCityGenerator, bCampaign);
	DOREPLIFETIME(ADHCityGenerator, CampaignId);
	DOREPLIFETIME(ADHCityGenerator, ChapterId);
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

bool ADHCityGenerator::FindWalkIn(int32 Index, FVector& OutCenter, float& OutYaw, FVector& OutSize) const
{
	if (!WalkIns.IsValidIndex(Index))
	{
		return false;
	}
	OutCenter = WalkIns[Index].Xform.GetLocation();
	OutYaw = WalkIns[Index].Xform.Rotator().Yaw;
	OutSize = WalkIns[Index].Size;
	return true;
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
	ApplyMaterialSwaps(ISM);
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
	if (UStaticMesh* const Picked = PickPropModel(Prop, Location))
	{
		UStaticMesh* const* Model = &Picked;
		const FBox Bounds = (*Model)->GetBoundingBox();
		if (Prop == EDHProp::Shelf && Bounds.GetSize().Z < 60.f)
		{
			// a wall board: stack four of them between two uprights
			const FVector Size = PropSize(Prop) * Scale;
			const FVector BoardScale(Size.X / FMath::Max(1.f, Bounds.GetSize().X), Scale, Scale);
			const FVector Top(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Max.Z);
			for (const float H : { 40.f, 85.f, 130.f, 175.f })
			{
				GetCustomISM(*Model)->AddInstance(FTransform(FQuat::Identity, -Top * BoardScale, BoardScale) * FTransform(Rot, Location + Rot.RotateVector(FVector(0.f, 0.f, H * Scale))), true);
			}
			const float HalfLen = Bounds.GetSize().Y * Scale * 0.5f + 2.f;
			for (const float Side : { -1.f, 1.f })
			{
				PropISM->AddInstance(FTransform(Rot, Location + Rot.RotateVector(FVector(0.f, Side * HalfLen, Size.Z * 0.5f)), FVector(Size.X, 4.f, Size.Z) / 100.f), true);
			}
			return;
		}
		// flags and cranes stand on their pivot (the pole / the mast), wall pieces hang from it, everything else
		// stands on its bounds' center
		const FPropTraits T = Traits(Prop);
		const bool bPivot = Prop == EDHProp::Flag || Prop == EDHProp::Crane;
		const FVector Anchor = T.bOrigin ? FVector::ZeroVector : bPivot ? FVector(0.f, 0.f, Bounds.Min.Z) : FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
		const FTransform Fit(FQuat::Identity, -Anchor * Scale, FVector(Scale));
		GetDecoISM(*Model, T.bCollision, T.bShadow, T.Cull)->AddInstance(Fit * FTransform(Rot, Location), true);
		if (Prop == EDHProp::Container || Prop == EDHProp::Warehouse || Prop == EDHProp::WaterTank)
		{
			const FVector Size = Bounds.GetSize() * Scale;
			AddMapShape(Location, FVector2D(Size.X, Size.Y), Yaw, MapIndustrial);
		}
		return;
	}
	if (Prop >= EDHProp::BladeSign)
	{
		return;   // dressing has no stand-in: without its models it is left out
	}
	const FVector Size = PropSize(Prop) * Scale;
	if (Prop == EDHProp::Container || Prop == EDHProp::Warehouse || Prop == EDHProp::WaterTank)
	{
		AddMapShape(Location, FVector2D(Size.X, Size.Y), Yaw, MapIndustrial);
	}
	UInstancedStaticMeshComponent* ISM = Prop == EDHProp::Bush ? CrownISM : (Prop == EDHProp::LampHead ? LightISM : PropISM);
	ISM->AddInstance(FTransform(Rot, Location + Rot.RotateVector(FVector(0.f, 0.f, Size.Z * 0.5f)), Size / 100.f), true);
}

void ADHCityGenerator::AddCar(const FVector& Center, float Yaw, float Tilt, bool bFlip, FRandomStream* Stream)
{
	FRandomStream& Pick = Stream ? *Stream : Rng;
	const FVector Bottom = Center - FVector(0.f, 0.f, 70.f);
	const FRotator Rot(0.f, Yaw, bFlip ? 180.f : Tilt);
	if (CarKits.Num() > 0)
	{
		// vehicle Blueprints point along +Y: turn them onto +X, bottom on the street
		const FKit& Kit = CarKits[Pick.RandRange(0, CarKits.Num() - 1)];
		const FVector Mid = Kit.Bounds.GetCenter();
		const float Height = Kit.Bounds.GetSize().Z;
		const FTransform Place = FTransform(FVector(-Mid.X, -Mid.Y, -Kit.Bounds.Min.Z)) * FTransform(FRotator(0.f, -90.f, 0.f))
			* FTransform(Rot, Bottom + FVector(0.f, 0.f, bFlip ? Height : 0.f));
		for (const FKitPart& Part : Kit.Parts)
		{
			GetCustomISM(Part.Mesh, Part.Template)->AddInstance(Part.Xform * Place, true);
		}
		return;
	}
	if (CarModels.Num() > 0)
	{
		UStaticMesh* Model = CarModels[Pick.RandRange(0, CarModels.Num() - 1)];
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
	// about two in five still work. Picked by place, not by Rng: drawing from Rng here would move everything
	// generated after it, and a seed would no longer give the same city.
	if (GetTypeHash(FIntVector(FMath::RoundToInt(Base.X), FMath::RoundToInt(Base.Y), Seed)) % 5 < 2)
	{
		LampLights.Add(Base + Out * 150.f + FVector(0.f, 0.f, 615.f));
	}
}

void ADHCityGenerator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!GS || !PC || !PC->PlayerCameraManager || LampLights.Num() == 0)
	{
		return;
	}
	if (LampPool.Num() == 0)
	{
		// sodium-orange cones straight down, no shadows (cheap enough for phones)
		const int32 Count = (PLATFORM_ANDROID || PLATFORM_IOS) ? 6 : 14;
		for (int32 i = 0; i < Count; ++i)
		{
			USpotLightComponent* Light = NewObject<USpotLightComponent>(this);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetCastShadows(false);
			Light->SetInnerConeAngle(25.f);
			Light->SetOuterConeAngle(58.f);
			Light->SetAttenuationRadius(2000.f);
			Light->SetLightColor(FLinearColor(1.f, 0.68f, 0.38f));
			Light->SetIntensity(0.f);
			Light->SetVisibility(false);
			Light->RegisterComponent();
			Light->SetWorldRotation(FRotator(-90.f, 0.f, 0.f));
			LampPool.Add(Light);
			LampPoolIndex.Add(INDEX_NONE);
		}
	}
	// on in the dusk after 18:30, off at dawn
	const float T = GS->TimeOfDay;
	const float On = T >= 12.f ? FMath::Clamp((T - 18.5f) / 0.75f, 0.f, 1.f) : FMath::Clamp((5.5f - T) / 0.75f, 0.f, 1.f);
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	LampAssignTimer -= DeltaSeconds;
	if (On <= 0.f)
	{
		for (int32 i = 0; i < LampPool.Num(); ++i)
		{
			LampPool[i]->SetVisibility(false);
			LampPoolIndex[i] = INDEX_NONE;
		}
		return;
	}
	if (LampAssignTimer <= 0.f)
	{
		LampAssignTimer = 0.5f;
		// the nearest working lamps get the lights
		TArray<TPair<float, int32>> Near;
		for (int32 i = 0; i < LampLights.Num(); ++i)
		{
			const float D = FVector::DistSquared2D(LampLights[i], Cam);
			if (D < FMath::Square(7000.f))
			{
				Near.Add({ D, i });
			}
		}
		Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
		for (int32 i = 0; i < LampPool.Num(); ++i)
		{
			LampPoolIndex[i] = i < Near.Num() ? Near[i].Value : INDEX_NONE;
			LampPool[i]->SetVisibility(LampPoolIndex[i] != INDEX_NONE);
			if (LampPoolIndex[i] != INDEX_NONE)
			{
				LampPool[i]->SetWorldLocation(LampLights[LampPoolIndex[i]]);
			}
		}
	}
	// the farthest of them fade out, so a light hopping to a nearer lamp is not seen; some lamps flicker
	float Farthest = 1.f;
	for (const int32 Index : LampPoolIndex)
	{
		Farthest = Index != INDEX_NONE ? FMath::Max(Farthest, FVector::Dist2D(LampLights[Index], Cam)) : Farthest;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < LampPool.Num(); ++i)
	{
		const int32 Index = LampPoolIndex[i];
		if (Index == INDEX_NONE)
		{
			continue;
		}
		const float Dist = FVector::Dist2D(LampLights[Index], Cam);
		const float Edge = LampPoolIndex.Last() != INDEX_NONE ? FMath::Clamp((Farthest - Dist) / (Farthest * 0.25f), 0.f, 1.f) : 1.f;
		const uint32 Hash = GetTypeHash(LampLights[Index]);
		float Flicker = 1.f;
		if (Hash % 6 == 0)
		{
			Flicker = FMath::PerlinNoise1D(Now * 2.3f + (Hash % 97)) > 0.28f ? 0.12f : 1.f;
		}
		LampPool[i]->SetIntensity(On * Edge * Flicker * 60000.f);
	}
}

void ADHCityGenerator::AddTree(const FVector& Base, float Size)
{
	const float Turn = Rng.FRandRange(0.f, 360.f);
	const float OffYaw = Rng.FRandRange(0.f, 360.f);
	if (PickPropModel(EDHProp::Tree, Base))
	{
		AddProp(EDHProp::Tree, Base, Turn, 0.42f * Size);
		return;
	}
	const float Trunk = 300.f * Size;
	TrunkISM->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0.f, 0.f, Trunk * 0.5f), FVector(0.32f, 0.32f, Trunk / 100.f) * FVector(Size, Size, 1.f)), true);
	CrownISM->AddInstance(FTransform(FRotator(0.f, Turn, 0.f), Base + FVector(0.f, 0.f, Trunk + 90.f * Size), FVector(3.6f, 3.2f, 2.8f) * Size), true);
	const FVector Off = FRotator(0.f, OffYaw, 0.f).Vector() * 90.f * Size;
	CrownISM->AddInstance(FTransform(FRotator::ZeroRotator, Base + Off + FVector(0.f, 0.f, Trunk + 200.f * Size), FVector(2.4f, 2.4f, 2.1f) * Size), true);
}

void ADHCityGenerator::AddLoot(const FVector& Ground, float Yaw, EDHContainer Kind)
{
	LootSpots.Add({ FTransform(FRotator(0.f, Yaw, 0.f), Ground + FVector(0.f, 0.f, ADHLootContainer::HalfHeight(Kind) + 1.f)), (uint8)Kind });
}

UStaticMesh* ADHCityGenerator::PickPropModel(EDHProp Prop, const FVector& Spot) const
{
	const TArray<UStaticMesh*>* Models = PropModels.Find(Prop);
	if (!Models || Models->Num() == 0)
	{
		return nullptr;
	}
	if (Models->Num() == 1)
	{
		return (*Models)[0];
	}
	// by place, so it takes nothing from the random streams and every machine picks the same
	const uint32 Hash = HashCombine(GetTypeHash(FMath::RoundToInt(Spot.X * 0.1f)), HashCombine(GetTypeHash(FMath::RoundToInt(Spot.Y * 0.1f)), GetTypeHash(FMath::RoundToInt(Spot.Z * 0.1f))));
	return (*Models)[(Hash * 2654435761u >> 8) % (uint32)Models->Num()];
}

UInstancedStaticMeshComponent* ADHCityGenerator::GetDecoISM(UStaticMesh* Mesh, bool bCollision, bool bShadow, float CullDistance)
{
	if (UInstancedStaticMeshComponent** Found = CustomISMLookup.Find(Mesh))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ApplyMaterialSwaps(ISM);
	ISM->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	ISM->SetCastShadow(bShadow);
	if (CullDistance > 0.f)
	{
		ISM->SetCullDistances(FMath::RoundToInt(CullDistance * 0.8f), FMath::RoundToInt(CullDistance));
	}
	ISM->SetupAttachment(RootComponent);
	ISM->RegisterComponent();
	CustomISMs.Add(ISM);
	CustomISMLookup.Add(Mesh, ISM);
	return ISM;
}

void ADHCityGenerator::AddPropAt(EDHProp Prop, const FVector& Location, float Yaw, const FVector& Scale)
{
	UStaticMesh* Model = PickPropModel(Prop, Location);
	if (!Model)
	{
		return;
	}
	const FPropTraits T = Traits(Prop);
	const FBox Bounds = Model->GetBoundingBox();
	const FVector Anchor = T.bOrigin ? FVector::ZeroVector : FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
	GetDecoISM(Model, T.bCollision, T.bShadow, T.Cull)->AddInstance(FTransform(FQuat::Identity, -Anchor * Scale, Scale) * FTransform(FRotator(0.f, Yaw, 0.f), Location), true);
}

void ADHCityGenerator::AddFire(const FVector& Base, float Size, float LightIntensity)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
#if PLATFORM_ANDROID || PLATFORM_IOS
	LightIntensity = 0.f;   // phones: the flames glow on their own, dynamic lights cost too much
#endif
	UDHFireComponent* Fire = NewObject<UDHFireComponent>(this);
	Fire->SetupAttachment(RootComponent);
	Fire->RegisterComponent();
	Fire->SetWorldLocation(Base);
	Fire->Setup(Size, false, LightIntensity, Size * 9.f);
	Fire->SetBurning(true);
	Fires.Add(Fire);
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

void ADHCityGenerator::GatherBlueprintParts(UClass* InClass, bool bSkipDoorLeaves, FKit& Kit)
{
	UBlueprintGeneratedClass* Class = Cast<UBlueprintGeneratedClass>(InClass);
	if (!Class)
	{
		return;
	}
	// a child Blueprint can swap the meshes of its parent's components: use the most derived template
	auto Resolve = [Class](const USCS_Node* Node) -> const UActorComponent*
	{
		for (UClass* C = Class; C; C = C->GetSuperClass())
		{
			const UBlueprintGeneratedClass* G = Cast<UBlueprintGeneratedClass>(C);
			if (G && G->InheritableComponentHandler)
			{
				if (const UActorComponent* Over = G->InheritableComponentHandler->GetOverridenComponentTemplate(FComponentKey(Node)))
				{
					return Over;
				}
			}
		}
		return Node->ComponentTemplate;
	};
	TFunction<void(const USCS_Node*, const FTransform&, bool)> Gather = [&](const USCS_Node* Node, const FTransform& Parent, bool bRoot)
	{
		const USceneComponent* Scene = Cast<USceneComponent>(Resolve(Node));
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
				const bool bDoor = bSkipDoorLeaves && S.Z > 220.f && S.Z < 300.f && FMath::Max(S.X, S.Y) > 120.f && FMath::Max(S.X, S.Y) < 190.f && FMath::Min(S.X, S.Y) < 50.f;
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
}

void ADHCityGenerator::LoadKits()
{
	Kits.Reset();
	KitClasses.Reset();
	for (const TSoftClassPtr<AActor>& Ptr : UDHAssetSettings::Get()->HouseBlueprints)
	{
		UClass* Class = DHAssets::LoadClass(Ptr);
		FKit Kit;
		GatherBlueprintParts(Class, true, Kit);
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
	CarKits.Reset();
	for (const TSoftClassPtr<AActor>& Ptr : UDHAssetSettings::Get()->CarBlueprints)
	{
		UClass* Class = DHAssets::LoadClass(Ptr);
		FKit Kit;
		GatherBlueprintParts(Class, false, Kit);
		if (Kit.Parts.Num() == 0 || !Kit.Bounds.IsValid)
		{
			continue;
		}
		Kit.Floors.Reset();
		UE_LOG(LogTemp, Log, TEXT("City: car %s, %d parts, %.0f x %.0f x %.0f"), *Class->GetName(), Kit.Parts.Num(), Kit.Bounds.GetSize().X, Kit.Bounds.GetSize().Y, Kit.Bounds.GetSize().Z);
		KitClasses.Add(Class);
		CarKits.Add(MoveTemp(Kit));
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
// Walk-in buildings
// ---------------------------------------------------------------------------------------------------

UInstancedStaticMeshComponent* ADHCityGenerator::GetVisualISM(UStaticMesh* Mesh)
{
	if (UInstancedStaticMeshComponent** Found = VisualISMLookup.Find(Mesh))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ApplyMaterialSwaps(ISM);
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetupAttachment(RootComponent);
	ISM->RegisterComponent();
	CustomISMs.Add(ISM);
	VisualISMLookup.Add(Mesh, ISM);
	return ISM;
}

void ADHCityGenerator::ApplyMaterialSwaps(UInstancedStaticMeshComponent* ISM)
{
	if (!bSwapsLoaded)
	{
		bSwapsLoaded = true;
		for (const TPair<TSoftObjectPtr<UMaterialInterface>, TSoftObjectPtr<UMaterialInterface>>& Pair : UDHAssetSettings::Get()->MaterialSwaps)
		{
			UMaterialInterface* From = DHAssets::Load(Pair.Key);
			UMaterialInterface* To = DHAssets::Load(Pair.Value);
			if (From && To) LoadedSwaps.Add(From, To);
		}
	}
	if (LoadedSwaps.IsEmpty()) return;
	for (int32 i = 0; i < ISM->GetNumMaterials(); ++i)
	{
		if (const TObjectPtr<UMaterialInterface>* To = LoadedSwaps.Find(ISM->GetMaterial(i))) ISM->SetMaterial(i, *To);
	}
}

UInstancedStaticMeshComponent* ADHCityGenerator::StyleISM(EStyle Style) const
{
	switch (Style)
	{
	case EStyle::Stone: return BuildingISM_C;
	case EStyle::Wood:  return BuildingISM_A;
	case EStyle::Metal: return BuildingISM_B;
	default:            return ConcreteISM;
	}
}

void ADHCityGenerator::AddPiece(EStyle Style, EPiece Piece, const FVector& Bottom, float Yaw)
{
	const FRotator R(0.f, Yaw, 0.f);
	UStaticMesh* Mesh = Styles.IsValidIndex((int32)Style) ? Styles[(int32)Style].Pieces[(int32)Piece] : nullptr;
	if (Mesh)
	{
		// kit pieces have their pivot in the middle: stand them on their bottom
		const FBox Box = Mesh->GetBoundingBox();
		const FVector Anchor(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z);
		GetCustomISM(Mesh)->AddInstance(FTransform(R, Bottom - R.RotateVector(Anchor)), true);
		return;
	}
	UInstancedStaticMeshComponent* ISM = StyleISM(Style);
	auto Part = [&](float Ya, float Yb, float Za, float Zb)
	{
		ISM->AddInstance(FTransform(R, Bottom + R.RotateVector(FVector(0.f, (Ya + Yb) * 0.5f, (Za + Zb) * 0.5f)), FVector(24.f, Yb - Ya, Zb - Za) / 100.f), true);
	};
	const float E = Module * 0.5f;
	switch (Piece)
	{
	case EPiece::Wall:      Part(-E, E, 0.f, Storey); break;
	case EPiece::ShortWall: Part(-E, E, 0.f, 110.f); break;
	case EPiece::Window:
		Part(-E, E, 0.f, 90.f);
		Part(-E, E, 220.f, Storey);
		Part(-E, -80.f, 90.f, 220.f);
		Part(80.f, E, 90.f, 220.f);
		break;
	case EPiece::Door:
		Part(-E, -75.f, 0.f, 230.f);
		Part(75.f, E, 0.f, 230.f);
		Part(-E, E, 230.f, Storey);
		break;
	}
}

void ADHCityGenerator::AddWalkIn(const FWalkIn& InB)
{
	FWalkIn B = InB;
	B.NX = FMath::Clamp(B.NX, 1, 12);
	B.NY = FMath::Clamp(B.NY, 1, 12);
	B.Storeys = FMath::Clamp(B.Storeys, 1, 10);
	if (B.NX < 2 || B.NY < 3)
	{
		// too small for a stairwell
		B.Storeys = 1;
		B.bRoofAccess = false;
	}
	const int32 S = B.Storeys;
	// highest level the stairs reach: the roof or the top storey
	const int32 Top = B.bRoofAccess ? S : S - 1;
	const bool bStairs = Top >= 1;
	const float M = Module;
	const float HS = Storey;
	const float X0 = -B.NX * M * 0.5f, X1 = -X0;
	const float Y0 = -B.NY * M * 0.5f, Y1 = -Y0;
	// stairwell: column 0, the last two rows. Low landing CA..CA+120, flight one up the -X lane to the
	// mid landing at the +Y wall, flight two back down the +X lane to the next floor
	const float CA = Y1 - 2.f * M;
	const float LaneA = X0 + M * 0.25f;
	const float LaneB = X0 + M * 0.75f;
	const float Run = 460.f, Rise = HS * 0.5f, StairW = 150.f;
	const FRotator R(0.f, B.Yaw, 0.f);
	const FVector G = B.Center;
	auto W = [&](float X, float Y, float Z) { return G + R.RotateVector(FVector(X, Y, Z)); };
	auto Box = [&](UInstancedStaticMeshComponent* ISM, float Ax, float Bx, float Ay, float By, float Az, float Bz)
	{
		ISM->AddInstance(FTransform(R, W((Ax + Bx) * 0.5f, (Ay + By) * 0.5f, (Az + Bz) * 0.5f), FVector(Bx - Ax, By - Ay, Bz - Az) / 100.f), true);
	};
	auto IsWell = [&](int32 ix, int32 iy) { return bStairs && ix == 0 && iy >= B.NY - 2; };
	UStaticMesh* Tile = (!B.bShell && Styles.IsValidIndex((int32)B.Style)) ? Styles[(int32)B.Style].Floor : nullptr;
	UInstancedStaticMeshComponent* Trim = StyleISM(B.Style);

	auto AddTile = [&](int32 ix, int32 iy, float TopZ)
	{
		const FBox TB = Tile->GetBoundingBox();
		const FVector Anchor(TB.GetCenter().X, TB.GetCenter().Y, TB.Max.Z);
		GetVisualISM(Tile)->AddInstance(FTransform(R, W(X0 + (ix + 0.5f) * M, Y0 + (iy + 0.5f) * M, TopZ) - R.RotateVector(Anchor)), true);
	};
	// floor of level L (1..S): a walkable slab with the stairwell cut out, kit tiles on top
	auto Floor = [&](int32 L, bool bHole)
	{
		const float Z = L * HS;
		UInstancedStaticMeshComponent* SlabTarget = Tile ? SlabISM : ConcreteISM;
		if (bHole)
		{
			Box(SlabTarget, X0 + M, X1, Y0, Y1, Z - 30.f, Z);
			if (CA > Y0 + 1.f)
			{
				Box(SlabTarget, X0, X0 + M, Y0, CA, Z - 30.f, Z);
			}
			Box(FloorISM, X0, X0 + M, CA, CA + 120.f, Z - 30.f, Z);
		}
		else
		{
			Box(SlabTarget, X0, X1, Y0, Y1, Z - 30.f, Z);
		}
		if (Tile)
		{
			for (int32 ix = 0; ix < B.NX; ++ix)
			{
				for (int32 iy = 0; iy < B.NY; ++iy)
				{
					if (!bHole || !IsWell(ix, iy))
					{
						AddTile(ix, iy, Z);
					}
				}
			}
		}
	};
	// one flight of 8 steps (drawn) over a hidden ramp (walked on)
	auto Flight = [&](float LaneX, float Z, bool bTowardsPlusY)
	{
		for (int32 k = 0; k < 8; ++k)
		{
			const float StepTop = Z + (k + 1) * Rise / 8.f;
			const float A = k * Run / 8.f, Bk = (k + 1) * Run / 8.f;
			const float Ya = bTowardsPlusY ? CA + 120.f + A : CA + 120.f + Run - Bk;
			const float Yb = bTowardsPlusY ? CA + 120.f + Bk : CA + 120.f + Run - A;
			Box(StepISM, LaneX - StairW * 0.5f, LaneX + StairW * 0.5f, Ya, Yb, StepTop - 42.5f, StepTop);
		}
		const FRotator RampRot(FMath::RadiansToDegrees(FMath::Atan2(Rise, Run)), B.Yaw + (bTowardsPlusY ? 90.f : -90.f), 0.f);
		const float Len = FMath::Sqrt(Run * Run + Rise * Rise);
		// half a step higher than the step corners so feet stay on the treads
		const FVector Mid = W(LaneX, CA + 120.f + Run * 0.5f, Z + Rise * 0.5f + Rise / 16.f) + RampRot.RotateVector(FVector(0.f, 0.f, -10.f));
		SlabISM->AddInstance(FTransform(RampRot, Mid, FVector(Len, StairW, 20.f) / 100.f), true);
	};
	// walls around the stairwell; on the roof they make the bulkhead
	auto Core = [&](int32 L)
	{
		const float Z = L * HS;
		AddPiece(B.Style, EPiece::Door, W(X0 + M * 0.5f, CA, Z), B.Yaw - 90.f);
		AddPiece(B.Style, L == 0 ? EPiece::Wall : EPiece::Door, W(X0 + M, CA + M * 0.5f, Z), B.Yaw);
		AddPiece(B.Style, EPiece::Wall, W(X0 + M, CA + M * 1.5f, Z), B.Yaw);
	};
	// position and yaw of exterior piece i on a side (0 -X, 1 +X, 2 -Y, 3 +Y); pieces face outward with +X
	auto Edge = [&](int32 Side, int32 i, float& X, float& Y, float& PieceYaw)
	{
		const float T = (i + 0.5f) * M;
		switch (Side)
		{
		case 0:  X = X0; Y = Y0 + T; PieceYaw = B.Yaw + 180.f; break;
		case 1:  X = X1; Y = Y0 + T; PieceYaw = B.Yaw; break;
		case 2:  X = X0 + T; Y = Y0; PieceYaw = B.Yaw - 90.f; break;
		default: X = X0 + T; Y = Y1; PieceYaw = B.Yaw + 90.f; break;
		}
	};
	auto EdgeCell = [&](int32 Side, int32 i, int32& ix, int32& iy)
	{
		ix = Side == 0 ? 0 : (Side == 1 ? B.NX - 1 : i);
		iy = Side == 2 ? 0 : (Side == 3 ? B.NY - 1 : i);
	};

	// ---- ground floor tiles, upper floors, roof ----
	if (Tile)
	{
		for (int32 ix = 0; ix < B.NX; ++ix)
		{
			for (int32 iy = 0; iy < B.NY; ++iy)
			{
				AddTile(ix, iy, 2.f);
			}
		}
	}
	for (int32 L = 1; L <= S; ++L)
	{
		Floor(L, bStairs && L <= Top);
	}

	// ---- stairs ----
	if (bStairs)
	{
		for (int32 L = 0; L < Top; ++L)
		{
			const float Z = L * HS;
			Flight(LaneA, Z, true);
			Box(FloorISM, X0, X0 + M, CA + 120.f + Run, Y1, Z + Rise - 25.f, Z + Rise);
			Flight(LaneB, Z + Rise, false);
		}
		// wall between the two lanes, a railing above the last flight
		Box(FloorISM, X0 + M * 0.5f - 8.f, X0 + M * 0.5f + 8.f, CA + 120.f, CA + 120.f + Run, 0.f, Top * HS + 100.f);
		Box(FloorISM, X0, X0 + M * 0.5f, CA + 116.f, CA + 124.f, Top * HS, Top * HS + 100.f);
		if (!B.bShell)
		{
			for (int32 L = 0; L <= Top; ++L)
			{
				Core(L);
			}
		}
	}

	// ---- outer walls, one piece per cell edge ----
	struct FSpot { int32 L; int32 Cell; FVector2D Pos; FVector2D In; float Yaw; };
	TArray<FSpot> Spots;
	struct FFront { int32 L; EPiece Piece; FVector2D Pos; float Yaw; };
	TArray<FFront> Fronts;
	if (!B.bShell)
	{
		int32 Doors[4];
		bool bAnyDoor = false;
		for (int32 Side = 0; Side < 4; ++Side)
		{
			Doors[Side] = INDEX_NONE;
			if (!(B.DoorSides & (1 << Side)))
			{
				continue;
			}
			const int32 N = Side < 2 ? B.NY : B.NX;
			const int32 Lo = (bStairs && Side == 3) ? 1 : 0;
			const int32 Hi = (bStairs && Side == 0) ? B.NY - 3 : N - 1;
			if (Hi >= Lo)
			{
				Doors[Side] = (Lo + Hi + (Rng.RandBool() ? 1 : 0)) / 2;
				bAnyDoor = true;
			}
		}
		if (!bAnyDoor)
		{
			Doors[1] = B.NY / 2;
		}
		const bool bShopFront = B.Use == EUse::Food || B.Use == EUse::Medical || B.Use == EUse::Weapons;
		for (int32 L = 0; L < S; ++L)
		{
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 N = Side < 2 ? B.NY : B.NX;
				for (int32 i = 0; i < N; ++i)
				{
					float X, Y, PieceYaw;
					Edge(Side, i, X, Y, PieceYaw);
					EPiece Piece = EPiece::Wall;
					if (L == 0 && i == Doors[Side])
					{
						Piece = EPiece::Door;
					}
					else if (L == 0 && bShopFront && Side == 2)
					{
						Piece = EPiece::Window;
					}
					else if (Rng.FRand() < B.WindowChance)
					{
						Piece = EPiece::Window;
					}
					AddPiece(B.Style, Piece, W(X, Y, L * HS), PieceYaw);
					Fronts.Add({ L, Piece, FVector2D(X, Y), PieceYaw });
					int32 ix, iy;
					EdgeCell(Side, i, ix, iy);
					// against plain walls, away from the stairwell and its doors
					const bool bByCoreDoor = bStairs && ((ix == 0 && iy == B.NY - 3) || (ix == 1 && iy == B.NY - 2));
					if (Piece == EPiece::Wall && !IsWell(ix, iy) && !bByCoreDoor)
					{
						const FVector2D Out = Side == 0 ? FVector2D(-1.f, 0.f) : Side == 1 ? FVector2D(1.f, 0.f) : Side == 2 ? FVector2D(0.f, -1.f) : FVector2D(0.f, 1.f);
						Spots.Add({ L, iy * B.NX + ix, FVector2D(X, Y), -Out, PieceYaw });
					}
				}
			}
		}
		// roof: parapet (not on huts and sheds), and the bulkhead over the stairs
		const bool bParapet = S >= 2 || B.bRoofAccess || B.NX * B.NY >= 6;
		for (int32 Side = 0; Side < 4 && bParapet; ++Side)
		{
			const int32 N = Side < 2 ? B.NY : B.NX;
			for (int32 i = 0; i < N; ++i)
			{
				float X, Y, PieceYaw;
				Edge(Side, i, X, Y, PieceYaw);
				int32 ix, iy;
				EdgeCell(Side, i, ix, iy);
				const bool bBulkhead = B.bRoofAccess && IsWell(ix, iy) && (Side == 0 || Side == 3);
				AddPiece(B.Style, bBulkhead ? EPiece::Wall : EPiece::ShortWall, W(X, Y, S * HS), PieceYaw);
			}
		}
		if (B.bRoofAccess)
		{
			Box(FloorISM, X0 - 14.f, X0 + M + 14.f, CA - 14.f, Y1 + 14.f, (S + 1) * HS, (S + 1) * HS + 25.f);
		}
		// air conditioners on bigger roofs
		if (bParapet && B.NX >= 3)
		{
			const int32 NumAC = Rng.RandRange(0, 2);
			for (int32 n = 0; n < NumAC; ++n)
			{
				const int32 ix = Rng.RandRange(1, B.NX - 1);
				const int32 iy = Rng.RandRange(0, B.NY - 2);
				AddProp(EDHProp::AirConditioner, W(X0 + (ix + 0.5f) * M, Y0 + (iy + 0.5f) * M, S * HS), B.Yaw + 90.f * Rng.RandRange(0, 3));
			}
		}
		// ---- the outside lived in: shop signs and awnings at street level, boxes on the walls higher up, a drain
		//      pipe, rubbish along the walls, vents on big roofs (Deco stream: the layout stays as it is) ----
		const bool bStreetShop = bShopFront || CurrentDistrict == EDistrict::Shops || (CurrentDistrict == EDistrict::Downtown && Deco.FRand() < 0.6f);
		for (const FFront& Fr : Fronts)
		{
			const FVector Out = FRotator(0.f, Fr.Yaw, 0.f).Vector();
			const FVector Along = FRotator(0.f, Fr.Yaw + 90.f, 0.f).Vector();
			const FVector Foot = W(Fr.Pos.X, Fr.Pos.Y, Fr.L * HS);
			if (Fr.L == 0)
			{
				if (Fr.Piece != EPiece::Wall && Deco.FRand() < (bStreetShop ? 0.55f : 0.12f))
				{
					AddPropAt(EDHProp::Awning, Foot + Out * 6.f + FVector(0.f, 0.f, HS - 12.f), Fr.Yaw, FVector(0.8f, M / 400.f * 0.9f, 0.7f));
				}
				else if (Fr.Piece == EPiece::Wall && bStreetShop && Deco.FRand() < 0.3f)
				{
					AddPropAt(EDHProp::BladeSign, Foot + Along * (M * 0.45f) + FVector(0.f, 0.f, HS - 8.f), Fr.Yaw, FVector(0.75f));
				}
				else if (Fr.Piece == EPiece::Wall && Deco.FRand() < 0.1f)
				{
					AddPropAt(Deco.FRand() < 0.6f ? EDHProp::Trash : EDHProp::Cardboard, Foot + Out * 60.f + Along * Deco.FRandRange(-100.f, 100.f) + FVector(0.f, 0.f, 2.f),
						Deco.FRandRange(0.f, 360.f), FVector(Deco.FRandRange(0.8f, 1.3f)));
				}
			}
			else if (Fr.Piece == EPiece::Wall && Deco.FRand() < 0.14f)
			{
				AddPropAt(EDHProp::WallVent, Foot + Out * 2.f + Along * Deco.FRandRange(-90.f, 90.f) + FVector(0.f, 0.f, 130.f), Fr.Yaw, FVector(1.f));
			}
		}
		if (S >= 2 && Deco.FRand() < 0.55f)
		{
			const int32 c = Deco.RandRange(0, 3);
			const float CX = c % 2 ? X1 + 22.f : X0 - 22.f;
			const float CY = c / 2 ? Y1 - 40.f : Y0 + 40.f;
			AddPropAt(EDHProp::DownPipe, W(CX, CY, 0.f), B.Yaw, FVector(1.f, 1.f, S * HS / 100.f));
		}
		if (bParapet && B.NX * B.NY >= 12 && Deco.FRand() < 0.3f)
		{
			const int32 ix = Deco.RandRange(1, B.NX - 2);
			const int32 iy = Deco.RandRange(1, FMath::Max(1, B.NY - 3));
			AddProp(EDHProp::RoofVent, W(X0 + (ix + 0.5f) * M, Y0 + (iy + 0.5f) * M, S * HS), B.Yaw + 90.f * Deco.RandRange(0, 3), 0.45f);
		}
		else if (bParapet && B.NX >= 3 && Deco.FRand() < 0.3f)
		{
			const int32 ix = Deco.RandRange(1, B.NX - 1);
			AddPropAt(EDHProp::RoofStand, W(X0 + (ix + 0.5f) * M, Y0 + M * 1.2f, S * HS), B.Yaw + 90.f * Deco.RandRange(0, 3), FVector(1.f));
		}
		// corner posts close the gaps where two walls meet
		for (int32 c = 0; c < 4; ++c)
		{
			const float X = c % 2 ? X1 : X0;
			const float Y = c / 2 ? Y1 : Y0;
			Box(Trim, X - 15.f, X + 15.f, Y - 15.f, Y + 15.f, 0.f, S * HS + (bParapet ? 112.f : 0.f));
		}
		// one inner wall per storey splits it into rooms (shops stay open)
		if (B.Use != EUse::Food && B.Use != EUse::Weapons && (B.NX >= 3 || B.NY >= 4))
		{
			for (int32 L = 0; L < S; ++L)
			{
				const float Z = L * HS;
				const bool bAlongY = B.NX >= (bStairs ? 3 : 2) && (B.NY < 4 || Rng.RandBool());
				if (bAlongY)
				{
					const int32 K = Rng.RandRange(bStairs ? 2 : 1, B.NX - 1);
					const int32 DoorRow = Rng.RandRange(0, B.NY - 1);
					for (int32 j = 0; j < B.NY; ++j)
					{
						AddPiece(B.Style, (j == DoorRow || Rng.FRand() < 0.25f) ? EPiece::Door : EPiece::Wall, W(X0 + K * M, Y0 + (j + 0.5f) * M, Z), B.Yaw);
					}
				}
				else if (B.NY >= 2)
				{
					const int32 J = Rng.RandRange(1, B.NY - 1);
					const bool bSkip0 = bStairs && J >= B.NY - 2;
					const int32 DoorCol = Rng.RandRange(bSkip0 ? 1 : 0, B.NX - 1);
					for (int32 i = bSkip0 ? 1 : 0; i < B.NX; ++i)
					{
						AddPiece(B.Style, (i == DoorCol || Rng.FRand() < 0.25f) ? EPiece::Door : EPiece::Wall, W(X0 + (i + 0.5f) * M, Y0 + J * M, Z), B.Yaw + 90.f);
					}
				}
			}
		}
	}
	else
	{
		// unfinished: pillars on every other grid corner
		for (int32 ix = 0; ix <= B.NX; ix += 2)
		{
			for (int32 iy = 0; iy <= B.NY; iy += 2)
			{
				Box(ConcreteISM, X0 + ix * M - 22.f, X0 + ix * M + 22.f, Y0 + iy * M - 22.f, Y0 + iy * M + 22.f, 0.f, S * HS);
			}
		}
		if (B.NX % 2)
		{
			for (int32 iy = 0; iy <= B.NY; iy += 2)
			{
				Box(ConcreteISM, X1 - 22.f, X1 + 22.f, Y0 + iy * M - 22.f, Y0 + iy * M + 22.f, 0.f, S * HS);
			}
		}
	}

	// ---- furniture and loot against the walls, by use ----
	TSet<int32> Used;
	if (B.Use == EUse::Food && B.NX >= 4 && B.NY >= 3)
	{
		// store aisles on the ground floor
		for (int32 ix = bStairs ? 2 : 1; ix <= B.NX - 2; ix += 2)
		{
			for (int32 iy = 1; iy <= B.NY - 2; ++iy)
			{
				if (IsWell(ix, iy))
				{
					continue;
				}
				Used.Add(iy * B.NX + ix);
				const FVector P = W(X0 + (ix + 0.5f) * M, Y0 + (iy + 0.5f) * M, 2.f);
				if (Rng.FRand() < 0.65f)
				{
					AddLoot(P, B.Yaw, EDHContainer::Shelf);
				}
				else
				{
					AddProp(EDHProp::Shelf, P, B.Yaw);
				}
			}
		}
	}
	auto PickProp = [&]() -> EDHProp
	{
		const float K = Rng.FRand();
		switch (B.Use)
		{
		case EUse::Home:     return K < 0.3f ? EDHProp::Bed : K < 0.5f ? EDHProp::Couch : K < 0.7f ? EDHProp::Shelf : K < 0.85f ? EDHProp::Chair : EDHProp::Chest;
		case EUse::Office:   return K < 0.25f ? EDHProp::Chair : K < 0.5f ? EDHProp::Desk : K < 0.7f ? EDHProp::Shelf : K < 0.85f ? EDHProp::Cabinet : EDHProp::Box;
		case EUse::Medical:  return K < 0.5f ? EDHProp::Bed : K < 0.8f ? EDHProp::Shelf : EDHProp::Chair;
		case EUse::Food:     return K < 0.75f ? EDHProp::Shelf : EDHProp::Cooler;
		case EUse::Police:   return K < 0.2f ? EDHProp::Chair : K < 0.4f ? EDHProp::Desk : K < 0.65f ? EDHProp::Shelf : EDHProp::AmmoCrate;
		case EUse::Weapons:  return K < 0.4f ? EDHProp::AmmoCrate : K < 0.75f ? EDHProp::Shelf : EDHProp::Workbench;
		case EUse::Military: return K < 0.4f ? EDHProp::Bed : K < 0.75f ? EDHProp::AmmoCrate : EDHProp::Chest;
		default:             return K < 0.3f ? EDHProp::Box : K < 0.5f ? EDHProp::PalletPile : K < 0.75f ? EDHProp::Shelf : EDHProp::Chair;
		}
	};
	// containers that stand against a wall
	auto WallLoot = [&](int32 L) -> EDHContainer
	{
		switch (B.Use)
		{
		case EUse::Food:     return EDHContainer::Shelf;
		case EUse::Medical:  return EDHContainer::Medical;
		case EUse::Police:   return EDHContainer::Locker;
		case EUse::Weapons:  return EDHContainer::GunRack;
		case EUse::Military: return L == 0 ? EDHContainer::GunRack : EDHContainer::Military;
		default:             return EDHContainer::Crate;
		}
	};
	const int32 Cells = B.NX * B.NY;
	for (int32 L = 0; L < S; ++L)
	{
		TArray<int32> Order;
		for (int32 n = 0; n < Spots.Num(); ++n)
		{
			if (Spots[n].L == L)
			{
				Order.Add(n);
			}
		}
		for (int32 n = Order.Num() - 1; n > 0; --n)
		{
			Order.Swap(n, Rng.RandRange(0, n));
		}
		const float FloorZ = L == 0 ? 2.f : L * HS;
		const bool bWallLoot = B.Use == EUse::Food || B.Use == EUse::Medical || B.Use == EUse::Police || B.Use == EUse::Weapons || B.Use == EUse::Military;
		int32 NumLoot = bWallLoot ? (B.Use == EUse::Weapons ? 3 : 2) : 0;
		int32 NumProps = FMath::Max(1, Cells / 4);
		for (int32 n : Order)
		{
			const FSpot& Sp = Spots[n];
			const int32 CellKey = L * 1000 + Sp.Cell;
			if (Used.Contains(CellKey) || (NumLoot <= 0 && NumProps <= 0))
			{
				continue;
			}
			Used.Add(CellKey);
			const FVector Wall = W(Sp.Pos.X, Sp.Pos.Y, FloorZ);
			const FVector In = R.RotateVector(FVector(Sp.In.X, Sp.In.Y, 0.f));
			if (NumLoot > 0)
			{
				--NumLoot;
				const EDHContainer Kind = WallLoot(L);
				const float Depth = Kind == EDHContainer::Shelf ? 50.f : Kind == EDHContainer::Locker ? 50.f : Kind == EDHContainer::GunRack ? 40.f : 70.f;
				AddLoot(Wall + In * (Depth * 0.5f + 20.f), Sp.Yaw, Kind);
				continue;
			}
			--NumProps;
			const EDHProp Prop = PickProp();
			AddProp(Prop, Wall + In * (PropSize(Prop).X * 0.5f + 16.f), Sp.Yaw);
		}
		// loot is scattered over the free floor once physics knows the building
		if (bStairs)
		{
			InteriorFloors.Add({ FTransform(R, W((X0 + M + X1) * 0.5f, 0.f, FloorZ)), FVector2D((X1 - X0 - M) * 0.5f, Y1), B.LootPerStorey, (uint8)B.Use });
			if (B.NY >= 4 && Rng.FRand() < 0.5f)
			{
				InteriorFloors.Add({ FTransform(R, W(X0 + M * 0.5f, (Y0 + CA) * 0.5f, FloorZ)), FVector2D(M * 0.5f, (CA - Y0) * 0.5f), 1, (uint8)B.Use });
			}
		}
		else
		{
			InteriorFloors.Add({ FTransform(R, W(0.f, 0.f, FloorZ)), FVector2D(X1, Y1), B.LootPerStorey, (uint8)B.Use });
		}
	}
	// a cache on some high roofs
	if (B.bRoofAccess && S >= 3 && Rng.FRand() < 0.4f)
	{
		AddLoot(W((X0 + M + X1) * 0.5f, Y0 + M * 0.5f, S * HS), B.Yaw, Rng.FRand() < 0.5f ? EDHContainer::Military : EDHContainer::Crate);
	}

	const FVector Size(B.NX * M, B.NY * M, S * HS);
	AddMapShape(G, FVector2D(Size.X, Size.Y), B.Yaw, B.MapKind);
	WalkIns.Add({ FTransform(R, G), Size });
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
	Set(Take(Ring2, Outer), EDistrict::Police);
	Set(Take(Ring2, Outer), EDistrict::Shops);
	Set(Take(Outer, Ring2), EDistrict::GasStation);
	if (Rng.FRand() < 0.6f)
	{
		Set(Take(Outer, Ring2), EDistrict::Shops);
	}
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
	// four barracks with their gear inside
	for (int32 t = 0; t < 4; ++t)
	{
		const FVector Off((t % 2 ? 1.f : -1.f) * 800.f, (t / 2 ? 1.f : -1.f) * 800.f, 0.f);
		FWalkIn Barracks;
		Barracks.Center = C + Off + FVector(0.f, 0.f, 20.f);
		Barracks.Yaw = t % 2 ? 180.f : 0.f;
		Barracks.NX = 2;
		Barracks.NY = 2;
		Barracks.Style = EStyle::Metal;
		Barracks.Use = EUse::Military;
		Barracks.MapKind = MapMilitary;
		Barracks.WindowChance = 0.3f;
		Barracks.LootPerStorey = 1;
		AddWalkIn(Barracks);
		AddProp(EDHProp::PlasticBarrel, C + Off + FVector(t % 2 ? 420.f : -420.f, -240.f, 20.f), Rng.FRandRange(0.f, 360.f));
	}
	// watchtower: three storeys and a roof to shoot from
	FWalkIn Tower;
	Tower.Center = C + FVector(0.f, 0.f, 20.f);
	Tower.Yaw = 90.f * Rng.RandRange(0, 3);
	Tower.NX = 2;
	Tower.NY = 3;
	Tower.Storeys = 3;
	Tower.Style = EStyle::Metal;
	Tower.Use = EUse::Military;
	Tower.MapKind = MapMilitary;
	Tower.WindowChance = 0.7f;
	Tower.bRoofAccess = true;
	Tower.LootPerStorey = 1;
	AddWalkIn(Tower);
	AddLoot(C + FVector(650.f, 0.f, 20.f), 0.f, EDHContainer::Military);
	AddLoot(C + FVector(-650.f, 0.f, 20.f), 0.f, EDHContainer::Medical);
	// armory workbench next to the watchtower
	WorkbenchSpots.Add(FTransform(FRotator::ZeroRotator, C + FVector(0.f, -650.f, 20.f)));
	// barracks containers with crates at their doors
	for (int32 s = -1; s <= 1; s += 2)
	{
		AddProp(EDHProp::Container, C + FVector(s * 1250.f, 0.f, 20.f), s > 0 ? 0.f : 180.f);
		AddLoot(C + FVector(s * 1030.f, 120.f, 20.f), 90.f, EDHContainer::Military);
	}
	// flag, antenna, water tank, ammunition and pallets
	AddProp(EDHProp::FlagStand, C + FVector(450.f, -1350.f, 20.f), 0.f);
	AddBox(MetalISM, C + FVector(450.f, -1350.f, 380.f), FVector(10.f, 10.f, 700.f));
	AddBox(MilitaryISM, C + FVector(450.f, -1305.f, 640.f), FVector(4.f, 90.f, 120.f));
	AddProp(EDHProp::Antenna, C + FVector(-450.f, -1350.f, 20.f), 0.f);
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
			// walk-in tower: taller towards the center, an alley to the next lot, stairs up to the roof
			FWalkIn T;
			T.Center = LotCenter;
			T.Yaw = 90.f * Rng.RandRange(0, 3);
			T.NX = Rng.RandRange(4, 5);
			T.NY = Rng.RandRange(4, 5);
			T.Storeys = Rng.RandRange(3, 4) + FMath::RoundToInt((1.f - DistFromCenter) * Rng.FRandRange(0.f, 3.f));
			T.Style = Roll < 0.55f ? EStyle::Stone : (Roll < 0.85f ? EStyle::Metal : EStyle::Wood);
			const float U = Rng.FRand();
			T.Use = U < 0.5f ? EUse::Office : (U < 0.78f ? EUse::Home : (U < 0.9f ? EUse::Food : EUse::Medical));
			T.MapKind = MapBuilding;
			T.WindowChance = 0.65f;
			T.bRoofAccess = true;
			T.LootPerStorey = 2;
			AddWalkIn(T);
			// rubble pile beside some buildings
			if (Rng.FRand() < 0.25f)
			{
				const float Edge = FMath::Max(T.NX, T.NY) * Module * 0.5f;
				AddBox(DebrisISM, LotCenter + FVector(Edge + 120.f, Rng.FRandRange(-300.f, 300.f), 20.f), FVector(160.f, 400.f, 100.f), Rng.FRandRange(0.f, 40.f));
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
			FWalkIn House;
			House.NX = 4;
			House.NY = Rng.RandRange(3, 4);
			HouseLen = House.NX * Module;
			House.Center = Local(C, Yaw, End * (HalfB - Inset - HouseLen * 0.5f), SY);
			House.Yaw = Yaw;
			House.Storeys = Rng.RandRange(1, 2);
			House.Style = Rng.RandBool() ? EStyle::Wood : EStyle::Stone;
			House.Use = EUse::Home;
			House.MapKind = MapHouse;
			House.LootPerStorey = 2;
			AddWalkIn(House);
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
			FWalkIn Shed;
			Shed.Center = Local(C, Yaw, YardX(-0.75f), SY - Outward * 300.f);
			Shed.Yaw = Yaw;
			Shed.NX = 1;
			Shed.NY = 1;
			Shed.Style = EStyle::Wood;
			Shed.MapKind = MapHouse;
			Shed.WindowChance = 0.2f;
			Shed.DoorSides = Outward > 0.f ? 8 : 4;
			Shed.LootPerStorey = 1;
			AddWalkIn(Shed);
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
	// walk-in warehouse at the back, an office floor over part of it and stairs to the roof
	FWalkIn Hall;
	Hall.Center = P(-550.f, 900.f);
	Hall.Yaw = Yaw;
	Hall.NX = 7;
	Hall.NY = 4;
	Hall.Storeys = Rng.RandRange(1, 2);
	Hall.Style = EStyle::Metal;
	Hall.Use = EUse::General;
	Hall.MapKind = MapIndustrial;
	Hall.WindowChance = 0.3f;
	Hall.bRoofAccess = true;
	Hall.LootPerStorey = 3;
	AddWalkIn(Hall);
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
	const FVector2D FrameSize(1750.f, 1400.f);
	FWalkIn Shell;
	Shell.Center = P(Frame.X, Frame.Y);
	Shell.Yaw = Yaw;
	Shell.NX = 5;
	Shell.NY = 4;
	Shell.Storeys = Rng.RandRange(2, 4);
	Shell.Style = EStyle::Bare;
	Shell.MapKind = MapFrame;
	Shell.bShell = true;
	Shell.bRoofAccess = true;
	Shell.LootPerStorey = 1;
	AddWalkIn(Shell);
	// rebar sticking out of the top
	for (int32 r = 0; r < 4; ++r)
	{
		AddBox(MetalISM, P(Frame.X + Rng.FRandRange(-800.f, 800.f), Frame.Y + Rng.FRandRange(-650.f, 650.f), 20.f + Shell.Storeys * Storey + 60.f), FVector(8.f, 8.f, 120.f), Yaw);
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
			const FVector ToCenter = FVector(C.X - Kiosk.X, C.Y - Kiosk.Y, 0.f).GetSafeNormal();
			FWalkIn Hut;
			Hut.Center = Kiosk;
			Hut.Yaw = FMath::RoundToFloat(ToCenter.Rotation().Yaw / 90.f) * 90.f;
			Hut.NX = 1;
			Hut.NY = 1;
			Hut.Style = EStyle::Wood;
			Hut.Use = Rng.FRand() < 0.4f ? EUse::Medical : EUse::Food;
			Hut.WindowChance = 0.6f;
			Hut.DoorSides = 2;   // +X faces the park center
			Hut.LootPerStorey = 1;
			AddWalkIn(Hut);
			AddBox(RedISM, Kiosk + FVector(0.f, 0.f, Storey + 14.f), FVector(420.f, 420.f, 20.f));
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
	// three storeys of wards, the front (-Y) with the entrance, stairs up to the roof
	FWalkIn Wards;
	Wards.Center = P(0.f, 650.f);
	Wards.Yaw = Yaw;
	Wards.NX = 9;
	Wards.NY = 5;
	Wards.Storeys = 3;
	Wards.Style = EStyle::Stone;
	Wards.Use = EUse::Medical;
	Wards.MapKind = MapHospital;
	Wards.WindowChance = 0.6f;
	Wards.bRoofAccess = true;
	Wards.LootPerStorey = 3;
	Wards.DoorSides = 4 | 1 | 2;
	AddWalkIn(Wards);
	const float Front = 650.f - 2.5f * Module;
	// red cross on the front, entrance canopy
	AddBox(RedISM, P(0.f, Front - 20.f, 20.f + Storey * 2.5f), FVector(320.f, 10.f, 100.f), Yaw);
	AddBox(RedISM, P(0.f, Front - 20.f, 20.f + Storey * 2.5f), FVector(100.f, 10.f, 320.f), Yaw);
	AddBox(ConcreteISM, P(0.f, Front - 220.f, 20.f + Storey + 15.f), FVector(1000.f, 440.f, 30.f), Yaw);
	AddBox(MetalISM, P(-450.f, Front - 400.f, 20.f + Storey * 0.5f), FVector(30.f, 30.f, Storey), Yaw);
	AddBox(MetalISM, P(450.f, Front - 400.f, 20.f + Storey * 0.5f), FVector(30.f, 30.f, Storey), Yaw);
	AddLoot(P(1200.f, Front - 200.f), Yaw, EDHContainer::Medical);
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
	// the shop with an awning, the door towards the pumps
	FWalkIn Shop;
	Shop.Center = P(0.f, 1000.f);
	Shop.Yaw = Yaw;
	Shop.NX = 4;
	Shop.NY = 3;
	Shop.Style = EStyle::Metal;
	Shop.Use = EUse::Food;
	Shop.DoorSides = 4;
	Shop.LootPerStorey = 2;
	AddWalkIn(Shop);
	AddBox(RedISM, P(0.f, 1000.f - 1.5f * Module - 90.f, 20.f + Storey + 10.f), FVector(1500.f, 200.f, 20.f), Yaw);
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

void ADHCityGenerator::BuildPolice(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	// the station: two storeys of offices and lockers, the roof reachable
	FWalkIn Station;
	Station.Center = P(0.f, 600.f);
	Station.Yaw = Yaw;
	Station.NX = 6;
	Station.NY = 4;
	Station.Storeys = 2;
	Station.Style = EStyle::Stone;
	Station.Use = EUse::Police;
	Station.WindowChance = 0.5f;
	Station.bRoofAccess = true;
	Station.LootPerStorey = 2;
	Station.DoorSides = 4 | 8;
	AddWalkIn(Station);
	// garage for the patrol cars
	FWalkIn Garage;
	Garage.Center = P(-1400.f, -1200.f);
	Garage.Yaw = Yaw;
	Garage.NX = 3;
	Garage.NY = 3;
	Garage.Style = EStyle::Metal;
	Garage.Use = EUse::Police;
	Garage.WindowChance = 0.2f;
	Garage.DoorSides = 2 | 8;
	Garage.LootPerStorey = 1;
	AddWalkIn(Garage);
	// blue stripe over the entrance
	AddBox(MetalISM, P(0.f, 600.f - 2.f * Module - 20.f, 20.f + Storey - 30.f), FVector(1200.f, 12.f, 50.f), Yaw);
	// parking in front, some cars left in a hurry
	for (int32 n = 0; n < 5; ++n)
	{
		if (Rng.FRand() < 0.7f)
		{
			AddCar(P(-400.f + n * 450.f, -1150.f + Rng.FRandRange(-40.f, 40.f), 90.f), Yaw + 90.f + Rng.FRandRange(-10.f, 10.f), 0.f, Rng.FRand() < 0.1f);
		}
	}
	// a checkpoint across the front, open in the middle
	for (int32 s = -1; s <= 1; s += 2)
	{
		for (int32 n = 0; n < 3; ++n)
		{
			AddProp(EDHProp::JerseyBarrier, P(s * (350.f + n * 250.f), -1800.f), Yaw + 90.f + Rng.FRandRange(-5.f, 5.f));
		}
		AddBox(MilitaryISM, P(s * 300.f, -400.f, 75.f), FVector(300.f, 110.f, 110.f), Yaw);
	}
	AddLoot(P(1700.f, 1700.f), Yaw, EDHContainer::Dumpster);
	AddLoot(P(-150.f, -700.f), Yaw, EDHContainer::Crate);
	if (Rng.FRand() < 0.35f)
	{
		WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), P(1600.f, -500.f)));
	}
}

void ADHCityGenerator::BuildShops(const FVector& C)
{
	const float Yaw = 90.f * Rng.RandRange(0, 3);
	auto P = [&](float X, float Y, float Z = 20.f) { return Local(C, Yaw, X, Y, Z); };
	// supermarket at the back, the pharmacy beside it, both open towards the car park
	FWalkIn Market;
	Market.Center = P(-900.f, 1100.f);
	Market.Yaw = Yaw;
	Market.NX = 6;
	Market.NY = 4;
	Market.Style = EStyle::Metal;
	Market.Use = EUse::Food;
	Market.WindowChance = 0.25f;
	Market.DoorSides = 4 | 1;
	Market.LootPerStorey = 2;
	AddWalkIn(Market);
	AddBox(RedISM, P(-900.f, 1100.f - 2.f * Module - 80.f, 20.f + Storey + 10.f), FVector(2100.f, 180.f, 20.f), Yaw);
	FWalkIn Pharmacy;
	Pharmacy.Center = P(1000.f, 1300.f);
	Pharmacy.Yaw = Yaw;
	Pharmacy.NX = 3;
	Pharmacy.NY = 3;
	Pharmacy.Style = EStyle::Stone;
	Pharmacy.Use = EUse::Medical;
	Pharmacy.DoorSides = 4;
	Pharmacy.LootPerStorey = 2;
	AddWalkIn(Pharmacy);
	AddBox(RedISM, P(1000.f, 1300.f - 1.5f * Module - 20.f, 20.f + Storey * 0.85f), FVector(60.f, 10.f, 180.f), Yaw);
	AddBox(RedISM, P(1000.f, 1300.f - 1.5f * Module - 20.f, 20.f + Storey * 0.85f), FVector(180.f, 10.f, 60.f), Yaw);
	// gun store at the front corner, two storeys, its door on the car park
	FWalkIn Guns;
	Guns.Center = P(1300.f, -1100.f);
	Guns.Yaw = Yaw;
	Guns.NX = 3;
	Guns.NY = 3;
	Guns.Storeys = 2;
	Guns.Style = EStyle::Stone;
	Guns.Use = EUse::Weapons;
	Guns.WindowChance = 0.35f;
	Guns.bRoofAccess = Rng.RandBool();
	Guns.DoorSides = 1 | 8;
	Guns.LootPerStorey = 1;
	AddWalkIn(Guns);
	AddBox(RedISM, P(1300.f - 1.5f * Module - 20.f, -1100.f, 20.f + Storey * 0.8f), FVector(10.f, 600.f, 70.f), Yaw);
	// car park: painted bays, wrecks, trolleys of junk
	for (int32 n = 0; n < 8; ++n)
	{
		const float X = -1800.f + n * 300.f;
		AddBox(LineISM, P(X, -700.f, 21.f), FVector(12.f, 500.f, 1.f), Yaw);
		AddBox(LineISM, P(X, -1400.f, 21.f), FVector(12.f, 500.f, 1.f), Yaw);
		if (n < 7 && Rng.FRand() < 0.45f)
		{
			AddCar(P(X + 150.f, (Rng.RandBool() ? -700.f : -1400.f) + Rng.FRandRange(-30.f, 30.f), 90.f), Yaw + 90.f + Rng.FRandRange(-8.f, 8.f) + (Rng.RandBool() ? 180.f : 0.f));
		}
	}
	for (int32 n = 0; n < 3; ++n)
	{
		AddProp(Rng.RandBool() ? EDHProp::Box : EDHProp::TrashCan, P(Rng.FRandRange(-1700.f, 300.f), Rng.FRandRange(-1900.f, -1700.f)), Rng.FRandRange(0.f, 360.f));
	}
	AddProp(EDHProp::Parasol, P(200.f, 150.f), 0.f);
	AddLoot(P(-1900.f, 1950.f), Yaw, EDHContainer::Dumpster);
	AddLoot(P(1900.f, 300.f), Yaw, EDHContainer::Dumpster);
	if (Rng.FRand() < 0.5f)
	{
		WorkbenchSpots.Add(FTransform(FRotator(0.f, Yaw, 0.f), P(-200.f, 300.f)));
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
			// the soldiers left their ammo behind the sandbags
			AddLoot(At(-(HalfSW - 150.f), 420.f), BarrierYaw, EDHContainer::AmmoCache);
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

// ---------------------------------------------------------------------------------------------------
// Outskirts and dressing (drawn from Deco, so the layout of a seed never moves)
// ---------------------------------------------------------------------------------------------------

void ADHCityGenerator::BuildOutskirts()
{
	const float Half = GetHalfExtent();
	const float Pitch = BlockSize + StreetWidth;
	const int32 Mid = GridSize / 2;
	// the central street of each axis leads out of town as a highway
	const float Road = -Half + StreetWidth * 0.5f + Mid * Pitch;
	const float HighwayW = StreetWidth * 1.4f;
	const float Reach = 80000.f;
	const float WindYaw = (float)(FMath::Abs(Seed) % 360);

	auto OnHighway = [&](const FVector& P, float Margin)
	{
		return (FMath::Abs(P.Y - Road) < HighwayW * 0.5f + Margin && FMath::Abs(P.X) > Half - 200.f)
			|| (FMath::Abs(P.X - Road) < HighwayW * 0.5f + Margin && FMath::Abs(P.Y) > Half - 200.f);
	};

	// ---- highways: the jam of everyone who tried to get out, behind the army's last roadblock ----
	for (int32 Dir = 0; Dir < 4; ++Dir)
	{
		const float Yaw = Dir * 90.f;
		const FVector Out = FRotator(0.f, Yaw, 0.f).Vector();
		const FVector Lat = FMath::Abs(Out.X) > 0.5f ? FVector(0.f, 1.f, 0.f) : FVector(1.f, 0.f, 0.f);
		auto At = [&](float T, float Lane, float Z) { return Lat * (Road + Lane) + Out * (Half + T) + FVector(0.f, 0.f, Z); };
		AddBox(RoadISM, At(Reach * 0.5f, 0.f, 1.f), FVector(Reach, HighwayW, 2.f), Yaw);
		for (float T = 300.f; T < 30000.f; T += 900.f)
		{
			AddBox(LineISM, At(T, -HighwayW * 0.17f, 2.5f), FVector(300.f, 15.f, 1.f), Yaw);
			AddBox(LineISM, At(T, HighwayW * 0.17f, 2.5f), FVector(300.f, 15.f, 1.f), Yaw);
		}
		// roadblock: barriers with a gap, sandbags, a watchtower, what the soldiers left behind
		const float Block = Deco.FRandRange(600.f, 1000.f);
		for (const float Lane : { -HighwayW * 0.5f + 123.f, -HighwayW * 0.5f + 369.f, HighwayW * 0.5f - 123.f })
		{
			AddProp(EDHProp::JerseyBarrier, At(Block + Deco.FRandRange(-30.f, 30.f), Lane, 0.f), Yaw + Deco.FRandRange(-5.f, 5.f));
		}
		for (const float Side : { -1.f, 1.f })
		{
			AddBox(MilitaryISM, At(Block + 150.f, Side * (HighwayW * 0.5f + 260.f), 50.f), FVector(120.f, 340.f, 100.f), Yaw);
		}
		AddProp(EDHProp::Tower, At(Block + 400.f, HighwayW * 0.5f + 950.f, 0.f), Yaw + 90.f * Deco.RandRange(0, 3), 0.55f);
		AddLoot(At(Block + 250.f, -(HighwayW * 0.5f + 300.f), 0.f), Yaw, EDHContainer::AmmoCache);
		AddLoot(At(Block + 550.f, -(HighwayW * 0.5f + 320.f), 0.f), Yaw + 90.f, EDHContainer::Military);
		// the jam, all lanes pointing out of town
		const float JamEnd = Deco.FRandRange(5500.f, 8500.f);
		bool bBurning = false;
		for (float T = Block + 750.f; T < JamEnd; T += Deco.FRandRange(520.f, 760.f))
		{
			for (int32 Lane = -1; Lane <= 1; ++Lane)
			{
				if (Deco.FRand() < 0.3f)
				{
					continue;
				}
				const float Dmg = Deco.FRand();
				const bool bFlip = Dmg < 0.06f;
				const float CarT = T + Deco.FRandRange(-120.f, 120.f);
				const float CarLane = Lane * HighwayW * 0.3f + Deco.FRandRange(-60.f, 60.f);
				const float CarYaw = Yaw + Deco.FRandRange(-14.f, 14.f) + (Deco.FRand() < 0.08f ? 90.f : 0.f);
				AddCar(At(CarT, CarLane, 70.f), CarYaw, (!bFlip && Dmg < 0.25f) ? Deco.FRandRange(-6.f, 6.f) : 0.f, bFlip, &Deco);
				if (!bFlip && Deco.FRand() < 0.12f)
				{
					AddLoot(At(CarT - 285.f, CarLane, 0.f), CarYaw, EDHContainer::CarTrunk);
				}
				if (!bBurning && !bFlip && T > Block + 2000.f && Deco.FRand() < 0.15f)
				{
					bBurning = true;
					AddFire(At(CarT, CarLane, 60.f), 190.f, 4000.f);
					AddPropAt(EDHProp::Smoke, At(CarT, CarLane, 160.f), WindYaw, FVector(2.2f));
				}
			}
		}
	}

	// ---- shanty camps between the highways: shacks in a ring around a fire, stashes, a way in ----
	const int32 FirstCorner = Deco.RandRange(0, 3);
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 Corner = (FirstCorner + k * 2) % 4;
		const float SX = Corner % 2 ? 1.f : -1.f;
		const float SY = Corner / 2 ? 1.f : -1.f;
		const FVector C(SX * (Half + Deco.FRandRange(4800.f, 6500.f)), SY * (Half + Deco.FRandRange(4800.f, 6500.f)), 0.f);
		const float Gate = (C * -1.f).Rotation().Yaw + Deco.FRandRange(-40.f, 40.f);   // opens towards the city
		CampSpots.Add(FTransform(FRotator(0.f, Gate, 0.f), C));
		const int32 N = Deco.RandRange(9, 12);
		const float R = Deco.FRandRange(950.f, 1200.f);
		for (int32 i = 0; i < N; ++i)
		{
			const float A = Gate + 35.f + i * (290.f / (N - 1));
			const FVector Dir = FRotator(0.f, A, 0.f).Vector();
			const FVector P = C + Dir * R;
			const float FaceIn = A + 180.f;
			const float Scale = Deco.FRandRange(0.9f, 1.15f);
			AddProp(EDHProp::Shack, P, FaceIn, Scale);
			AddProp(EDHProp::Shack, P + Dir * 140.f * Scale, A, Scale);
			if (Deco.FRand() < 0.5f)
			{
				AddPropAt(EDHProp::Awning, P - Dir * 72.f * Scale + FVector(0.f, 0.f, 270.f), FaceIn, FVector(0.8f, 0.75f, 0.7f));
			}
			if (Deco.FRand() < 0.4f)
			{
				AddLoot(P - Dir * 230.f, FaceIn, EDHContainer::Stash);
			}
			else if (Deco.FRand() < 0.5f)
			{
				AddPropAt(Deco.RandBool() ? EDHProp::Trash : EDHProp::Cardboard, P - Dir * 200.f + FVector(0.f, 0.f, 2.f), Deco.FRandRange(0.f, 360.f), FVector(1.f));
			}
		}
		AddProp(EDHProp::Campfire, C, Deco.FRandRange(0.f, 360.f), 1.3f);
		AddFire(C + FVector(0.f, 0.f, 12.f), 110.f, 6000.f);
		for (int32 b = 0; b < 3; ++b)
		{
			const FVector Dir = FRotator(0.f, Deco.FRandRange(0.f, 360.f), 0.f).Vector();
			AddProp(b == 0 ? EDHProp::Couch : EDHProp::Tyre, C + Dir * Deco.FRandRange(260.f, 420.f), Deco.FRandRange(0.f, 360.f));
		}
		AddLoot(C + FRotator(0.f, Gate + 180.f, 0.f).Vector() * 600.f, Gate, EDHContainer::Crate);
		for (int32 f = 0; f < 6; ++f)
		{
			const float A = Gate + 40.f + f * 50.f + Deco.FRandRange(-10.f, 10.f);
			AddPropAt(EDHProp::Fence, C + FRotator(0.f, A, 0.f).Vector() * (R + 380.f), A, FVector(1.f));
		}
	}
	auto NearCamp = [&](const FVector& P, float Dist)
	{
		for (const FTransform& Camp : CampSpots)
		{
			if (FVector::DistSquared2D(Camp.GetLocation(), P) < Dist * Dist)
			{
				return true;
			}
		}
		return false;
	};
	// a random spot in the band Inner..Outer cm outside the city edge, off the highways and the camps
	auto RingPoint = [&](float Inner, float Outer, FVector& P)
	{
		for (int32 Try = 0; Try < 24; ++Try)
		{
			P = FVector(Deco.FRandRange(-Half - Outer, Half + Outer), Deco.FRandRange(-Half - Outer, Half + Outer), 0.f);
			const float D = FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) - Half;
			if (D >= Inner && D <= Outer && !OnHighway(P, 900.f) && !NearCamp(P, 2800.f))
			{
				return true;
			}
		}
		return false;
	};

	// ---- woods, bushes and boulders (the first 40 m stay open: the horde gathers there) ----
	for (int32 n = 0; n < 34; ++n)
	{
		FVector C;
		if (!RingPoint(4800.f, 17000.f, C))
		{
			continue;
		}
		const int32 Trees = Deco.RandRange(5, 11);
		const float Radius = Deco.FRandRange(700.f, 1800.f);
		for (int32 t = 0; t < Trees; ++t)
		{
			const FVector P = C + FRotator(0.f, Deco.FRandRange(0.f, 360.f), 0.f).Vector() * Deco.FRandRange(0.f, Radius);
			if (!OnHighway(P, 700.f))
			{
				AddProp(EDHProp::Tree, P - FVector(0.f, 0.f, 30.f), Deco.FRandRange(0.f, 360.f), Deco.FRandRange(0.5f, 0.95f));
			}
		}
		for (int32 b = Deco.RandRange(3, 7); b > 0; --b)
		{
			const FVector P = C + FRotator(0.f, Deco.FRandRange(0.f, 360.f), 0.f).Vector() * Deco.FRandRange(Radius * 0.6f, Radius * 1.3f);
			if (!OnHighway(P, 700.f))
			{
				AddProp(EDHProp::Bush, P, Deco.FRandRange(0.f, 360.f), Deco.FRandRange(0.8f, 1.6f));
			}
		}
	}
	for (int32 n = 0; n < 110; ++n)
	{
		FVector P;
		if (RingPoint(4000.f, 14000.f, P))
		{
			AddProp(EDHProp::Bush, P, Deco.FRandRange(0.f, 360.f), Deco.FRandRange(0.7f, 1.4f));
		}
	}
	for (int32 n = 0; n < 14; ++n)
	{
		FVector P;
		if (RingPoint(4500.f, 15000.f, P))
		{
			AddProp(EDHProp::BigRock, P - FVector(0.f, 0.f, 60.f), Deco.FRandRange(0.f, 360.f), Deco.FRandRange(0.45f, 1.15f));
		}
	}

	// ---- the next city on the horizon, burning, and mountains all around ----
	const FVector SkyDir = FRotator(0.f, Deco.FRandRange(0.f, 360.f), 0.f).Vector();
	const FVector SkyLat(-SkyDir.Y, SkyDir.X, 0.f);
	TArray<FVector> Towers;
	for (int32 n = 0; n < 16; ++n)
	{
		const FVector P = SkyDir * (Half + 16000.f + Deco.FRandRange(-2500.f, 7000.f)) + SkyLat * Deco.FRandRange(-10000.f, 10000.f);
		AddProp(EDHProp::Skyscraper, P, 90.f * Deco.RandRange(0, 3), Deco.FRandRange(0.3f, 0.75f));
		Towers.Add(P);
	}
	for (int32 n = 0; n < 3 && n < Towers.Num(); ++n)
	{
		AddPropAt(EDHProp::Smoke, Towers[Deco.RandRange(0, Towers.Num() - 1)] + FVector(0.f, 0.f, Deco.FRandRange(0.f, 4000.f)), WindYaw, FVector(Deco.FRandRange(5.f, 8.f)));
	}
	const int32 NumMountains = 18;
	const float MountainR = Half + 40000.f;
	for (int32 n = 0; n < NumMountains; ++n)
	{
		const float A = n * 360.f / NumMountains + Deco.FRandRange(-6.f, 6.f);
		const FVector P = FRotator(0.f, A, 0.f).Vector() * MountainR * Deco.FRandRange(0.95f, 1.12f) - FVector(0.f, 0.f, 200.f);
		const float S = Deco.FRandRange(3.2f, 4.4f);
		AddPropAt(EDHProp::Mountain, P, Deco.FRandRange(0.f, 360.f), FVector(S, S, Deco.FRandRange(4.f, 7.5f)));
	}
}

void ADHCityGenerator::DressStreets()
{
	const float Half = GetHalfExtent();
	const float Pitch = BlockSize + StreetWidth;
	const float HalfB = BlockSize * 0.5f;
	const float WindYaw = (float)(FMath::Abs(Seed) % 360);
	auto Busy = [&](int32 bx, int32 by)
	{
		if (bx < 0 || by < 0 || bx >= GridSize || by >= GridSize)
		{
			return false;
		}
		const EDistrict D = (EDistrict)BlockDistricts[by * GridSize + bx];
		return D == EDistrict::Downtown || D == EDistrict::Residential || D == EDistrict::Shops || D == EDistrict::Hospital || D == EDistrict::Police || D == EDistrict::GasStation;
	};
	for (int32 bx = 0; bx < GridSize; ++bx)
	{
		for (int32 by = 0; by < GridSize; ++by)
		{
			const FVector C(-Half + StreetWidth + bx * Pitch + HalfB, -Half + StreetWidth + by * Pitch + HalfB, 0.f);
			if (!Busy(bx, by))
			{
				continue;
			}
			// cables sagging across the street from lamp post to lamp post
			for (int32 Side = 0; Side < 2; ++Side)
			{
				if (!Busy(bx + (Side == 0), by + (Side == 1)))
				{
					continue;
				}
				const FVector Out = Side == 0 ? FVector(1.f, 0.f, 0.f) : FVector(0.f, 1.f, 0.f);
				const FVector Along(-Out.Y, Out.X, 0.f);
				for (int32 n = 0; n < 4; ++n)
				{
					if (Deco.FRand() > 0.4f)
					{
						continue;
					}
					const float T = -HalfB * 0.75f + n * HalfB * 0.5f + Deco.FRandRange(-30.f, 30.f);
					const FVector A = C + Out * (HalfB - 60.f) + Along * T + FVector(0.f, 0.f, 610.f);
					const FVector B = A + Out * (StreetWidth + 120.f) + Along * Deco.FRandRange(-150.f, 150.f);
					const float Span = FVector::Dist(A, B);
					AddPropAt(EDHProp::OverheadWire, A, (B - A).Rotation().Yaw + 180.f, FVector(Span / 860.f, 1.f, Deco.FRandRange(0.7f, 1.4f)));
				}
			}
			// someone's stash at a corner
			if (Deco.FRand() < 0.3f)
			{
				const float CX = Deco.RandBool() ? 1.f : -1.f;
				const float CY = Deco.RandBool() ? 1.f : -1.f;
				AddLoot(C + FVector(CX * (HalfB - 120.f), CY * (HalfB - 260.f), 20.f), Deco.FRandRange(0.f, 360.f), EDHContainer::Stash);
			}
		}
	}
	// wrecks still burning, smoke over the roofs
	auto Coord = [&](int32 i) { return -Half + StreetWidth * 0.5f + i * Pitch; };
	int32 Burning = 0;
	for (int32 Try = 0; Try < 40 && Burning < 6; ++Try)
	{
		const bool bAlongY = Deco.RandBool();
		const float Co = Coord(Deco.RandRange(0, GridSize));
		const float Along = Deco.FRandRange(-Half + 900.f, Half - 900.f);
		const FVector Pos = bAlongY ? FVector(Co + Deco.FRandRange(-250.f, 250.f), Along, 70.f) : FVector(Along, Co + Deco.FRandRange(-250.f, 250.f), 70.f);
		bool bFree = true;
		for (const FVector& S : ClearSpots)
		{
			bFree &= FVector::DistSquared2D(S, Pos) > FMath::Square(900.f);
		}
		for (const FVector& S : PlayerSpawnSpots)
		{
			bFree &= FVector::DistSquared2D(S, Pos) > FMath::Square(1500.f);
		}
		if (!bFree)
		{
			continue;
		}
		AddCar(Pos, (bAlongY ? 90.f : 0.f) + Deco.FRandRange(-30.f, 30.f), 0.f, false, &Deco);
		AddFire(Pos + FVector(0.f, 0.f, 50.f), Deco.FRandRange(150.f, 230.f), 4500.f);
		if (Burning < 3)
		{
			AddPropAt(EDHProp::Smoke, Pos + FVector(0.f, 0.f, 150.f), WindYaw, FVector(Deco.FRandRange(1.4f, 2.2f)));
		}
		ClearSpots.Add(Pos);
		++Burning;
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
		SetActorTickEnabled(true);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		GetWorld()->SpawnActor<ADHEnvironment>(ADHEnvironment::StaticClass(), FTransform::Identity, P);
	}

	UStaticMesh* Cube = DHAssets::Mesh(EDHShape::Cube);
	for (UInstancedStaticMeshComponent* ISM : { GroundISM, RoadISM, PatchISM, LineISM, CrosswalkISM, SidewalkISM, GrassISM, BuildingISM_A, BuildingISM_B, BuildingISM_C, HospitalISM,
		WindowISM, CarISM, DebrisISM, ConcreteISM, MilitaryISM, MetalISM, RedISM, LightISM, PropISM, RampISM, SlabISM, StepISM, FloorISM })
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
	DHAssets::Tint(StepISM,       FLinearColor(0.42f, 0.41f, 0.38f));
	DHAssets::Tint(FloorISM,      FLinearColor(0.33f, 0.32f, 0.30f));

	// Custom models from Project Settings > Dead Hour Assets (optional)
	const UDHAssetSettings* Settings = UDHAssetSettings::Get();
	// textured surfaces replace the plain tints where the settings name one
	TArray<UInstancedStaticMeshComponent*> AllISMs;
	GetComponents(AllISMs);
	for (UInstancedStaticMeshComponent* ISM : AllISMs)
	{
		if (const TSoftObjectPtr<UMaterialInterface>* Surface = Settings->CitySurfaces.Find(ISM->GetFName()))
		{
			if (UMaterialInterface* Mat = DHAssets::Load(*Surface)) ISM->SetMaterial(0, Mat);
		}
	}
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
		if (UStaticMesh* Loaded = DHAssets::Load(Pair.Value)) PropModels.FindOrAdd(Pair.Key).Add(Loaded);
	}
	for (const FDHPropVariant& Variant : Settings->PropVariants)
	{
		if (UStaticMesh* Loaded = DHAssets::Load(Variant.Mesh)) PropModels.FindOrAdd(Variant.Prop).AddUnique(Loaded);
	}
	// wall, window, door, parapet and floor pieces of each building style (boxes where one is missing)
	Styles.Reset();
	Styles.SetNum(4);
	for (int32 s = 0; s < FMath::Min(4, Settings->BuildingStyles.Num()); ++s)
	{
		const FDHBuildingStyle& St = Settings->BuildingStyles[s];
		Styles[s].Pieces[(int32)EPiece::Wall] = DHAssets::Load(St.Wall);
		Styles[s].Pieces[(int32)EPiece::Window] = DHAssets::Load(St.Window);
		Styles[s].Pieces[(int32)EPiece::Door] = DHAssets::Load(St.Door);
		Styles[s].Pieces[(int32)EPiece::ShortWall] = DHAssets::Load(St.ShortWall);
		Styles[s].Floor = DHAssets::Load(St.Floor);
	}
	LoadKits();

	Rng.Initialize(Seed);
	Deco.Initialize(Seed * 31 + 7);
	LootSpots.Reset();
	CampSpots.Reset();
	PlayerSpawnSpots.Reset();
	WorkbenchSpots.Reset();
	BarrelSpots.Reset();
	InteriorFloors.Reset();
	HouseSpots.Reset();
	WalkIns.Reset();
	ClearSpots.Reset();
	MapShapes.Reset();

	const float Pitch = BlockSize + StreetWidth;
	const float Half = GetHalfExtent();
	const int32 Mid = GridSize / 2;

	// Ground (out to the mountains on the horizon: the horde gathers outside the city)
	AddBox(GroundISM, FVector(0.f, 0.f, -50.f), FVector(Half * 2.f + 160000.f, Half * 2.f + 160000.f, 100.f));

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
			if (bArena && bx == Mid && by == Mid)
			{
				continue;   // Last Stand's arena takes the middle block (BuildArena)
			}
			CurrentDistrict = District;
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
			case EDistrict::Police:       BuildPolice(BlockCenter); break;
			case EDistrict::Shops:        BuildShops(BlockCenter); break;
			}
			BuildStreetFurniture(BlockCenter, District);
		}
	}
	BuildStreets();
	BuildOutskirts();
	DressStreets();
	if (bArena)
	{
		BuildArena();
	}
	else if (bCampaign)
	{
		BuildCampaign();
	}
	for (int32 i = 0; i < WalkIns.Num(); ++i)
	{
		UE_LOG(LogTemp, Verbose, TEXT("City: walk-in %d at %s, %.0f x %.0f x %.0f"), i, *WalkIns[i].Xform.GetLocation().ToString(), WalkIns[i].Size.X, WalkIns[i].Size.Y, WalkIns[i].Size.Z);
	}
	UE_LOG(LogTemp, Log, TEXT("City: %d walk-in buildings, %d custom meshes"), WalkIns.Num(), CustomISMs.Num());
}

void ADHCityGenerator::SpawnGameplayActors()
{
	if (!HasAuthority())
	{
		return;
	}
	// Last Stand: the city around the arena is only scenery (BuildArena left the arena's own starts)
	if (bArena)
	{
		LootSpots.Reset();
		WorkbenchSpots.Reset();
		BarrelSpots.Reset();
		InteriorFloors.Reset();
	}
	// a campaign chapter: no workbenches and traders (nothing is bought), the containers stay
	if (bCampaign)
	{
		WorkbenchSpots.Reset();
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
		if (APlayerStart* Start = GetWorld()->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), Spot, FaceCenter, P))
		{
			Start->Tags.Add(CityStartTag); // the empty map's own start sits in the middle of the city
		}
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
			EDHContainer Kind = EDHContainer::Crate;
			switch ((EUse)Floor.Use)
			{
			case EUse::Office:   Kind = K < 0.2f ? EDHContainer::Medical : EDHContainer::Crate; break;
			case EUse::Home:     Kind = K < 0.25f ? EDHContainer::Medical : (K < 0.4f ? EDHContainer::Shelf : EDHContainer::Crate); break;
			case EUse::Medical:  Kind = K < 0.7f ? EDHContainer::Medical : EDHContainer::Crate; break;
			case EUse::Food:     Kind = K < 0.6f ? EDHContainer::Shelf : EDHContainer::Crate; break;
			case EUse::Police:   Kind = K < 0.3f ? EDHContainer::Locker : (K < 0.45f ? EDHContainer::Medical : (K < 0.55f ? EDHContainer::Military : EDHContainer::Crate)); break;
			case EUse::Weapons:  Kind = K < 0.35f ? EDHContainer::GunRack : (K < 0.5f ? EDHContainer::Military : EDHContainer::Crate); break;
			case EUse::Military: Kind = K < 0.55f ? EDHContainer::Military : (K < 0.7f ? EDHContainer::Medical : EDHContainer::Crate); break;
			default:             Kind = K < 0.22f ? EDHContainer::Medical : (K < 0.3f ? EDHContainer::Military : EDHContainer::Crate); break;
			}
			const float Yaw = Floor.Xform.Rotator().Yaw + 90.f * R.RandRange(0, 3);
			ADHLootContainer::SpawnContainer(World, Kind, FTransform(FRotator(0.f, Yaw, 0.f), Hit.ImpactPoint + FVector(0.f, 0.f, ADHLootContainer::HalfHeight(Kind) + 1.f)));
			++Spawned;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("City: %d houses, %d walk-in buildings, %d floors, %d containers inside"), HouseSpots.Num(), WalkIns.Num(), InteriorFloors.Num(), Spawned);
}

// ----------------------------------------------------------------------------
// Last Stand: a walled arena in the middle of the dead city
// ----------------------------------------------------------------------------

void ADHCityGenerator::ClearMiddle(float Extent)
{
	auto Inside = [Extent](const FVector& P) { return FMath::Abs(P.X) < Extent && FMath::Abs(P.Y) < Extent; };
	TArray<UInstancedStaticMeshComponent*> ISMs;
	GetComponents(ISMs);
	for (UInstancedStaticMeshComponent* ISM : ISMs)
	{
		const UStaticMesh* Mesh = ISM->GetStaticMesh();
		if (!Mesh)
		{
			continue;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		TArray<int32> Remove;
		for (int32 i = 0; i < ISM->GetInstanceCount(); ++i)
		{
			FTransform X;
			ISM->GetInstanceTransform(i, X, true);
			const FBox World = Bounds.TransformBy(X);
			const FVector Size = World.GetSize();
			// small pieces only: the roads and the block's slab run on under the arena floor
			if (FMath::Max(Size.X, Size.Y) < 1500.f && Inside(World.GetCenter()))
			{
				Remove.Add(i);
			}
		}
		if (Remove.Num() > 0)
		{
			ISM->RemoveInstances(Remove);
		}
	}
	for (int32 i = Fires.Num() - 1; i >= 0; --i)
	{
		if (Fires[i] && Inside(Fires[i]->GetComponentLocation()))
		{
			Fires[i]->DestroyComponent();
			Fires.RemoveAt(i);
		}
	}
	LampLights.RemoveAll([&](const FVector& L) { return Inside(L); });
	MapShapes.RemoveAll([&](const FMapShape& M) { return Inside(FVector(M.Center, 0.f)) && FMath::Max(M.Half.X, M.Half.Y) < 750.f; });
}

void ADHCityGenerator::AddArenaLamp(const FVector& Base, const FVector& Out)
{
	const float Yaw = Out.Rotation().Yaw;
	AddBox(MetalISM, Base + FVector(0.f, 0.f, 325.f), FVector(16.f, 16.f, 650.f), Yaw);
	AddBox(MetalISM, Base + Out * 80.f + FVector(0.f, 0.f, 645.f), FVector(170.f, 10.f, 10.f), Yaw);
	AddProp(EDHProp::LampHead, Base + Out * 150.f + FVector(0.f, 0.f, 627.f), Yaw - 90.f);
	LampLights.Add(Base + Out * 150.f + FVector(0.f, 0.f, 615.f));
}

void ADHCityGenerator::BuildArena()
{
	// a square of 16 x 16 wall pieces (56 m) on the middle block and most of its ring street; the 7 m of street
	// left outside it is where the infected gather
	const float Z = 24.f;   // top of the arena floor
	ClearMiddle(BlockSize * 0.5f + StreetWidth - 100.f);
	Arena = FArenaLayout();
	Arena.Half = 0.5f * ArenaCells * Module;
	Arena.Map = ArenaMap < DHArenaMap::Count ? ArenaMap : DHArenaMap::Yard;
	ArenaOpenings.Reset();
	PlayerSpawnSpots.Reset();
	FRandomStream R(Seed * 13 + 5);   // its own stream: the city around stays the seed's city
	switch (Arena.Map)
	{
	case DHArenaMap::Factory: BuildArenaFactory(Z, R); break;
	case DHArenaMap::OldTown: BuildArenaOldTown(Z, R); break;
	case DHArenaMap::Bunker:  BuildArenaBunker(Z, R); break;
	default:                  BuildArenaYard(Z, R); break;
	}
	Arena.NumZones = 0;
	for (const int8 Cell : Arena.Cells)
	{
		Arena.NumZones = FMath::Max(Arena.NumZones, Cell + 1);
	}
	UE_LOG(LogTemp, Log, TEXT("Arena: %s, %d yards, %d breaches, %d gates, %d stations"), *DHArenaMap::Name(Arena.Map), Arena.NumZones, Arena.Breaches.Num(), Arena.Gates.Num(), Arena.Spots.Num());
}

void ADHCityGenerator::BuildArenaYard(float Z, FRandomStream& R)
{
	// four yards of 8 x 8 wall pieces (28 m) in a square
	const float H = Arena.Half;
	auto Coord = [&](int32 i) { return -H + Module * 0.5f + i * Module; };
	for (int32 X = 0; X < ArenaCells; ++X)
	{
		for (int32 Y = 0; Y < ArenaCells; ++Y)
		{
			// 0 south-west (the start), 1 south-east, 2 north-west, 3 north-east
			Arena.Cells[X * ArenaCells + Y] = (X >= ArenaCells / 2 ? 2 : 0) + (Y >= ArenaCells / 2 ? 1 : 0);
		}
	}

	// floors: asphalt in the start yard and the far one, concrete in the other two
	AddBox(RoadISM,     FVector(-H * 0.5f, -H * 0.5f, Z * 0.5f), FVector(H, H, Z));
	AddBox(SidewalkISM, FVector(-H * 0.5f,  H * 0.5f, Z * 0.5f), FVector(H, H, Z));
	AddBox(SidewalkISM, FVector( H * 0.5f, -H * 0.5f, Z * 0.5f), FVector(H, H, Z));
	AddBox(RoadISM,     FVector( H * 0.5f,  H * 0.5f, Z * 0.5f), FVector(H, H, Z));

	// walls two storeys high, of 16 pieces each; Gaps are left open at the bottom (the top piece stays as a lintel)
	auto WallLine = [&](bool bAlongX, float Fixed, EStyle Style, std::initializer_list<int32> Gaps)
	{
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector P = bAlongX ? FVector(Coord(i), Fixed, Z) : FVector(Fixed, Coord(i), Z);
			const float Yaw = bAlongX ? 90.f : 0.f;
			bool bGap = false;
			for (const int32 G : Gaps) bGap |= G == i;
			if (!bGap)
			{
				AddPiece(Style, EPiece::Wall, P, Yaw);
			}
			AddPiece(Style, EPiece::Wall, P + FVector(0.f, 0.f, Storey), Yaw);
		}
		const FVector Mid = bAlongX ? FVector(0.f, Fixed, 0.f) : FVector(Fixed, 0.f, 0.f);
		AddMapShape(Mid, bAlongX ? FVector2D(2.f * H, 60.f) : FVector2D(60.f, 2.f * H), 0.f, MapMilitary);
	};
	WallLine(false, -H, EStyle::Stone, { 2, 13 });    // south: breaches of yards 0 and 1
	WallLine(false,  H, EStyle::Stone, { 2, 13 });    // north: yards 2 and 3
	WallLine(true,  -H, EStyle::Stone, { 5, 10 });    // west: yards 0 and 2
	WallLine(true,   H, EStyle::Stone, { 5, 10 });    // east: yards 1 and 3
	WallLine(true,  0.f, EStyle::Metal, { 3, 12 });   // inner, along X: gates 0-1 and 2-3
	WallLine(false, 0.f, EStyle::Metal, { 3, 12 });   // inner, along Y: gates 0-2 and 1-3
	for (const FVector2D& P : { FVector2D(-H, -H), FVector2D(-H, H), FVector2D(H, -H), FVector2D(H, H),
		FVector2D(-H, 0.f), FVector2D(H, 0.f), FVector2D(0.f, -H), FVector2D(0.f, H), FVector2D(0.f, 0.f) })
	{
		AddBox(ConcreteISM, FVector(P.X, P.Y, Z + Storey), FVector(70.f, 70.f, 2.f * Storey + 20.f));
	}

	// breaches: the infected come in here; a little rubble outside each, clear of the hole
	auto Breach = [&](const FVector& Center, const FVector& Inward, int32 Zone)
	{
		FArenaBreach B;
		B.Center = Center + FVector(0.f, 0.f, Z);
		B.Inward = Inward;
		B.Zone = Zone;
		Arena.Breaches.Add(B);
		const FVector Side(-Inward.Y, Inward.X, 0.f);
		for (const float S : { -1.f, 1.f })
		{
			AddBox(DebrisISM, B.Center - Inward * 90.f + Side * S * (Module * 0.5f + 70.f) + FVector(0.f, 0.f, 25.f),
				FVector(110.f, 90.f, 50.f), Inward.Rotation().Yaw + R.FRandRange(-20.f, 20.f));
		}
	};
	Breach(FVector(-H, Coord(2), 0.f),  FVector(1.f, 0.f, 0.f), 0);
	Breach(FVector(Coord(5), -H, 0.f),  FVector(0.f, 1.f, 0.f), 0);
	Breach(FVector(-H, Coord(13), 0.f), FVector(1.f, 0.f, 0.f), 1);
	Breach(FVector(Coord(5), H, 0.f),   FVector(0.f, -1.f, 0.f), 1);
	Breach(FVector(H, Coord(2), 0.f),   FVector(-1.f, 0.f, 0.f), 2);
	Breach(FVector(Coord(10), -H, 0.f), FVector(0.f, 1.f, 0.f), 2);
	Breach(FVector(H, Coord(13), 0.f),  FVector(-1.f, 0.f, 0.f), 3);
	Breach(FVector(Coord(10), H, 0.f),  FVector(0.f, -1.f, 0.f), 3);

	// gates between the yards: the near ones are cheaper
	auto Gate = [&](const FVector& Center, const FVector& Normal, int32 A, int32 B, int32 Price)
	{
		FArenaGate G;
		G.Center = Center + FVector(0.f, 0.f, Z);
		G.Normal = Normal;
		G.ZoneA = A;
		G.ZoneB = B;
		G.Price = Price;
		Arena.Gates.Add(G);
	};
	Gate(FVector(Coord(3), 0.f, 0.f),  FVector(0.f, 1.f, 0.f), 0, 1, 750);
	Gate(FVector(0.f, Coord(3), 0.f),  FVector(1.f, 0.f, 0.f), 0, 2, 750);
	Gate(FVector(0.f, Coord(12), 0.f), FVector(1.f, 0.f, 0.f), 1, 3, 1000);
	Gate(FVector(Coord(12), 0.f, 0.f), FVector(0.f, 1.f, 0.f), 2, 3, 1000);

	// stations: guns on the walls (stronger the further in), the lucky crate, boost injectors and the forge
	auto Spot = [&](const FVector& At, const FVector& Facing, EDHStation Kind, int32 Price, EDHWeaponId Weapon = EDHWeaponId::None, EDHBoost Boost = EDHBoost::Tough)
	{
		FArenaSpot S;
		S.Xform = FTransform(Facing.Rotation(), At + FVector(0.f, 0.f, Z));
		S.Kind = Kind;
		S.Price = Price;
		S.Weapon = Weapon;
		S.Boost = Boost;
		S.Zone = Arena.ZoneOf(At + Facing * 100.f);
		Arena.Spots.Add(S);
	};
	const float Face = 18.f;   // in front of the wall's face
	Spot(FVector(-H + Face, Coord(5), 0.f),  FVector(1.f, 0.f, 0.f),  EDHStation::WallWeapon, 500,  EDHWeaponId::Pistol);
	Spot(FVector(Coord(2), -H + Face, 0.f),  FVector(0.f, 1.f, 0.f),  EDHStation::WallWeapon, 500,  EDHWeaponId::M45);
	Spot(FVector(-Face, Coord(6), 0.f),      FVector(-1.f, 0.f, 0.f), EDHStation::WallWeapon, 1000, EDHWeaponId::Mac);
	Spot(FVector(Coord(2), H - Face, 0.f),   FVector(0.f, -1.f, 0.f), EDHStation::WallWeapon, 1200, EDHWeaponId::Shotgun);
	Spot(FVector(-Face, Coord(9), 0.f),      FVector(-1.f, 0.f, 0.f), EDHStation::WallWeapon, 1500, EDHWeaponId::SMG);
	Spot(FVector(Coord(13), -H + Face, 0.f), FVector(0.f, 1.f, 0.f),  EDHStation::WallWeapon, 1800, EDHWeaponId::AK);
	Spot(FVector(Coord(9), -Face, 0.f),      FVector(0.f, -1.f, 0.f), EDHStation::WallWeapon, 2000, EDHWeaponId::DMR);
	Spot(FVector(Coord(13), H - Face, 0.f),  FVector(0.f, -1.f, 0.f), EDHStation::WallWeapon, 2200, EDHWeaponId::M4A4);
	Spot(FVector(H - Face, Coord(9), 0.f),   FVector(-1.f, 0.f, 0.f), EDHStation::WallWeapon, 2400, EDHWeaponId::AutoShotgun);
	Spot(FVector(-H + 70.f, Coord(9), 0.f),  FVector(1.f, 0.f, 0.f),  EDHStation::Crate, 950);
	Spot(FVector(Coord(6), -60.f, 0.f),      FVector(0.f, -1.f, 0.f), EDHStation::Boost, 2000, EDHWeaponId::None, EDHBoost::Sprinter);
	Spot(FVector(-H + 60.f, Coord(11), 0.f), FVector(1.f, 0.f, 0.f),  EDHStation::Boost, 3000, EDHWeaponId::None, EDHBoost::QuickHands);
	Spot(FVector(H - 60.f, Coord(5), 0.f),   FVector(-1.f, 0.f, 0.f), EDHStation::Boost, 2500, EDHWeaponId::None, EDHBoost::Tough);
	Spot(FVector(60.f, Coord(14), 0.f),      FVector(1.f, 0.f, 0.f),  EDHStation::Boost, 1500, EDHWeaponId::None, EDHBoost::SecondChance);
	Spot(FVector(Coord(9), 70.f, 0.f),       FVector(0.f, 1.f, 0.f),  EDHStation::Forge, 5000);

	// lamps that all still work: one in each outer corner and one by the middle, both shining into the yard
	for (int32 Zone = 0; Zone < 4; ++Zone)
	{
		const float SX = Zone >= 2 ? 1.f : -1.f;
		const float SY = Zone % 2 ? 1.f : -1.f;
		const FVector In = FVector(-SX, -SY, 0.f).GetSafeNormal();
		AddArenaLamp(FVector(SX * (H - 120.f), SY * (H - 120.f), Z), In);
		AddArenaLamp(FVector(SX * 160.f, SY * 160.f, Z), -In);
	}

	// what is left lying about: a fire and a wreck in the start yard, a container yard, sandbags, a workshop
	AddProp(EDHProp::DestroyedBarrel, FVector(-1400.f, -1400.f, Z), 0.f);
	AddFire(FVector(-1400.f, -1400.f, Z + 85.f), 60.f, 2500.f);
	AddCar(FVector(-600.f, -2100.f, Z + 70.f), 80.f, 0.f, false, &R);
	AddProp(EDHProp::BigBox, FVector(-2450.f, -500.f, Z), 10.f);
	AddProp(EDHProp::BigBox, FVector(-2450.f, -360.f, Z), -5.f);
	AddProp(EDHProp::JerseyBarrier, FVector(-1900.f, -800.f, Z), 30.f);

	AddProp(EDHProp::Container, FVector(-1200.f, 1300.f, Z), 90.f);
	AddProp(EDHProp::PalletPile, FVector(-2450.f, 2450.f, Z), 20.f);
	AddCar(FVector(-2150.f, 800.f, Z + 70.f), -20.f, 0.f, false, &R);

	for (int32 s = 0; s < 3; ++s)
	{
		const float Yaw = s * 90.f;
		AddBox(MilitaryISM, FVector(1400.f, -1400.f, Z + 55.f) + FRotator(0.f, Yaw, 0.f).Vector() * 260.f, FVector(110.f, 420.f, 110.f), Yaw);
	}
	AddProp(EDHProp::AmmoCrate, FVector(2450.f, -2400.f, Z), 0.f);
	AddProp(EDHProp::AmmoCrate, FVector(2450.f, -2250.f, Z), 0.f);
	AddProp(EDHProp::Antenna, FVector(2500.f, -500.f, Z), 0.f);

	AddProp(EDHProp::Workbench, FVector(2400.f, 2450.f, Z), 180.f);
	AddProp(EDHProp::Barrel, FVector(2000.f, 2550.f, Z), 0.f);
	AddProp(EDHProp::Barrel, FVector(1880.f, 2560.f, Z), 0.f);
	AddProp(EDHProp::DestroyedBarrel, FVector(1500.f, 1500.f, Z), 0.f);
	AddFire(FVector(1500.f, 1500.f, Z + 85.f), 60.f, 2500.f);
	AddCar(FVector(2300.f, 700.f, Z + 70.f), 10.f, 0.f, true, &R);

	// the survivors start in the south-west yard
	for (const FVector2D& Off : { FVector2D(-250.f, -250.f), FVector2D(250.f, -250.f), FVector2D(-250.f, 250.f), FVector2D(250.f, 250.f) })
	{
		PlayerSpawnSpots.Add(FVector(-1400.f + Off.X, -1400.f + Off.Y, Z + 100.f));
	}
}

// ---- the floor plans drawn on the cell grid ----

namespace
{
	/** One cell over on a side: 0 -X, 1 +X, 2 -Y, 3 +Y. */
	const FIntPoint GArenaStep[4] = { FIntPoint(-1, 0), FIntPoint(1, 0), FIntPoint(0, -1), FIntPoint(0, 1) };

	int32 ArenaCellZone(const ADHCityGenerator::FArenaLayout& L, int32 X, int32 Y)
	{
		const int32 N = ADHCityGenerator::ArenaCells;
		return X < 0 || Y < 0 || X >= N || Y >= N ? -1 : L.Cells[X * N + Y];
	}
}

FVector ADHCityGenerator::ArenaCell(int32 X, int32 Y, float Z) const
{
	return FVector(-Arena.Half + Module * (X + 0.5f), -Arena.Half + Module * (Y + 0.5f), Z);
}

FVector ADHCityGenerator::ArenaEdge(int32 X, int32 Y, int32 Side, float Z) const
{
	return ArenaCell(X, Y, Z) + FVector(GArenaStep[Side].X, GArenaStep[Side].Y, 0.f) * (Module * 0.5f);
}

int32 ADHCityGenerator::ArenaEdgeKey(int32 X, int32 Y, int32 Side)
{
	// the side between a cell and its +X or +Y neighbour belongs to the lower cell
	if (Side == 0)
	{
		--X;
		Side = 1;
	}
	else if (Side == 2)
	{
		--Y;
		Side = 3;
	}
	return ((X + 1) * (ArenaCells + 2) + (Y + 1)) * 2 + (Side == 3 ? 1 : 0);
}

void ADHCityGenerator::ArenaRoom(int32 Zone, int32 X0, int32 Y0, int32 X1, int32 Y1, UInstancedStaticMeshComponent* Floor, float Z)
{
	for (int32 X = X0; X <= X1; ++X)
	{
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			Arena.Cells[X * ArenaCells + Y] = (int8)Zone;
		}
	}
	if (Floor)
	{
		const FVector A = ArenaCell(X0, Y0, 0.f);
		const FVector B = ArenaCell(X1, Y1, 0.f);
		AddBox(Floor, FVector((A.X + B.X) * 0.5f, (A.Y + B.Y) * 0.5f, Z * 0.5f), FVector((X1 - X0 + 1) * Module, (Y1 - Y0 + 1) * Module, Z));
	}
}

void ADHCityGenerator::ArenaBreachAt(int32 X, int32 Y, int32 Side, float Z, FRandomStream& R)
{
	const FIntPoint S = GArenaStep[Side];
	ensureMsgf(ArenaCellZone(Arena, X, Y) >= 0 && ArenaCellZone(Arena, X + S.X, Y + S.Y) < 0, TEXT("Arena: breach %d,%d/%d is not in an outer wall"), X, Y, Side);
	FArenaBreach B;
	B.Center = ArenaEdge(X, Y, Side, Z);
	B.Inward = FVector(-S.X, -S.Y, 0.f);
	B.Zone = ArenaCellZone(Arena, X, Y);
	Arena.Breaches.Add(B);
	ArenaOpenings.Add(ArenaEdgeKey(X, Y, Side));
	// a little rubble outside, clear of the hole
	const FVector Along(-B.Inward.Y, B.Inward.X, 0.f);
	for (const float Sign : { -1.f, 1.f })
	{
		AddBox(DebrisISM, B.Center - B.Inward * 90.f + Along * Sign * (Module * 0.5f + 70.f) + FVector(0.f, 0.f, 25.f),
			FVector(110.f, 90.f, 50.f), B.Inward.Rotation().Yaw + R.FRandRange(-20.f, 20.f));
	}
}

void ADHCityGenerator::ArenaGateAt(int32 X, int32 Y, int32 Side, int32 Price, float Z)
{
	const FIntPoint S = GArenaStep[Side];
	FArenaGate G;
	G.Center = ArenaEdge(X, Y, Side, Z);
	G.Normal = FVector(S.X, S.Y, 0.f);
	G.ZoneA = ArenaCellZone(Arena, X, Y);
	G.ZoneB = ArenaCellZone(Arena, X + S.X, Y + S.Y);
	G.Price = Price;
	ensureMsgf(G.ZoneA >= 0 && G.ZoneB >= 0 && G.ZoneA != G.ZoneB, TEXT("Arena: gate %d,%d/%d does not join two yards"), X, Y, Side);
	Arena.Gates.Add(G);
	ArenaOpenings.Add(ArenaEdgeKey(X, Y, Side));
}

void ADHCityGenerator::ArenaSpotAt(int32 X, int32 Y, int32 Side, EDHStation Kind, int32 Price, float Z, EDHWeaponId Weapon, EDHBoost Boost)
{
	const FIntPoint S = GArenaStep[Side];
	const FVector Facing(-S.X, -S.Y, 0.f);
	// a gun hangs on the wall, the machines stand in front of it
	const float Off = Kind == EDHStation::WallWeapon ? 18.f : Kind == EDHStation::Boost ? 60.f : 70.f;
	const FVector At = ArenaEdge(X, Y, Side, 0.f) + Facing * Off;
	FArenaSpot Spot;
	Spot.Xform = FTransform(Facing.Rotation(), At + FVector(0.f, 0.f, Z));
	Spot.Kind = Kind;
	Spot.Price = Price;
	Spot.Weapon = Weapon;
	Spot.Boost = Boost;
	Spot.Zone = Arena.ZoneOf(At + Facing * 100.f);
	Arena.Spots.Add(Spot);
}

void ADHCityGenerator::ArenaWalls(EStyle Outer, EStyle Inner, float Z)
{
	const float H = Arena.Half;
	constexpr int32 NV = ArenaCells + 1;
	// walls meeting at each corner of the grid: running along Y (AlongY) and along X (AlongX)
	TArray<uint8> AlongY, AlongX;
	AlongY.Init(0, NV * NV);
	AlongX.Init(0, NV * NV);
	for (int32 X = 0; X < ArenaCells; ++X)
	{
		for (int32 Y = 0; Y < ArenaCells; ++Y)
		{
			const int32 Zone = ArenaCellZone(Arena, X, Y);
			if (Zone < 0)
			{
				continue;
			}
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const int32 Other = ArenaCellZone(Arena, X + GArenaStep[Side].X, Y + GArenaStep[Side].Y);
				if (Other == Zone || (Other >= 0 && Other < Zone))
				{
					continue;   // the same yard, or drawn from the other one
				}
				const bool bAlongX = Side >= 2;
				const float Yaw = bAlongX ? 90.f : 0.f;
				const EStyle Style = Other < 0 ? Outer : Inner;
				const FVector P = ArenaEdge(X, Y, Side, Z);
				// two storeys high; an opening keeps the top piece as its lintel
				if (!ArenaOpenings.Contains(ArenaEdgeKey(X, Y, Side)))
				{
					AddPiece(Style, EPiece::Wall, P, Yaw);
				}
				AddPiece(Style, EPiece::Wall, P + FVector(0.f, 0.f, Storey), Yaw);
				AddMapShape(FVector(P.X, P.Y, 0.f), bAlongX ? FVector2D(Module, 60.f) : FVector2D(60.f, Module), 0.f, MapMilitary);
				if (bAlongX)
				{
					const int32 VY = Y + (Side == 3 ? 1 : 0);
					++AlongX[X * NV + VY];
					++AlongX[(X + 1) * NV + VY];
				}
				else
				{
					const int32 VX = X + (Side == 1 ? 1 : 0);
					++AlongY[VX * NV + Y];
					++AlongY[VX * NV + Y + 1];
				}
			}
		}
	}
	// a post wherever walls turn or meet, none along a straight run
	for (int32 VX = 0; VX < NV; ++VX)
	{
		for (int32 VY = 0; VY < NV; ++VY)
		{
			const int32 A = AlongY[VX * NV + VY];
			const int32 B = AlongX[VX * NV + VY];
			if (A + B == 0 || (A == 2 && B == 0) || (A == 0 && B == 2))
			{
				continue;
			}
			AddBox(ConcreteISM, FVector(-H + VX * Module, -H + VY * Module, Z + Storey), FVector(70.f, 70.f, 2.f * Storey + 20.f));
		}
	}
}

void ADHCityGenerator::BuildArenaFactory(float Z, FRandomStream& R)
{
	// a works yard: the loading dock (the start), the store behind it, the long machine hall in the middle, the
	// offices and the boiler house beyond it (one doorway between those two)
	ArenaRoom(0, 0, 0, 5, 6, RoadISM, Z);         // loading dock
	ArenaRoom(1, 0, 7, 5, 15, SidewalkISM, Z);    // store
	ArenaRoom(2, 6, 0, 11, 15, SidewalkISM, Z);   // machine hall
	ArenaRoom(3, 12, 0, 15, 5, SidewalkISM, Z);   // offices
	ArenaRoom(4, 12, 6, 15, 15, RoadISM, Z);      // boiler house

	ArenaBreachAt(0, 2, 0, Z, R);
	ArenaBreachAt(3, 0, 2, Z, R);
	ArenaBreachAt(0, 11, 0, Z, R);
	ArenaBreachAt(3, 15, 3, Z, R);
	ArenaBreachAt(8, 0, 2, Z, R);
	ArenaBreachAt(9, 15, 3, Z, R);
	ArenaBreachAt(15, 2, 1, Z, R);
	ArenaBreachAt(13, 0, 2, Z, R);
	ArenaBreachAt(15, 10, 1, Z, R);
	ArenaBreachAt(13, 15, 3, Z, R);

	ArenaGateAt(2, 6, 3, 750, Z);     // dock -> store
	ArenaGateAt(5, 3, 1, 1000, Z);    // dock -> hall
	ArenaGateAt(5, 12, 1, 1000, Z);   // store -> hall
	ArenaGateAt(11, 2, 1, 1250, Z);   // hall -> offices
	ArenaGateAt(11, 11, 1, 1250, Z);  // hall -> boiler house
	ArenaGateAt(14, 5, 3, 0, Z);      // offices <-> boiler house: always open
	ArenaWalls(EStyle::Stone, EStyle::Metal, Z);

	ArenaSpotAt(1, 0, 2, EDHStation::WallWeapon, 500, Z, EDHWeaponId::Pistol);
	ArenaSpotAt(0, 4, 0, EDHStation::WallWeapon, 500, Z, EDHWeaponId::M45);
	ArenaSpotAt(5, 5, 1, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::CoachGun);
	ArenaSpotAt(1, 15, 3, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::Mac);
	ArenaSpotAt(0, 14, 0, EDHStation::WallWeapon, 1200, Z, EDHWeaponId::Shotgun);
	ArenaSpotAt(5, 8, 1, EDHStation::Crate, 950, Z);
	ArenaSpotAt(4, 7, 2, EDHStation::Boost, 2000, Z, EDHWeaponId::None, EDHBoost::Sprinter);
	ArenaSpotAt(6, 1, 0, EDHStation::WallWeapon, 1250, Z, EDHWeaponId::HandCannon);
	ArenaSpotAt(6, 7, 0, EDHStation::WallWeapon, 1500, Z, EDHWeaponId::SMG);
	ArenaSpotAt(11, 7, 1, EDHStation::WallWeapon, 1800, Z, EDHWeaponId::AK);
	ArenaSpotAt(11, 14, 1, EDHStation::WallWeapon, 1600, Z, EDHWeaponId::Burst);
	ArenaSpotAt(6, 14, 0, EDHStation::Boost, 2500, Z, EDHWeaponId::None, EDHBoost::Tough);
	ArenaSpotAt(12, 4, 0, EDHStation::WallWeapon, 2200, Z, EDHWeaponId::M4A4);
	ArenaSpotAt(15, 4, 1, EDHStation::Boost, 1500, Z, EDHWeaponId::None, EDHBoost::SecondChance);
	ArenaSpotAt(15, 7, 1, EDHStation::WallWeapon, 2000, Z, EDHWeaponId::DMR);
	ArenaSpotAt(15, 13, 1, EDHStation::WallWeapon, 2400, Z, EDHWeaponId::AutoShotgun);
	ArenaSpotAt(12, 8, 0, EDHStation::Forge, 5000, Z);
	ArenaSpotAt(14, 15, 3, EDHStation::Boost, 3000, Z, EDHWeaponId::None, EDHBoost::QuickHands);

	// lamps in the corners, shining into the rooms
	auto Lamp = [&](int32 X, int32 Y, float DX, float DY)
	{
		AddArenaLamp(ArenaCell(X, Y, Z) - FVector(DX, DY, 0.f) * (Module * 0.5f - 120.f), FVector(DX, DY, 0.f).GetSafeNormal());
	};
	Lamp(0, 0, 1.f, 1.f);
	Lamp(0, 15, 1.f, -1.f);
	Lamp(6, 0, 1.f, 1.f);
	Lamp(11, 0, -1.f, 1.f);
	Lamp(6, 15, 1.f, -1.f);
	Lamp(11, 15, -1.f, -1.f);
	Lamp(15, 0, -1.f, 1.f);
	Lamp(15, 15, -1.f, -1.f);

	// the dock: a lorry and pallets at the ramp, a fire in a barrel
	AddCar(ArenaCell(1, 4, Z + 70.f) + FVector(60.f, 0.f, 0.f), 0.f, 0.f, false, &R);
	AddProp(EDHProp::Container, ArenaCell(5, 1, Z) + FVector(-40.f, 0.f, 0.f), 0.f);
	AddProp(EDHProp::PalletPile, ArenaCell(0, 6, Z) + FVector(-40.f, 40.f, 0.f), 15.f);
	AddProp(EDHProp::JerseyBarrier, ArenaCell(4, 5, Z), 0.f);
	AddProp(EDHProp::DestroyedBarrel, ArenaCell(3, 3, Z) + FVector(150.f, 150.f, 0.f), 0.f);
	AddFire(ArenaCell(3, 3, Z + 85.f) + FVector(150.f, 150.f, 0.f), 60.f, 2500.f);

	// the store: rows of shelves and crates
	for (const int32 X : { 2, 4 })
	{
		for (int32 Y = 9; Y <= 13; Y += 2)
		{
			AddProp(EDHProp::Shelf, ArenaCell(X, Y, Z) + FVector(80.f, 0.f, 0.f), 0.f);
		}
	}
	AddProp(EDHProp::BigBox, ArenaCell(5, 15, Z) + FVector(0.f, 60.f, 0.f), 0.f);
	AddProp(EDHProp::Box, ArenaCell(5, 14, Z) + FVector(60.f, 0.f, 0.f), 10.f);
	AddProp(EDHProp::PalletPile, ArenaCell(0, 8, Z) + FVector(-30.f, 0.f, 0.f), -10.f);

	// the hall: three machines down the middle, the roof's girders overhead
	for (const int32 Y : { 4, 8, 12 })
	{
		const FVector C = (ArenaCell(8, Y, Z) + ArenaCell(9, Y, Z)) * 0.5f;
		AddBox(MetalISM, C + FVector(0.f, 0.f, 90.f), FVector(420.f, 260.f, 180.f));
		AddBox(MilitaryISM, C + FVector(-80.f, 0.f, 230.f), FVector(160.f, 160.f, 100.f));
		AddProp(EDHProp::ElectricBox, C + FVector(260.f, 0.f, 0.f), 90.f);
	}
	for (int32 Y = 1; Y < ArenaCells; Y += 2)
	{
		const FVector C = (ArenaCell(6, Y, Z) + ArenaCell(11, Y, Z)) * 0.5f;
		AddBox(MetalISM, C + FVector(0.f, 0.f, 2.f * Storey - 40.f), FVector(6.f * Module, 24.f, 40.f));
	}
	AddProp(EDHProp::CableRoll, ArenaCell(10, 6, Z) + FVector(60.f, 0.f, 0.f), 0.f);
	AddProp(EDHProp::PalletPile, ArenaCell(7, 10, Z) + FVector(-60.f, 0.f, 0.f), 30.f);

	// the offices: desks and cabinets
	AddProp(EDHProp::Desk, ArenaCell(14, 3, Z), 90.f);
	AddProp(EDHProp::Chair, ArenaCell(14, 2, Z) + FVector(0.f, 60.f, 0.f), 0.f);
	AddProp(EDHProp::Cabinet, ArenaCell(14, 0, Z) + FVector(0.f, -110.f, 0.f), 90.f);
	AddProp(EDHProp::Couch, ArenaCell(12, 1, Z) + FVector(-110.f, 0.f, 0.f), 0.f);

	// the boiler house: tanks, drums and a fire
	AddProp(EDHProp::WaterTank, ArenaCell(14, 9, Z), 0.f);
	AddProp(EDHProp::WaterTank, ArenaCell(14, 12, Z) + FVector(0.f, 60.f, 0.f), 0.f);
	AddProp(EDHProp::Barrel, ArenaCell(12, 14, Z) + FVector(-80.f, 80.f, 0.f), 0.f);
	AddProp(EDHProp::Barrel, ArenaCell(12, 14, Z) + FVector(10.f, 100.f, 0.f), 0.f);
	AddProp(EDHProp::PlasticBarrel, ArenaCell(12, 15, Z) + FVector(-90.f, 60.f, 0.f), 0.f);
	AddProp(EDHProp::DestroyedBarrel, ArenaCell(13, 7, Z), 0.f);
	AddFire(ArenaCell(13, 7, Z + 85.f), 60.f, 2500.f);

	for (const FVector2D& Off : { FVector2D(-250.f, -250.f), FVector2D(250.f, -250.f), FVector2D(-250.f, 250.f), FVector2D(250.f, 250.f) })
	{
		PlayerSpawnSpots.Add(ArenaCell(2, 3, Z + 100.f) + FVector(Off.X, Off.Y, 0.f));
	}
}

void ADHCityGenerator::BuildArenaOldTown(float Z, FRandomStream& R)
{
	// a market square with four lanes off it; the south lane is the start, and the infected climb in at the
	// square's corners as well as at the lanes
	ArenaRoom(0, 6, 0, 9, 3, RoadISM, Z);         // south lane
	ArenaRoom(1, 4, 4, 11, 11, SidewalkISM, Z);   // market square
	ArenaRoom(2, 0, 6, 3, 9, RoadISM, Z);         // west lane
	ArenaRoom(3, 12, 6, 15, 9, RoadISM, Z);       // east lane
	ArenaRoom(4, 6, 12, 9, 15, SidewalkISM, Z);   // churchyard

	ArenaBreachAt(6, 1, 0, Z, R);
	ArenaBreachAt(9, 2, 1, Z, R);
	ArenaBreachAt(4, 4, 0, Z, R);
	ArenaBreachAt(11, 4, 2, Z, R);
	ArenaBreachAt(11, 11, 1, Z, R);
	ArenaBreachAt(4, 11, 3, Z, R);
	ArenaBreachAt(0, 7, 0, Z, R);
	ArenaBreachAt(2, 9, 3, Z, R);
	ArenaBreachAt(15, 8, 1, Z, R);
	ArenaBreachAt(13, 6, 2, Z, R);
	ArenaBreachAt(7, 15, 3, Z, R);
	ArenaBreachAt(9, 13, 1, Z, R);

	ArenaGateAt(7, 3, 3, 750, Z);     // lane -> square
	ArenaGateAt(4, 7, 0, 1000, Z);    // square -> west lane
	ArenaGateAt(11, 8, 1, 1000, Z);   // square -> east lane
	ArenaGateAt(8, 11, 3, 1250, Z);   // square -> churchyard
	ArenaWalls(EStyle::Stone, EStyle::Wood, Z);

	ArenaSpotAt(7, 0, 2, EDHStation::WallWeapon, 500, Z, EDHWeaponId::Pistol);
	ArenaSpotAt(9, 0, 1, EDHStation::WallWeapon, 500, Z, EDHWeaponId::M45);
	ArenaSpotAt(6, 3, 0, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::CoachGun);
	ArenaSpotAt(4, 9, 0, EDHStation::Crate, 950, Z);
	ArenaSpotAt(9, 4, 2, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::Mac);
	ArenaSpotAt(11, 6, 1, EDHStation::WallWeapon, 1200, Z, EDHWeaponId::Shotgun);
	ArenaSpotAt(6, 11, 3, EDHStation::WallWeapon, 1500, Z, EDHWeaponId::SMG);
	ArenaSpotAt(0, 9, 0, EDHStation::Boost, 3000, Z, EDHWeaponId::None, EDHBoost::QuickHands);
	ArenaSpotAt(1, 6, 2, EDHStation::WallWeapon, 1800, Z, EDHWeaponId::AK);
	ArenaSpotAt(3, 9, 1, EDHStation::WallWeapon, 1250, Z, EDHWeaponId::HandCannon);
	ArenaSpotAt(15, 6, 1, EDHStation::Boost, 2500, Z, EDHWeaponId::None, EDHBoost::Tough);
	ArenaSpotAt(14, 9, 3, EDHStation::WallWeapon, 1600, Z, EDHWeaponId::Burst);
	ArenaSpotAt(12, 6, 0, EDHStation::WallWeapon, 2200, Z, EDHWeaponId::M4A4);
	ArenaSpotAt(6, 14, 0, EDHStation::Forge, 5000, Z);
	ArenaSpotAt(9, 15, 1, EDHStation::Boost, 1500, Z, EDHWeaponId::None, EDHBoost::SecondChance);
	ArenaSpotAt(6, 12, 0, EDHStation::WallWeapon, 2400, Z, EDHWeaponId::AutoShotgun);

	// the fountain in the middle of the square, the speed injector on its south side
	const FVector Mid(0.f, 0.f, Z);
	AddBox(ConcreteISM, Mid + FVector(0.f, 0.f, 40.f), FVector(560.f, 560.f, 80.f));
	AddBox(ConcreteISM, Mid + FVector(0.f, 0.f, 180.f), FVector(110.f, 110.f, 280.f));
	AddBox(MetalISM, Mid + FVector(0.f, 0.f, 360.f), FVector(70.f, 70.f, 80.f));
	{
		FArenaSpot Spot;
		const FVector Facing(0.f, -1.f, 0.f);
		const FVector At = Mid + FVector(0.f, -280.f - 60.f, 0.f);
		Spot.Xform = FTransform(Facing.Rotation(), At);
		Spot.Kind = EDHStation::Boost;
		Spot.Price = 2000;
		Spot.Boost = EDHBoost::Sprinter;
		Spot.Zone = Arena.ZoneOf(At);
		Arena.Spots.Add(Spot);
	}
	for (const FVector2D& D : { FVector2D(1.f, 1.f), FVector2D(-1.f, 1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, -1.f) })
	{
		AddArenaLamp(Mid + FVector(D.X, D.Y, 0.f) * 380.f, FVector(D.X, D.Y, 0.f).GetSafeNormal());
	}

	// market stalls and trees round the square
	AddProp(EDHProp::Parasol, ArenaCell(5, 6, Z), 0.f);
	AddProp(EDHProp::Box, ArenaCell(5, 6, Z) + FVector(90.f, 0.f, 0.f), 15.f);
	AddProp(EDHProp::Parasol, ArenaCell(10, 10, Z), 30.f);
	AddProp(EDHProp::Box, ArenaCell(10, 10, Z) + FVector(-90.f, -60.f, 0.f), -10.f);
	AddProp(EDHProp::Parasol, ArenaCell(10, 6, Z) + FVector(-60.f, 0.f, 0.f), 45.f);
	AddTree(ArenaCell(5, 10, Z), 1.1f);
	AddTree(ArenaCell(10, 7, Z) + FVector(60.f, 0.f, 0.f), 0.9f);

	// the lanes: wrecks, bins and a fire in the start lane
	AddProp(EDHProp::TrashCan, ArenaCell(9, 3, Z) + FVector(120.f, 100.f, 0.f), 0.f);
	AddProp(EDHProp::DestroyedBarrel, ArenaCell(6, 2, Z) + FVector(-100.f, 0.f, 0.f), 0.f);
	AddFire(ArenaCell(6, 2, Z + 85.f) + FVector(-100.f, 0.f, 0.f), 60.f, 2500.f);
	AddCar(ArenaCell(2, 8, Z + 70.f) + FVector(0.f, 60.f, 0.f), 10.f, 0.f, true, &R);
	AddProp(EDHProp::Couch, ArenaCell(2, 6, Z) + FVector(0.f, -100.f, 0.f), 90.f);
	AddCar(ArenaCell(14, 7, Z + 70.f), -5.f, 0.f, false, &R);
	AddProp(EDHProp::PalletPile, ArenaCell(12, 9, Z) + FVector(-40.f, 60.f, 0.f), 20.f);
	AddArenaLamp(ArenaCell(6, 0, Z) - FVector(55.f, 55.f, 0.f), FVector(1.f, 1.f, 0.f).GetSafeNormal());
	AddArenaLamp(ArenaCell(3, 6, Z) + FVector(55.f, -55.f, 0.f), FVector(-1.f, 1.f, 0.f).GetSafeNormal());
	AddArenaLamp(ArenaCell(15, 9, Z) + FVector(55.f, 55.f, 0.f), FVector(-1.f, -1.f, 0.f).GetSafeNormal());

	// the churchyard: rows of stones and an old tree
	for (const float DX : { -90.f, 90.f })
	{
		AddBox(ConcreteISM, ArenaCell(8, 15, Z) + FVector(DX, 0.f, 45.f), FVector(70.f, 22.f, 90.f));
	}
	AddTree(ArenaCell(9, 14, Z) + FVector(60.f, 0.f, 0.f), 1.3f);
	AddArenaLamp(ArenaCell(6, 15, Z) + FVector(-55.f, 55.f, 0.f), FVector(1.f, -1.f, 0.f).GetSafeNormal());

	for (const FVector2D& Off : { FVector2D(-200.f, -150.f), FVector2D(200.f, -150.f), FVector2D(-200.f, 150.f), FVector2D(200.f, 150.f) })
	{
		PlayerSpawnSpots.Add((ArenaCell(7, 2, Z + 100.f) + ArenaCell(8, 2, Z + 100.f)) * 0.5f + FVector(Off.X, Off.Y, 0.f));
	}
}

void ADHCityGenerator::BuildArenaBunker(float Z, FRandomStream& R)
{
	// a ring of trenches round a closed inner court; the infected only get into the court through its gates
	ArenaRoom(0, 1, 1, 14, 3, RoadISM, Z);        // south trench (the start)
	ArenaRoom(1, 1, 4, 3, 14, RoadISM, Z);        // west trench
	ArenaRoom(2, 12, 4, 14, 14, RoadISM, Z);      // east trench
	ArenaRoom(3, 4, 12, 11, 14, RoadISM, Z);      // north trench
	ArenaRoom(4, 4, 4, 11, 11, SidewalkISM, Z);   // inner court

	ArenaBreachAt(5, 1, 2, Z, R);
	ArenaBreachAt(10, 1, 2, Z, R);
	ArenaBreachAt(1, 7, 0, Z, R);
	ArenaBreachAt(1, 11, 0, Z, R);
	ArenaBreachAt(14, 7, 1, Z, R);
	ArenaBreachAt(14, 11, 1, Z, R);
	ArenaBreachAt(6, 14, 3, Z, R);
	ArenaBreachAt(9, 14, 3, Z, R);

	ArenaGateAt(2, 3, 3, 750, Z);     // south -> west
	ArenaGateAt(13, 3, 3, 750, Z);    // south -> east
	ArenaGateAt(3, 13, 1, 1000, Z);   // west -> north
	ArenaGateAt(11, 13, 1, 1000, Z);  // north -> east
	ArenaGateAt(7, 3, 3, 2000, Z);    // south -> court
	ArenaGateAt(8, 12, 2, 1250, Z);   // north -> court
	ArenaWalls(EStyle::Stone, EStyle::Metal, Z);

	ArenaSpotAt(7, 1, 2, EDHStation::WallWeapon, 500, Z, EDHWeaponId::Pistol);
	ArenaSpotAt(8, 1, 2, EDHStation::WallWeapon, 500, Z, EDHWeaponId::M45);
	ArenaSpotAt(5, 3, 3, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::CoachGun);
	ArenaSpotAt(10, 3, 3, EDHStation::WallWeapon, 1000, Z, EDHWeaponId::Mac);
	ArenaSpotAt(1, 2, 0, EDHStation::Crate, 950, Z);
	ArenaSpotAt(14, 2, 1, EDHStation::Boost, 2000, Z, EDHWeaponId::None, EDHBoost::Sprinter);
	ArenaSpotAt(1, 5, 0, EDHStation::WallWeapon, 1200, Z, EDHWeaponId::Shotgun);
	ArenaSpotAt(3, 6, 1, EDHStation::WallWeapon, 1250, Z, EDHWeaponId::HandCannon);
	ArenaSpotAt(3, 9, 1, EDHStation::WallWeapon, 1500, Z, EDHWeaponId::SMG);
	ArenaSpotAt(1, 13, 0, EDHStation::Boost, 3000, Z, EDHWeaponId::None, EDHBoost::QuickHands);
	ArenaSpotAt(14, 5, 1, EDHStation::WallWeapon, 1800, Z, EDHWeaponId::AK);
	ArenaSpotAt(12, 6, 0, EDHStation::WallWeapon, 2200, Z, EDHWeaponId::M4A4);
	ArenaSpotAt(12, 9, 0, EDHStation::WallWeapon, 1600, Z, EDHWeaponId::Burst);
	ArenaSpotAt(14, 13, 1, EDHStation::Boost, 2500, Z, EDHWeaponId::None, EDHBoost::Tough);
	ArenaSpotAt(4, 14, 3, EDHStation::WallWeapon, 2400, Z, EDHWeaponId::AutoShotgun);
	ArenaSpotAt(11, 14, 3, EDHStation::WallWeapon, 2000, Z, EDHWeaponId::DMR);
	ArenaSpotAt(5, 12, 2, EDHStation::Boost, 1500, Z, EDHWeaponId::None, EDHBoost::SecondChance);
	ArenaSpotAt(11, 7, 1, EDHStation::Forge, 5000, Z);
	ArenaSpotAt(4, 8, 0, EDHStation::WallWeapon, 3000, Z, EDHWeaponId::LMG);

	auto Lamp = [&](int32 X, int32 Y, float DX, float DY)
	{
		AddArenaLamp(ArenaCell(X, Y, Z) - FVector(DX, DY, 0.f) * (Module * 0.5f - 120.f), FVector(DX, DY, 0.f).GetSafeNormal());
	};
	Lamp(1, 1, 1.f, 1.f);
	Lamp(14, 1, -1.f, 1.f);
	Lamp(1, 14, 1.f, -1.f);
	Lamp(14, 14, -1.f, -1.f);
	Lamp(4, 4, 1.f, 1.f);
	Lamp(11, 11, -1.f, -1.f);
	Lamp(4, 11, 1.f, -1.f);

	// the court: the command post in the middle, sandbags, a searchlight
	const FVector Mid(0.f, 0.f, Z);
	AddBox(ConcreteISM, Mid + FVector(0.f, 0.f, 150.f), FVector(520.f, 520.f, 300.f));
	AddBox(MilitaryISM, Mid + FVector(0.f, 0.f, 320.f), FVector(560.f, 560.f, 40.f));
	AddProp(EDHProp::Antenna, Mid + FVector(150.f, 150.f, 340.f), 0.f);
	AddProp(EDHProp::FlagStand, Mid + FVector(-160.f, -160.f, 340.f), 0.f);
	AddProp(EDHProp::Flag, Mid + FVector(-160.f, -160.f, 400.f), 30.f);
	for (int32 s = 0; s < 4; ++s)
	{
		const float Yaw = s * 90.f + 45.f;
		AddBox(MilitaryISM, Mid + FRotator(0.f, Yaw, 0.f).Vector() * 620.f + FVector(0.f, 0.f, 55.f), FVector(110.f, 300.f, 110.f), Yaw);
	}
	AddProp(EDHProp::Searchlight, ArenaCell(10, 5, Z), 225.f);
	AddProp(EDHProp::AmmoCrate, ArenaCell(5, 10, Z), 20.f);
	AddProp(EDHProp::AmmoCrate, ArenaCell(5, 10, Z) + FVector(0.f, 90.f, 0.f), -10.f);

	// the trenches: sandbag walls to duck behind, crates and drums
	auto Sandbags = [&](int32 X, int32 Y, float Yaw, float Len)
	{
		AddBox(MilitaryISM, ArenaCell(X, Y, Z) + FVector(0.f, 0.f, 55.f), FVector(110.f, Len, 110.f), Yaw);
	};
	Sandbags(3, 2, 0.f, 250.f);
	Sandbags(12, 2, 0.f, 250.f);
	Sandbags(2, 10, 90.f, 250.f);
	Sandbags(13, 10, 90.f, 250.f);
	Sandbags(7, 13, 0.f, 250.f);
	AddProp(EDHProp::BigBox, ArenaCell(11, 1, Z) + FVector(80.f, -60.f, 0.f), 0.f);
	AddProp(EDHProp::Barrel, ArenaCell(4, 1, Z) + FVector(-60.f, -100.f, 0.f), 0.f);
	AddProp(EDHProp::Barrel, ArenaCell(4, 1, Z) + FVector(20.f, -110.f, 0.f), 0.f);
	AddProp(EDHProp::JerseyBarrier, ArenaCell(2, 12, Z), 90.f);
	AddProp(EDHProp::JerseyBarrier, ArenaCell(13, 12, Z), 90.f);
	AddProp(EDHProp::Missile, ArenaCell(10, 13, Z) + FVector(0.f, 80.f, 0.f), 0.f);
	AddProp(EDHProp::DestroyedBarrel, ArenaCell(6, 2, Z) + FVector(0.f, 60.f, 0.f), 0.f);
	AddFire(ArenaCell(6, 2, Z + 85.f) + FVector(0.f, 60.f, 0.f), 60.f, 2500.f);

	for (const FVector2D& Off : { FVector2D(-250.f, -120.f), FVector2D(250.f, -120.f), FVector2D(-250.f, 150.f), FVector2D(250.f, 150.f) })
	{
		PlayerSpawnSpots.Add((ArenaCell(7, 2, Z + 100.f) + ArenaCell(8, 2, Z + 100.f)) * 0.5f + FVector(Off.X, Off.Y, 0.f));
	}
}
