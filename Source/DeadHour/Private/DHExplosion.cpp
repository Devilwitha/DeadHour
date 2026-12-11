#include "DHExplosion.h"

#include "DHAssetSettings.h"
#include "DHEffects.h"
#include "DHBarrel.h"
#include "DHBuildable.h"
#include "DHDamageTypes.h"
#include "DHCharacter.h"
#include "DHHordeDirector.h"
#include "DHPlayerState.h"
#include "DHZombie.h"
#include "DHNPC.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ADHExplosion::ADHExplosion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicatingMovement(false);
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	InitialLifeSpan = 2.f;

	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	RootComponent = Ball;
	DHAssets::MakeVisualOnly(Ball);

	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	Flash->SetupAttachment(Ball);
	Flash->SetUsingAbsoluteScale(true);
	Flash->SetCastShadows(false);
	Flash->SetIntensity(0.f);
}

void ADHExplosion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHExplosion, Radius);
	DOREPLIFETIME(ADHExplosion, Kind);
}

void ADHExplosion::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		Ball->SetHiddenInGame(true);
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FLinearColor Color = Kind == EDHBlast::Bile ? FLinearColor(0.7f, 0.9f, 0.1f) : Kind == EDHBlast::Slam ? FLinearColor(0.55f, 0.45f, 0.35f) : FLinearColor(1.f, 0.55f, 0.15f);
	DHAssets::Setup(Ball, EDHShape::Sphere, Color);
	Ball->SetWorldScale3D(FVector(0.1f));
	Flash->SetLightColor(Color);
	Flash->SetAttenuationRadius(Radius * 3.f);
	Flash->SetIntensity(Kind == EDHBlast::Slam ? 0.f : 60000.f);

	// the real fireball when the FPS template is there, the expanding ball stays as a quick flash
	if (Kind == EDHBlast::Frag)
	{
		if (UNiagaraSystem* FX = DHAssets::Load(Art->ExplosionFX))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, GetActorLocation(), FRotator::ZeroRotator, FVector(Radius / 450.f), true);
		}
	}
	else if (UNiagaraSystem* Dust = DHAssets::Load(Art->ImpactFX))
	{
		for (int32 i = 0; i < 6; ++i)
		{
			const FRotator Dir(-20.f, i * 60.f, 0.f);
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Dust, GetActorLocation() + Dir.Vector() * Radius * 0.3f, Dir, FVector(2.f), true);
		}
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ExplosionSound), GetActorLocation(), 6000.f, Kind == EDHBlast::Slam ? 0.7f : 1.f);
	if (Kind == EDHBlast::Frag)
	{
		DHFX::Scorch(this, GetActorLocation(), FMath::Clamp(Radius * 0.45f, 110.f, 300.f));
	}
	else if (Kind == EDHBlast::Bile)
	{
		DHFX::BloodPool(this, GetActorLocation(), FMath::Clamp(Radius * 0.3f, 80.f, 200.f)); // what was inside the bloater
	}

	// shake whoever stands close
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		ADHCharacter* Char = PC && PC->IsLocalController() ? Cast<ADHCharacter>(PC->GetPawn()) : nullptr;
		if (Char)
		{
			const float D = FVector::Dist(Char->GetActorLocation(), GetActorLocation());
			const float Strength = FMath::Clamp(1.f - D / (Radius * 4.f), 0.f, 1.f);
			if (Strength > 0.f)
			{
				Char->AddCameraShake(Strength * (Kind == EDHBlast::Slam ? 1.3f : 1.f));
			}
		}
	}
}

void ADHExplosion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	Age += DeltaSeconds;
	// fast expanding, fading ball + light
	const float T = FMath::Clamp(Age / 0.35f, 0.f, 1.f);
	const float Size = Radius / 50.f * (Kind == EDHBlast::Slam ? FMath::Lerp(0.2f, 1.f, T) : FMath::Lerp(0.15f, 0.7f, T));
	Ball->SetWorldScale3D(Kind == EDHBlast::Slam ? FVector(Size, Size, 0.08f) : FVector(Size));
	Ball->SetVisibility(T < 1.f);
	Flash->SetIntensity(Kind == EDHBlast::Slam ? 0.f : 60000.f * FMath::Square(1.f - FMath::Clamp(Age / 0.5f, 0.f, 1.f)));
}

