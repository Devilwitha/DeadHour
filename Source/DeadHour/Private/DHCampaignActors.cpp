#include "DHCampaignActors.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

ADHRescueVehicle::ADHRescueVehicle()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
	SetNetUpdateFrequency(2.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Rotor = CreateDefaultSubobject<USceneComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(Body);
	Ring = CreateDefaultSubobject<USceneComponent>(TEXT("Ring"));
	Ring->SetupAttachment(Root);
	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Body);
	Beacon->SetCastShadows(false);
	Beacon->SetAttenuationRadius(1400.f);
	Beacon->SetIntensity(0.f);
}

void ADHRescueVehicle::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHRescueVehicle, Kind);
	DOREPLIFETIME(ADHRescueVehicle, From);
	DOREPLIFETIME(ADHRescueVehicle, To);
	DOREPLIFETIME(ADHRescueVehicle, ArriveStart);
	DOREPLIFETIME(ADHRescueVehicle, FlyTime);
}

ADHRescueVehicle* ADHRescueVehicle::Spawn(UWorld* World, uint8 InKind, const FVector& InFrom, const FVector& InTo, float Seconds)
{
	if (!World)
	{
		return nullptr;
	}
	const FTransform Xform(FRotator::ZeroRotator, InTo);
	ADHRescueVehicle* V = World->SpawnActorDeferred<ADHRescueVehicle>(ADHRescueVehicle::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!V)
	{
		return nullptr;
	}
	V->Kind = InKind;
	V->From = InFrom;
	V->To = InTo;
	V->FlyTime = FMath::Max(1.f, Seconds);
	const AGameStateBase* GS = World->GetGameState();
	V->ArriveStart = GS ? GS->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	V->FinishSpawning(Xform);
	return V;
}

void ADHRescueVehicle::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
}

void ADHRescueVehicle::OnRep_Look()
{
	bLookApplied = false;
	ApplyLook();
}

float ADHRescueVehicle::Alpha() const
{
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : (GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f);
	return FMath::Clamp((Now - ArriveStart) / FMath::Max(1.f, FlyTime), 0.f, 1.f);
}

UStaticMeshComponent* ADHRescueVehicle::AddPart(USceneComponent* Parent, const FVector& Center, const FVector& Size, const FLinearColor& Color, EDHShape Shape, const FRotator& Rotation)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Parent);
	Part->RegisterComponent();
	Part->SetStaticMesh(DHAssets::Mesh(Shape));
	Part->SetRelativeLocationAndRotation(Center, Rotation);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(Size.GetMax() > 150.f);
	DHAssets::Tint(Part, Color);
	Parts.Add(Part);
	return Part;
}

