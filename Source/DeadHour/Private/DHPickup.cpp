#include "DHPickup.h"

#include "DHAssetSettings.h"
#include "DHCharacter.h"
#include "DHInventoryComponent.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr float PickupLife = 40.f;
}

ADHPickup::ADHPickup()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(8000.f));
	InitialLifeSpan = PickupLife;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	RootComponent = Trigger;
	Trigger->InitSphereRadius(110.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);

	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Trigger);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Spinner);
	DHAssets::MakeVisualOnly(Mesh);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Trigger);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(300.f);
	Glow->SetIntensity(2500.f);
}

void ADHPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHPickup, Kind);
}

ADHPickup* ADHPickup::Spawn(UWorld* World, EDHPickupKind InKind, const FVector& Location, int32 InAmount)
{
	if (!World)
	{
		return nullptr;
	}
	// rest on the ground under the body
	FVector At = Location;
	FHitResult Ground;
	FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	if (World->LineTraceSingleByObjectType(Ground, Location + FVector(0.f, 0.f, 50.f), Location - FVector(0.f, 0.f, 500.f), Walls))
	{
		At = Ground.ImpactPoint + FVector(0.f, 0.f, 35.f);
	}
	const FTransform Xform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), At);
	ADHPickup* P = World->SpawnActorDeferred<ADHPickup>(ADHPickup::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (P)
	{
		P->Kind = InKind;
		P->Amount = InAmount;
		P->FinishSpawning(Xform);
	}
	return P;
}

void ADHPickup::BeginPlay()
{
	Super::BeginPlay();
	BaseLocation = GetActorLocation();
	Age = FMath::FRandRange(0.f, 2.f);
	ApplyLook();
	if (HasAuthority())
	{
		Trigger->OnComponentBeginOverlap.AddDynamic(this, &ADHPickup::OnOverlap);
	}
}

void ADHPickup::OnRep_Kind()
{
	ApplyLook();
}

void ADHPickup::ApplyLook()
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	UStaticMesh* Model = nullptr;
	FLinearColor Color = FLinearColor::White;
	FVector Box(30.f, 22.f, 18.f);
	switch (Kind)
	{
	case EDHPickupKind::Ammo:
		Color = FLinearColor(1.f, 0.75f, 0.2f);
		if (const TSoftObjectPtr<UStaticMesh>* M = Art->ContainerMeshes.Find(EDHContainer::Military)) Model = DHAssets::Load(*M);
		break;
	case EDHPickupKind::Health:
		Color = FLinearColor(0.2f, 1.f, 0.35f);
		if (const TSoftObjectPtr<UStaticMesh>* M = Art->ContainerMeshes.Find(EDHContainer::Medical)) Model = DHAssets::Load(*M);
		break;
	case EDHPickupKind::Cash:
		Color = FLinearColor(1.f, 0.85f, 0.1f);
		Box = FVector(16.f, 16.f, 10.f);
		break;
	case EDHPickupKind::Grenade:
		Color = FLinearColor(1.f, 0.3f, 0.15f);
		Model = DHAssets::Load(Art->GrenadeMesh);
		Box = FVector(14.f, 14.f, 18.f);
		break;
	case EDHPickupKind::Armor:
		Color = FLinearColor(0.3f, 0.6f, 1.f);
		Box = FVector(34.f, 12.f, 40.f);
		break;
	}
	Glow->SetLightColor(Color);
	if (Model)
	{
		Mesh->SetStaticMesh(Model);
		Mesh->EmptyOverrideMaterials();
		Mesh->SetRelativeTransform(DHAssets::FitMesh(Model, Box, true));
		// FitMesh puts the bottom at the origin: center it so it spins in place
		Mesh->AddLocalOffset(FVector(0.f, 0.f, -Box.Z * 0.5f));
	}
	else
	{
		DHAssets::Setup(Mesh, Kind == EDHPickupKind::Cash ? EDHShape::Cylinder : Kind == EDHPickupKind::Grenade ? EDHShape::Sphere : EDHShape::Cube, Color * 0.8f);
		Mesh->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, Box / 100.f));
	}
}

void ADHPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (GetNetMode() != NM_DedicatedServer)
	{
		Spinner->SetRelativeRotation(FRotator(0.f, Age * 90.f, 0.f));
		Spinner->SetRelativeLocation(FVector(0.f, 0.f, 8.f + FMath::Sin(Age * 3.f) * 6.f));
		// blink before it disappears
		const float Left = PickupLife - Age;
		const bool bOn = Left > 6.f || FMath::Frac(Age * 4.f) > 0.4f;
		Mesh->SetVisibility(bOn);
		Glow->SetIntensity(bOn ? 2000.f + 800.f * FMath::Sin(Age * 5.f) : 0.f);
	}
}

void ADHPickup::OnOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep)
{
	ADHCharacter* Char = Cast<ADHCharacter>(Other);
	if (!bTaken && Char && !Char->bDead && GiveTo(Char))
	{
		bTaken = true;
		Destroy();
	}
}

bool ADHPickup::GiveTo(ADHCharacter* Char)
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(Char->GetController());
	ADHPlayerState* PS = Char->GetPlayerState<ADHPlayerState>();
	const float Scav = 1.f + 0.5f * (PS ? PS->GetPerk(EDHPerk::Scavenger) : 0);
	FString Msg;
	FLinearColor Color(1.f, 0.85f, 0.4f);
	switch (Kind)
	{
	case EDHPickupKind::Ammo:
	{
		TArray<FString> Parts;
		for (int32 i = 0; i < 2; ++i)
		{
			const FDHWeaponDef& W = DHData::GetWeapon(Char->Slots[i]);
			if (W.Id != EDHWeaponId::None && W.AmmoItem != EDHItem::None)
			{
				const int32 Count = FMath::Max(3, FMath::RoundToInt(W.MagSize * 0.75f * Scav));
				Char->Inventory->Add(W.AmmoItem, Count);
				Parts.Add(FString::Printf(TEXT("+%d %s"), Count, *DHData::ItemName(W.AmmoItem)));
			}
		}
		if (Parts.Num() == 0)
		{
			return false; // unarmed: leave it for someone with a gun
		}
		Msg = FString::Join(Parts, TEXT("  "));
		break;
	}
	case EDHPickupKind::Health:
		if (Char->Survival->Health >= Char->Survival->MaxHealth - 1.f && !Char->Survival->bBleeding)
		{
			return false;
		}
		Char->Survival->Heal(Amount > 0 ? Amount : 25.f);
		Char->Survival->StopBleeding();
		Msg = FString::Printf(TEXT("+%d Health"), Amount > 0 ? Amount : 25);
		Color = FLinearColor(0.5f, 1.f, 0.5f);
		break;
	case EDHPickupKind::Cash:
		if (!PS)
		{
			return false;
		}
		Msg = FString::Printf(TEXT("+$%d"), PS->AddCash(Amount > 0 ? Amount : 25, true));
		Color = FLinearColor(1.f, 0.85f, 0.1f);
		break;
	case EDHPickupKind::Grenade:
		Char->Inventory->Add(EDHItem::Grenade, 1);
		Msg = TEXT("+1 Frag Grenade");
		break;
	case EDHPickupKind::Armor:
		if (Char->Survival->Armor >= 100.f)
		{
			return false;
		}
		Char->Survival->Armor = FMath::Min(100.f, Char->Survival->Armor + (Amount > 0 ? Amount : 25));
		Msg = FString::Printf(TEXT("+%d Armor"), Amount > 0 ? Amount : 25);
		Color = FLinearColor(0.5f, 0.75f, 1.f);
		break;
	}
	if (PC)
	{
		PC->ClientPickup(Msg, Color);
	}
	return true;
}