void ADHExplosion::Explode(UWorld* World, const FVector& Location, float Radius, float Damage, AController* Instigator, AActor* Causer,
	EDHBlast Kind, float StructureScale, bool bHurtZombies)
{
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADHExplosion* FX = World->SpawnActorDeferred<ADHExplosion>(ADHExplosion::StaticClass(), FTransform(Location), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		FX->Radius = Radius;
		FX->Kind = Kind;
		FX->FinishSpawning(FTransform(Location));
	}

	// Demolition perk
	if (Kind == EDHBlast::Frag && Instigator)
	{
		if (const ADHPlayerState* PS = Instigator->GetPlayerState<ADHPlayerState>())
		{
			Damage *= 1.f + 0.3f * PS->GetPerk(EDHPerk::Demolition);
		}
	}

	const FVector Origin = Location + FVector(0.f, 0.f, 30.f);
	auto HasLineOfSight = [World, &Origin](const FVector& Target)
	{
		FCollisionObjectQueryParams Walls(ECC_WorldStatic);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHBlastLOS), false);
		return !World->LineTraceTestByObjectType(Origin, Target, Walls, Params);
	};
	auto Falloff = [Radius](float Dist) { return 1.f - 0.65f * FMath::Clamp(Dist / Radius, 0.f, 1.f); };

	TArray<AActor*> Victims;
	if (bHurtZombies)
	{
		if (ADHHordeDirector* Director = ADHHordeDirector::Get(World))
		{
			Director->ForEachNearbyZombie(Location, Radius, [&Victims, Causer](ADHZombie* Z) { if (Z != Causer) Victims.Add(Z); });
		}
	}
	for (TActorIterator<ADHCharacter> It(World); It; ++It)
	{
		if (!It->bDead && FVector::DistSquared(It->GetActorLocation(), Location) < Radius * Radius)
		{
			Victims.Add(*It);
		}
	}
	for (TActorIterator<ADHNPC> It(World); It; ++It)
	{
		if (!It->bDead && FVector::DistSquared(It->GetActorLocation(), Location) < Radius * Radius)
		{
			Victims.Add(*It);
		}
	}
	for (AActor* V : Victims)
	{
		const FVector Target = V->GetActorLocation();
		const float Dist = FVector::Dist(Target, Location);
		if (!HasLineOfSight(Target))
		{
			continue;
		}
		float Dmg = Damage * Falloff(Dist);
		ACharacter* AsChar = Cast<ACharacter>(V);
		if (ADHCharacter* Survivor = Cast<ADHCharacter>(V))
		{
			if (Instigator && Survivor->GetController() == Instigator)
			{
				// your own grenade hurts, your own claymore barely
				Dmg *= Cast<ADHBuildable>(Causer) ? 0.1f : 0.5f;
			}
		}
		UGameplayStatics::ApplyDamage(V, Dmg, Instigator, Causer, UDHBlastDamage::StaticClass());
		if (AsChar && AsChar->GetCharacterMovement())
		{
			const FVector Push = ((Target - Location).GetSafeNormal2D() * 600.f + FVector(0.f, 0.f, 280.f)) * Falloff(Dist);
			AsChar->LaunchCharacter(Push, true, true);
		}
	}
	// fuel barrels go off too
	for (TActorIterator<ADHBarrel> It(World); It; ++It)
	{
		if (*It != Causer && !It->bExploded && FVector::DistSquared(It->GetActorLocation(), Location) < Radius * Radius)
		{
			UGameplayStatics::ApplyDamage(*It, Damage, Instigator, Causer, UDHBlastDamage::StaticClass());
		}
	}
	if (StructureScale > 0.f)
	{
		for (TActorIterator<ADHBuildable> It(World); It; ++It)
		{
			const float Dist = FVector::Dist(It->GetActorLocation(), Location);
			if (Dist < Radius)
			{
				UGameplayStatics::ApplyDamage(*It, Damage * StructureScale * Falloff(Dist), Instigator, Causer, UDamageType::StaticClass());
			}
		}
	}
	// loud: everything around comes to look
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(World))
	{
		Director->ReportNoise(Location, Kind == EDHBlast::Frag ? 6000.f : 2500.f);
	}
}