void ADHRescueVehicle::ApplyLook()
{
	if (bLookApplied || GetNetMode() == NM_DedicatedServer)
	{
		Place();
		return;
	}
	bLookApplied = true;
	for (UStaticMeshComponent* P : Parts)
	{
		if (P) P->DestroyComponent();
	}
	Parts.Reset();
	SetActorLocation(To);

	if (Kind == 0)
	{
		// a military helicopter: olive body, dark glass, a long tail, skids, and the rotor on top
		const FLinearColor Olive(0.15f, 0.18f, 0.1f);
		const FLinearColor Dark(0.03f, 0.03f, 0.035f);
		AddPart(Body, FVector(0.f, 0.f, 170.f), FVector(480.f, 200.f, 190.f), Olive);
		AddPart(Body, FVector(270.f, 0.f, 175.f), FVector(110.f, 180.f, 140.f), FLinearColor(0.04f, 0.07f, 0.1f));
		AddPart(Body, FVector(-470.f, 0.f, 230.f), FVector(520.f, 50.f, 55.f), Olive * 0.9f);
		AddPart(Body, FVector(-720.f, 0.f, 300.f), FVector(90.f, 12.f, 150.f), Olive * 0.85f);
		AddPart(Body, FVector(-720.f, 22.f, 310.f), FVector(14.f, 8.f, 170.f), Dark);
		AddPart(Body, FVector(-20.f, 101.f, 160.f), FVector(200.f, 2.f, 140.f), Dark);
		AddPart(Body, FVector(-20.f, -101.f, 160.f), FVector(200.f, 2.f, 140.f), Dark);
		for (const float Y : { -115.f, 115.f })
		{
			AddPart(Body, FVector(0.f, Y, 16.f), FVector(470.f, 14.f, 14.f), Dark);
			for (const float X : { -140.f, 140.f })
			{
				AddPart(Body, FVector(X, Y * 0.92f, 55.f), FVector(12.f, 12.f, 76.f), Dark);
			}
		}
		AddPart(Body, FVector(0.f, 0.f, 290.f), FVector(26.f, 26.f, 60.f), Dark);
		Rotor->SetRelativeLocation(FVector(0.f, 0.f, 325.f));
		AddPart(Rotor, FVector::ZeroVector, FVector(1300.f, 34.f, 6.f), Dark);
		AddPart(Rotor, FVector::ZeroVector, FVector(34.f, 1300.f, 6.f), Dark);
		Beacon->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
		Beacon->SetLightColor(FLinearColor(1.f, 0.15f, 0.1f));
	}
	else
	{
		// an armored truck: a steel box, the cab in front, six wheels, the back door open
		const FLinearColor Steel(0.13f, 0.15f, 0.13f);
		const FLinearColor Dark(0.03f, 0.03f, 0.035f);
		AddPart(Body, FVector(-80.f, 0.f, 180.f), FVector(600.f, 260.f, 230.f), Steel);
		AddPart(Body, FVector(300.f, 0.f, 155.f), FVector(200.f, 250.f, 190.f), Steel * 1.1f);
		AddPart(Body, FVector(401.f, 0.f, 205.f), FVector(4.f, 220.f, 70.f), FLinearColor(0.04f, 0.07f, 0.1f));
		AddPart(Body, FVector(-381.f, 0.f, 175.f), FVector(4.f, 200.f, 190.f), Dark);
		AddPart(Body, FVector(-470.f, 0.f, 40.f), FVector(170.f, 200.f, 8.f), Steel * 0.8f, EDHShape::Cube, FRotator(-18.f, 0.f, 0.f));
		for (const float X : { 290.f, -40.f, -260.f })
		{
			for (const float Y : { -128.f, 128.f })
			{
				AddPart(Body, FVector(X, Y, 55.f), FVector(110.f, 110.f, 42.f), Dark, EDHShape::Cylinder, FRotator(0.f, 0.f, 90.f));
			}
		}
		for (const float Y : { -90.f, 90.f })
		{
			AddPart(Body, FVector(403.f, Y, 110.f), FVector(4.f, 34.f, 20.f), FLinearColor(2.f, 1.9f, 1.5f));
		}
		Beacon->SetRelativeLocation(FVector(560.f, 0.f, 140.f));
		Beacon->SetLightColor(FLinearColor(1.f, 0.95f, 0.8f));
	}
	Beacon->SetIntensity(6000.f);
	// where to get in: a ring of green lights on the ground
	for (int32 n = 0; n < 16; ++n)
	{
		const float A = n * (2.f * PI / 16.f);
		AddPart(Ring, FVector(FMath::Cos(A) * ZoneRadius, FMath::Sin(A) * ZoneRadius, 8.f), FVector(40.f, 40.f, 10.f), FLinearColor(0.2f, 2.f, 0.4f));
	}
	Place();
}

void ADHRescueVehicle::Place()
{
	const float A = Alpha();
	// slows down on the way in (a helicopter flares and settles)
	const float Ease = 1.f - FMath::Square(1.f - A);
	const FVector At = FMath::Lerp(FVector(From), FVector(To), Ease);
	const FVector Flat = FVector(To) - FVector(From);
	const float Yaw = Flat.Size2D() > 1.f ? Flat.Rotation().Yaw : 0.f;
	Body->SetWorldLocationAndRotation(At, FRotator(Kind == 0 ? -8.f * (1.f - A) : 0.f, Yaw, 0.f));
	Ring->SetVisibility(A >= 1.f, true);
}

void ADHRescueVehicle::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Place();
	if (GetNetMode() != NM_DedicatedServer)
	{
		Spin += DeltaSeconds * 900.f;
		Rotor->SetRelativeRotation(FRotator(0.f, FMath::Fmod(Spin, 360.f), 0.f));
		const bool bOn = FMath::Fmod(GetWorld()->GetTimeSeconds(), 1.f) < 0.5f;
		Beacon->SetIntensity(bOn ? 8000.f : 1500.f);
	}
}
