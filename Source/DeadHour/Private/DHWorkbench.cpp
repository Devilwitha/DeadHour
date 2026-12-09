#include "DHWorkbench.h"

#include "DHAssetSettings.h"
#include "DHTypes.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	const FVector BenchSize(200.f, 90.f, 95.f); // actor origin = floor, bench centered on it
}

ADHWorkbench::ADHWorkbench()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SetNetCullDistanceSquared(FMath::Square(15000.f));

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(BenchSize * 0.5f);
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetMobility(EComponentMobility::Movable);

	// Placeholder bench (relative to the box center): top, legs, vice, tool board, ammo can
	const FLinearColor Wood(0.38f, 0.24f, 0.12f), Steel(0.22f, 0.23f, 0.25f), Paint(0.55f, 0.35f, 0.08f);
	const float Z0 = -BenchSize.Z * 0.5f;
	Top = AddPart(TEXT("Top"), FVector(0.f, 0.f, Z0 + 90.f), FVector(200.f, 90.f, 8.f), 0, Wood);
	AddPart(TEXT("LegFL"), FVector(90.f, 38.f, Z0 + 43.f), FVector(8.f, 8.f, 86.f), 0, Steel);
	AddPart(TEXT("LegFR"), FVector(90.f, -38.f, Z0 + 43.f), FVector(8.f, 8.f, 86.f), 0, Steel);
	AddPart(TEXT("LegBL"), FVector(-90.f, 38.f, Z0 + 43.f), FVector(8.f, 8.f, 86.f), 0, Steel);
	AddPart(TEXT("LegBR"), FVector(-90.f, -38.f, Z0 + 43.f), FVector(8.f, 8.f, 86.f), 0, Steel);
	AddPart(TEXT("Shelf"), FVector(0.f, 0.f, Z0 + 25.f), FVector(185.f, 80.f, 4.f), 0, Wood);
	AddPart(TEXT("Vice"), FVector(70.f, 30.f, Z0 + 104.f), FVector(22.f, 14.f, 20.f), 0, Paint);
	AddPart(TEXT("Board"), FVector(0.f, -44.f, Z0 + 150.f), FVector(190.f, 4.f, 100.f), 0, Wood * 0.7f);
	AddPart(TEXT("Rail"), FVector(0.f, -40.f, Z0 + 165.f), FVector(170.f, 4.f, 4.f), 0, Steel);
	AddPart(TEXT("AmmoCan"), FVector(-60.f, 15.f, Z0 + 104.f), FVector(30.f, 16.f, 20.f), 0, FLinearColor(0.2f, 0.25f, 0.1f));
	AddPart(TEXT("Barrel"), FVector(5.f, 10.f, Z0 + 97.f), FVector(4.f, 4.f, 70.f), 1, Steel)->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Box);
	DHAssets::MakeVisualOnly(Visual);
	Visual->SetCastShadow(true);
	Visual->SetVisibility(false);

	// Warm work lamp so the bench is easy to find at night
	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Box);
	Lamp->SetRelativeLocation(FVector(0.f, 0.f, Z0 + 200.f));
	Lamp->SetIntensity(2500.f);
	Lamp->SetAttenuationRadius(450.f);
	Lamp->SetLightColor(FLinearColor(1.f, 0.75f, 0.45f));
	Lamp->SetCastShadows(false);
}

UStaticMeshComponent* ADHWorkbench::AddPart(const TCHAR* Name, const FVector& Location, const FVector& Size, int32 Shape, const FLinearColor& Color)
{
	UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Location);
	C->SetRelativeScale3D(Size / 100.f);
	DHAssets::MakeVisualOnly(C);
	C->SetCastShadow(true);
	PlaceholderParts.Add(C);
	PartColors.Add(Color);
	PartShapes.Add((uint8)Shape);
	return C;
}

void ADHWorkbench::BeginPlay()
{
	Super::BeginPlay();

	UStaticMesh* Model = DHAssets::Load(UDHAssetSettings::Get()->WorkbenchMesh);
	for (int32 i = 0; i < PlaceholderParts.Num(); ++i)
	{
		UStaticMeshComponent* C = PlaceholderParts[i];
		if (Model)
		{
			C->SetHiddenInGame(true);
		}
		else
		{
			// shapes and tints are set at runtime (dynamic materials can't be made in the constructor)
			DHAssets::Setup(C, (EDHShape)PartShapes[i], PartColors[i]);
		}
	}
	if (Model)
	{
		Visual->SetStaticMesh(Model);
		Visual->SetVisibility(true);
		const FTransform Fit = DHAssets::FitMesh(Model, FVector(BenchSize.X, BenchSize.Y, 100000.f), true);
		Visual->SetRelativeTransform(Fit * FTransform(FVector(0.f, 0.f, -BenchSize.Z * 0.5f)));
	}
}

bool ADHWorkbench::IsNearAny(const UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ADHWorkbench> It(World); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Location) <= UseRange)
		{
			return true;
		}
	}
	return false;
}

ADHWorkbench* ADHWorkbench::Spawn(UWorld* World, const FTransform& Xform)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Xform is on the floor; the root box is centered
	FTransform T = Xform;
	T.AddToTranslation(FVector(0.f, 0.f, BenchSize.Z * 0.5f));
	return World->SpawnActor<ADHWorkbench>(ADHWorkbench::StaticClass(), T, P);
}
