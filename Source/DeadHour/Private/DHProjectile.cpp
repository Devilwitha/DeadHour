#include "DHProjectile.h"

#include "DHAssetSettings.h"
#include "DHCharacter.h"
#include "DHExplosion.h"
#include "DHSurvivalComponent.h"

#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"

// ============================================================================
// Projectile
// ============================================================================

ADHProjectile::ADHProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(true);
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	SetNetUpdateFrequency(30.f);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	RootComponent = Collision;
	Collision->InitSphereRadius(6.f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	DHAssets::MakeVisualOnly(Mesh);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Collision);
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->SetAttenuationRadius(250.f);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->UpdatedComponent = Collision;
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.35f;
	Movement->Friction = 0.5f;
	Movement->InitialSpeed = 0.f;
	Movement->MaxSpeed = 4000.f;
	Movement->ProjectileGravityScale = 1.f;
}

void ADHProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHProjectile, Kind);
}

void ADHProjectile::PostNetReceiveVelocity(const FVector& NewVelocity)
{
	Movement->Velocity = NewVelocity;
}

ADHProjectile* ADHProjectile::Launch(UWorld* World, EDHProjectile InKind, const FVector& Start, const FVector& Velocity, AActor* InOwner, AController* InInstigator)
{
	if (!World)
	{
		return nullptr;
	}
	const FTransform Xform(Velocity.Rotation(), Start);
	ADHProjectile* P = World->SpawnActorDeferred<ADHProjectile>(ADHProjectile::StaticClass(), Xform, InOwner, InInstigator ? InInstigator->GetPawn() : nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!P)
	{
		return nullptr;
	}
	P->Kind = InKind;
	P->InstigatorController = InInstigator;
	P->LaunchLocation = Start;
	if (InKind == EDHProjectile::Launcher)
	{
		// hits the infected directly, no bouncing, flies straighter than a thrown frag
		P->Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		P->Movement->bShouldBounce = false;
		P->Movement->bRotationFollowsVelocity = true;
		P->Movement->ProjectileGravityScale = 0.55f;
		P->Movement->MaxSpeed = 6000.f;
		P->Collision->InitSphereRadius(5.f);
		P->Fuse = 6.f;
	}
	if (InKind == EDHProjectile::Acid)
	{
		// acid splashes on survivors too
		P->Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		P->Movement->bShouldBounce = false;
		P->Collision->InitSphereRadius(10.f);
	}
	if (InOwner)
	{
		P->Collision->IgnoreActorWhenMoving(InOwner, true);
	}
	P->Movement->Velocity = Velocity;
	P->FinishSpawning(Xform);
	return P;
}

void ADHProjectile::BeginPlay()
{
	Super::BeginPlay();
	Movement->OnProjectileBounce.AddDynamic(this, &ADHProjectile::OnBounce);
	Movement->OnProjectileStop.AddDynamic(this, &ADHProjectile::OnStop);
	ApplyLook();
	SetLifeSpan(Kind == EDHProjectile::Acid ? 6.f : 8.f);
	LaunchLocation = LaunchLocation.IsZero() ? GetActorLocation() : LaunchLocation;
}

void ADHProjectile::OnRep_Kind()
{
	ApplyLook();
}

void ADHProjectile::ApplyLook()
{
	if (Kind == EDHProjectile::Acid)
	{
		DHAssets::Setup(Mesh, EDHShape::Sphere, FLinearColor(0.45f, 0.9f, 0.05f));
		Mesh->SetRelativeScale3D(FVector(0.22f));
		Glow->SetLightColor(FLinearColor(0.5f, 1.f, 0.1f));
		Glow->SetIntensity(3000.f);
		return;
	}
	if (Kind == EDHProjectile::Launcher)
	{
		// stubby 40mm shell along the flight direction, a faint tracer glow so the arc reads at night
		DHAssets::Setup(Mesh, EDHShape::Cylinder, FLinearColor(0.22f, 0.24f, 0.12f));
		Mesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		Mesh->SetRelativeScale3D(FVector(0.045f, 0.045f, 0.1f));
		Glow->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
		Glow->SetIntensity(900.f);
		// clients simulate the flight between updates the same way
		Movement->bShouldBounce = false;
		Movement->bRotationFollowsVelocity = true;
		Movement->ProjectileGravityScale = 0.55f;
		return;
	}
	if (UStaticMesh* Model = DHAssets::Load(UDHAssetSettings::Get()->GrenadeMesh))
	{
		Mesh->SetStaticMesh(Model);
		Mesh->SetRelativeScale3D(FVector(1.f));
	}
	else
	{
		DHAssets::Setup(Mesh, EDHShape::Sphere, FLinearColor(0.15f, 0.2f, 0.1f));
		Mesh->SetRelativeScale3D(FVector(0.09f, 0.09f, 0.12f));
	}
	// small blinking light so you can see where it landed at night
	Glow->SetLightColor(FLinearColor(1.f, 0.2f, 0.1f));
}

void ADHProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Kind == EDHProjectile::Grenade)
	{
		Fuse -= DeltaSeconds;
		Glow->SetIntensity(FMath::Frac(Fuse * (Fuse < 0.8f ? 6.f : 2.f)) > 0.5f ? 1500.f : 0.f);
		Mesh->AddLocalRotation(FRotator(0.f, 0.f, Movement->Velocity.Size() * DeltaSeconds * 0.8f));
		if (Fuse <= 0.f && HasAuthority())
		{
			Detonate(GetActorLocation());
		}
	}
	else if (Kind == EDHProjectile::Launcher)
	{
		Fuse -= DeltaSeconds;
		if (Fuse <= 0.f && HasAuthority())
		{
			Detonate(GetActorLocation());
		}
	}
}

void ADHProjectile::OnBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	if (Kind == EDHProjectile::Acid || Kind == EDHProjectile::Launcher)
	{
		OnStop(Hit);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (GetNetMode() != NM_DedicatedServer && ImpactVelocity.Size() > 150.f && Now - LastBounceSound > 0.15f)
	{
		LastBounceSound = Now;
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->GrenadeBounceSound), GetActorLocation(), 1500.f, 0.7f);
	}
}

void ADHProjectile::OnStop(const FHitResult& Hit)
{
	if ((Kind == EDHProjectile::Acid || Kind == EDHProjectile::Launcher) && HasAuthority())
	{
		if (Kind == EDHProjectile::Launcher && FVector::Dist(LaunchLocation, GetActorLocation()) < 300.f)
		{
			// not armed yet: a dud that only hurts whatever it hit
			if (bDone)
			{
				return;
			}
			bDone = true;
			if (AActor* Target = Hit.GetActor())
			{
				UGameplayStatics::ApplyDamage(Target, 60.f, InstigatorController.Get(), this, UDamageType::StaticClass());
			}
			SetLifeSpan(1.f);
			return;
		}
		Detonate(Hit.bBlockingHit ? FVector(Hit.ImpactPoint) : GetActorLocation());
	}
}

void ADHProjectile::Detonate(const FVector& Location)
{
	if (bDone)
	{
		return;
	}
	bDone = true;
	if (Kind == EDHProjectile::Grenade)
	{
		ADHExplosion::Explode(GetWorld(), Location, 520.f, 170.f, InstigatorController.Get(), this, EDHBlast::Frag, 0.6f);
	}
	else if (Kind == EDHProjectile::Launcher)
	{
		ADHExplosion::Explode(GetWorld(), Location, 430.f, 190.f, InstigatorController.Get(), this, EDHBlast::Frag, 0.5f);
	}
	else
	{
		// splash on whoever is right there, then a puddle on the ground
		for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->bDead && FVector::Dist(It->GetActorLocation(), Location) < 160.f)
			{
				UGameplayStatics::ApplyDamage(*It, 12.f, InstigatorController.Get(), this, UDamageType::StaticClass());
			}
		}
		FHitResult Ground;
		FCollisionObjectQueryParams Walls(ECC_WorldStatic);
		FVector PoolAt = Location;
		if (GetWorld()->LineTraceSingleByObjectType(Ground, Location + FVector(0.f, 0.f, 50.f), Location - FVector(0.f, 0.f, 400.f), Walls))
		{
			PoolAt = Ground.ImpactPoint;
		}
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		P.Instigator = GetInstigator();
		GetWorld()->SpawnActor<ADHHazard>(ADHHazard::StaticClass(), PoolAt, FRotator::ZeroRotator, P);
	}
	Destroy();
}

// ============================================================================
// Acid puddle
// ============================================================================

ADHHazard::ADHHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	InitialLifeSpan = 5.f;
	Pool = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pool"));
	RootComponent = Pool;
	DHAssets::MakeVisualOnly(Pool);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Pool);
	Glow->SetUsingAbsoluteScale(true);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Glow->SetCastShadows(false);
	Glow->SetLightColor(FLinearColor(0.5f, 1.f, 0.1f));
	Glow->SetAttenuationRadius(400.f);
	Glow->SetIntensity(2500.f);
}

void ADHHazard::BeginPlay()
{
	Super::BeginPlay();
	DHAssets::Setup(Pool, EDHShape::Cylinder, FLinearColor(0.35f, 0.8f, 0.05f));
	Pool->SetWorldScale3D(FVector(Radius / 50.f, Radius / 50.f, 0.02f));
	Pool->AddWorldOffset(FVector(0.f, 0.f, 2.f));
}

void ADHHazard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// fade out over the last second
	const float Fade = FMath::Clamp(InitialLifeSpan - Age, 0.f, 1.f);
	Pool->SetWorldScale3D(FVector(Radius / 50.f * (0.6f + 0.4f * Fade), Radius / 50.f * (0.6f + 0.4f * Fade), 0.02f));
	Glow->SetIntensity(2500.f * Fade * (0.8f + 0.2f * FMath::Sin(Age * 9.f)));
	if (!HasAuthority() || Age < NextDamage)
	{
		return;
	}
	NextDamage = Age + 0.5f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		const FVector D = It->GetActorLocation() - GetActorLocation();
		if (!It->bDead && D.Size2D() < Radius && FMath::Abs(D.Z) < 150.f)
		{
			UGameplayStatics::ApplyDamage(*It, 5.f, GetInstigatorController(), this, UDamageType::StaticClass());
		}
	}
}
