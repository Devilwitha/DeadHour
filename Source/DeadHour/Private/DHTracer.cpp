#include "DHTracer.h"

#include "DHTypes.h"
#include "Components/StaticMeshComponent.h"

ADHTracer::ADHTracer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	DHAssets::MakeVisualOnly(Mesh);
	InitialLifeSpan = 0.3f;
}

void ADHTracer::Init(const FVector& InStart, const FVector& InEnd)
{
	Start = InStart;
	End = InEnd;
	Duration = FMath::Clamp(FVector::Dist(Start, End) / 40000.f, 0.02f, 0.15f);
	DHAssets::Setup(Mesh, EDHShape::Cube, FLinearColor(1.f, 0.85f, 0.4f));
	SetActorRotation((End - Start).Rotation());
	SetActorScale3D(FVector(FMath::Min(FVector::Dist(Start, End), 1500.f) / 100.f, 0.012f, 0.012f));
	SetActorLocation(Start);
}

void ADHTracer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Alpha += DeltaSeconds / Duration;
	if (Alpha >= 1.f)
	{
		Destroy();
		return;
	}
	SetActorLocation(FMath::Lerp(Start, End, Alpha));
}
