#include "DHBarrel.h"

#include "DHAssetSettings.h"
#include "DHExplosion.h"
#include "DHGameState.h"
#include "DHTypes.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	const FVector BarrelSize(70.f, 70.f, 112.f);
}

ADHBarrel::ADHBarrel()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SetNetCullDistanceSquared(FMath::Square(15000.f));

	// the root is the collision cylinder, its bottom at the actor location
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Body);
	Visual->SetUsingAbsoluteScale(true);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADHBarrel::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHBarrel, bExploded);
}

ADHBarrel* ADHBarrel::Spawn(UWorld* World, const FVector& Location, float Yaw)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World ? World->SpawnActor<ADHBarrel>(ADHBarrel::StaticClass(), Location, FRotator(0.f, Yaw, 0.f), P) : nullptr;
}

void ADHBarrel::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisuals();
}

void ADHBarrel::ApplyVisuals()
{
	// engine cylinder: 100 x 100 x 100 around its center
	DHAssets::Setup(Body, EDHShape::Cylinder, FLinearColor(0.55f, 0.05f, 0.03f));
	Body->SetWorldScale3D(BarrelSize / 100.f);
	UStaticMesh* Model = DHAssets::Load(UDHAssetSettings::Get()->ExplosiveBarrelMesh);
	Visual->SetStaticMesh(Model);
	if (Model)
	{
		const FTransform Fit = DHAssets::FitMesh(Model, BarrelSize, true);
		Visual->SetRelativeLocation(FVector(0.f, 0.f, -50.f)); // bottom of the cylinder (in its unscaled space)
		Visual->SetWorldScale3D(Fit.GetScale3D());
		Visual->SetWorldLocation(GetActorLocation() - FVector(0.f, 0.f, BarrelSize.Z * 0.5f) + Fit.GetLocation());
	}
	const bool bShow = !bExploded;
	Body->SetHiddenInGame(!bShow || Model != nullptr);
	Visual->SetVisibility(bShow && Model != nullptr);
	Body->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bShow)
	{
		Body->SetCollisionProfileName(TEXT("BlockAll"));
		Body->SetCollisionObjectType(ECC_WorldDynamic);
	}
	SetCanBeDamaged(bShow);
}

void ADHBarrel::OnRep_Exploded()
{
	ApplyVisuals();
}

float ADHBarrel::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority() || bExploded || bFuse)
	{
		return 0.f;
	}
	Health -= DamageAmount;
	if (Health <= 0.f)
	{
		// a blink later, so barrels next to each other go off one after another
		bFuse = true;
		TWeakObjectPtr<AController> Credit = EventInstigator;
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, Credit]() { Blow(Credit.Get()); }), 0.12f, false);
	}
	return DamageAmount;
}

void ADHBarrel::Blow(AController* Credit)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	bFuse = false;
	ApplyVisuals();
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const int32 Night = GS ? GS->DayNumber : 1;
	ADHExplosion::Explode(GetWorld(), GetActorLocation(), 600.f, 300.f * (1.f + 0.08f * (Night - 1)), Credit, this, EDHBlast::Frag, 0.5f, true);
}

void ADHBarrel::Restore()
{
	if (!HasAuthority())
	{
		return;
	}
	Health = 30.f;
	bFuse = false;
	bExploded = false;
	ApplyVisuals();
}
