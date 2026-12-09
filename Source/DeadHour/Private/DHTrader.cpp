#include "DHTrader.h"

#include "DHAssetSettings.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

// ============================================================================
// Trader
// ============================================================================

ADHTrader::ADHTrader()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(20000.f));

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->InitBoxExtent(FVector(45.f, 60.f, 100.f));
	Box->SetCollisionProfileName(TEXT("BlockAll"));
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	auto Part = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Box);
		DHAssets::MakeVisualOnly(C);
		return C;
	};
	Cabinet = Part(TEXT("Cabinet"));
	Cabinet->SetRelativeScale3D(FVector(0.9f, 1.2f, 2.f));
	Cabinet->SetCastShadow(true);
	Screen = Part(TEXT("Screen"));
	Screen->SetRelativeLocation(FVector(46.f, 0.f, 35.f));
	Screen->SetRelativeScale3D(FVector(0.02f, 0.9f, 0.55f));
	Shelf = Part(TEXT("Shelf"));
	Shelf->SetRelativeLocation(FVector(48.f, 0.f, -30.f));
	Shelf->SetRelativeScale3D(FVector(0.15f, 1.0f, 0.5f));

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Box);
	Lamp->SetRelativeLocation(FVector(110.f, 0.f, 60.f));
	Lamp->SetLightColor(FLinearColor(0.3f, 1.f, 0.45f));
	Lamp->SetIntensity(9000.f);
	Lamp->SetAttenuationRadius(700.f);
	Lamp->SetCastShadows(false);

	Sign = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Sign"));
	Sign->SetupAttachment(Box);
	Sign->SetRelativeLocation(FVector(47.f, 0.f, 128.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->SetWorldSize(34.f);
	Sign->SetTextRenderColor(FColor(90, 255, 120));
	Sign->SetText(FText::FromString(TEXT("$ TRADER $")));
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADHTrader::BeginPlay()
{
	Super::BeginPlay();
	DHAssets::Setup(Cabinet, EDHShape::Cube, FLinearColor(0.07f, 0.12f, 0.08f));
	DHAssets::Setup(Screen, EDHShape::Cube, FLinearColor(0.2f, 3.f, 0.5f));
	DHAssets::Setup(Shelf, EDHShape::Cube, FLinearColor(0.25f, 0.22f, 0.15f));
}

void ADHTrader::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Lamp->SetIntensity(8000.f + 1500.f * FMath::Sin(Age * 2.f));
	// sign faces the local player
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			const FVector To = PC->PlayerCameraManager->GetCameraLocation() - Sign->GetComponentLocation();
			Sign->SetWorldRotation(FRotator(0.f, To.Rotation().Yaw, 0.f));
		}
	}
}

bool ADHTrader::IsNearAny(const UWorld* World, const FVector& Location)
{
	for (TActorIterator<ADHTrader> It(World); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Location) < UseRange)
		{
			return true;
		}
	}
	return false;
}

ADHTrader* ADHTrader::Spawn(UWorld* World, const FTransform& Xform)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World ? World->SpawnActor<ADHTrader>(ADHTrader::StaticClass(), Xform, P) : nullptr;
}

// ============================================================================
// Airdrop
// ============================================================================

namespace
{
	constexpr float DropHeight = 4500.f;
	constexpr float FallSpeed = 450.f;
}

ADHAirdrop::ADHAirdrop()
{
	PrimaryActorTick.bCanEverTick = true;
	SetReplicatingMovement(true);
	SetNetCullDistanceSquared(FMath::Square(40000.f));
	Kind = EDHContainer::Airdrop;

	Chute = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Chute"));
	Chute->SetupAttachment(Mesh);
	Chute->SetUsingAbsoluteScale(true);
	DHAssets::MakeVisualOnly(Chute);

	Flare = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flare"));
	Flare->SetupAttachment(Mesh);
	Flare->SetUsingAbsoluteScale(true);
	Flare->SetLightColor(FLinearColor(1.f, 0.1f, 0.05f));
	Flare->SetAttenuationRadius(1600.f);
	Flare->SetIntensity(30000.f);
	Flare->SetCastShadows(false);
}

void ADHAirdrop::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHAirdrop, bLanded);
}

ADHAirdrop* ADHAirdrop::Drop(UWorld* World, const FVector& Ground)
{
	if (!World)
	{
		return nullptr;
	}
	const FTransform Xform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Ground + FVector(0.f, 0.f, DropHeight));
	ADHAirdrop* A = World->SpawnActorDeferred<ADHAirdrop>(ADHAirdrop::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (A)
	{
		A->Target = Ground + FVector(0.f, 0.f, 60.f);
		A->Kind = EDHContainer::Airdrop;
		A->FinishSpawning(Xform);
		A->SetLifeSpan(900.f);
		if (ADHGameState* GS = World->GetGameState<ADHGameState>())
		{
			GS->AirdropLocation = Ground;
			GS->bAirdropActive = true;
		}
	}
	return A;
}

void ADHAirdrop::BeginPlay()
{
	Super::BeginPlay();
	LastLocation = GetActorLocation();
	DHAssets::Setup(Chute, EDHShape::Sphere, FLinearColor(0.75f, 0.68f, 0.5f));
	Chute->SetWorldScale3D(FVector(5.f, 5.f, 2.2f));
	Chute->SetRelativeLocation(FVector(0.f, 0.f, 520.f));
	Flare->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	OnRep_Landed();
}

void ADHAirdrop::OnRep_Landed()
{
	Chute->SetVisibility(!bLanded);
}

void ADHAirdrop::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// the model of the crate is placed in world space: follow the fall
	const FVector Delta = GetActorLocation() - LastLocation;
	if (!Delta.IsNearlyZero())
	{
		Visual->AddWorldOffset(Delta);
		LastLocation = GetActorLocation();
	}
	Flare->SetIntensity(bEmpty ? 0.f : 22000.f + 9000.f * FMath::Sin(Age * 7.f));
	Chute->SetRelativeRotation(FRotator(FMath::Sin(Age * 0.8f) * 6.f, 0.f, FMath::Cos(Age * 0.6f) * 6.f));

	if (!HasAuthority())
	{
		return;
	}
	if (!bLanded)
	{
		FVector Loc = GetActorLocation();
		Loc.Z = FMath::Max(Target.Z, Loc.Z - FallSpeed * DeltaSeconds);
		SetActorLocation(Loc);
		if (Loc.Z <= Target.Z + 1.f)
		{
			bLanded = true;
			OnRep_Landed();
			// everything nearby heard the crash
			if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
			{
				Director->ReportNoise(GetActorLocation(), 5000.f);
			}
		}
	}
	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		if (bEmpty && FVector::Dist2D(GS->AirdropLocation, GetActorLocation()) < 10.f)
		{
			GS->bAirdropActive = false;
		}
	}
}
