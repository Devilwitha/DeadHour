#include "DHBuildable.h"

#include "DHZombie.h"
#include "DHCharacter.h"
#include "DHAssetSettings.h"
#include "Engine/StaticMesh.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

ADHBuildable::ADHBuildable()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Mesh);
	Visual->SetUsingAbsoluteLocation(true);
	Visual->SetUsingAbsoluteRotation(true);
	Visual->SetUsingAbsoluteScale(true);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADHBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHBuildable, Piece);
	DOREPLIFETIME(ADHBuildable, Health);
	DOREPLIFETIME(ADHBuildable, HealthScale);
}

void ADHBuildable::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		MaxHealth = DHData::GetBuild(Piece).Health * HealthScale;
		Health = MaxHealth;
	}
	ApplyVisuals();
}

void ADHBuildable::OnRep_Piece()
{
	ApplyVisuals();
}

void ADHBuildable::OnRep_Health()
{
	ApplyVisuals();
}

void ADHBuildable::ApplyVisuals()
{
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	MaxHealth = Def.Health * HealthScale;
	Mesh->SetWorldScale3D(Def.Size / 100.f);

	// darken as it takes damage
	const float Pct = FMath::Clamp(Health / FMath::Max(1.f, MaxHealth), 0.f, 1.f);
	FLinearColor Col = Def.Color * FMath::Lerp(0.35f, 1.f, Pct);
	Col.A = 1.f;
	DHAssets::Setup(Mesh, EDHShape::Cube, Col);

	const TSoftObjectPtr<UStaticMesh>* Custom = UDHAssetSettings::Get()->BuildPieceMeshes.Find(Piece);
	UStaticMesh* Model = Custom ? DHAssets::Load(*Custom) : nullptr;
	Mesh->SetHiddenInGame(Model != nullptr); // the box stays as collision
	Visual->SetStaticMesh(Model);
	Visual->SetVisibility(Model != nullptr);
	if (Model)
	{
		const FTransform Base(GetActorRotation(), GetActorLocation() - FVector(0.f, 0.f, Def.Size.Z * 0.5f));
		Visual->SetWorldTransform(DHAssets::FitMesh(Model, Def.Size, false) * Base);
	}

	if (Def.bBlocksPath)
	{
		Mesh->SetCollisionProfileName(TEXT("BlockAll"));
		Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	}
	else
	{
		// spikes: you can walk through but get hurt, bullets can still hit them
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionObjectType(ECC_WorldDynamic);
		Mesh->SetCollisionResponseToAllChannels(ECR_Overlap);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Mesh->SetGenerateOverlapEvents(true);
	}
}

void ADHBuildable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority() || BlocksPath())
	{
		return;
	}

	// Spike trap damage
	TArray<AActor*> Overlaps;
	Mesh->GetOverlappingActors(Overlaps, ADHZombie::StaticClass());
	for (AActor* A : Overlaps)
	{
		ADHZombie* Z = Cast<ADHZombie>(A);
		if (Z && !Z->bDead)
		{
			UGameplayStatics::ApplyDamage(Z, 12.f, GetInstigatorController(), this, UDamageType::StaticClass());
			Health -= 6.f;
		}
	}
	if (Health <= 0.f)
	{
		Destroy();
	}
}

float ADHBuildable::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority())
	{
		return 0.f;
	}
	Health -= DamageAmount;
	OnRep_Health();
	if (Health <= 0.f)
	{
		Destroy();
	}
	return DamageAmount;
}
