#include "DHTracer.h"

#include "DHTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"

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

ADHArcBolt::ADHArcBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	InitialLifeSpan = Life + 0.1f;
}

void ADHArcBolt::Init(const TArray<FVector>& InPoints)
{
	Points = InPoints;
	if (Points.Num() < 2)
	{
		Destroy();
		return;
	}
	const int32 Count = (Points.Num() - 1) * Jags;
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* Seg = NewObject<UStaticMeshComponent>(this);
		Seg->SetupAttachment(RootComponent);
		Seg->SetMobility(EComponentMobility::Movable);
		DHAssets::MakeVisualOnly(Seg);
		Seg->RegisterComponent();
		DHAssets::Setup(Seg, EDHShape::Cube, FLinearColor(0.2f, 0.45f, 1.f));
		Segments.Add(Seg);
	}
	// one light where the bolt first strikes (phones draw only a few)
	Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);
	Light->SetLightColor(FLinearColor(0.4f, 0.65f, 1.f));
	Light->SetIntensity(9000.f);
	Light->SetAttenuationRadius(700.f);
	Light->RegisterComponent();
	Light->SetWorldLocation(Points[1]);
	Layout();
}

void ADHArcBolt::Layout()
{
	int32 Index = 0;
	for (int32 p = 0; p + 1 < Points.Num(); ++p)
	{
		const FVector A = Points[p];
		const FVector B = Points[p + 1];
		const FVector Dir = (B - A).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal();
		const float Len = FVector::Dist(A, B);
		FVector From = A;
		for (int32 j = 1; j <= Jags; ++j)
		{
			// the ends sit on the bodies, the bends in between wander off the line
			FVector To = FMath::Lerp(A, B, (float)j / Jags);
			if (j < Jags)
			{
				const float Off = FMath::Min(Len * 0.08f, 45.f);
				To += Side * FMath::FRandRange(-Off, Off) + FVector(0.f, 0.f, FMath::FRandRange(-Off, Off));
			}
			if (UStaticMeshComponent* Seg = Segments.IsValidIndex(Index) ? Segments[Index] : nullptr)
			{
				const float SegLen = FVector::Dist(From, To);
				Seg->SetWorldLocationAndRotation((From + To) * 0.5f, (To - From).Rotation());
				// thin by the gun (it is right in front of the eye), a little thicker between the bodies
				const float Thick = p == 0 ? 0.012f + 0.004f * j : 0.03f;
				Seg->SetWorldScale3D(FVector(SegLen / 100.f, Thick, Thick));
			}
			From = To;
			++Index;
		}
	}
}

void ADHArcBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Life)
	{
		Destroy();
		return;
	}
	if (Age >= NextFlicker)
	{
		NextFlicker = Age + 0.04f;
		Layout();
	}
	if (Light)
	{
		Light->SetIntensity(9000.f * (1.f - Age / Life) * FMath::FRandRange(0.6f, 1.f));
	}
}
