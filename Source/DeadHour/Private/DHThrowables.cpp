#include "DHThrowables.h"

#include "DHAssetSettings.h"
#include "DHCharacter.h"
#include "DHFire.h"
#include "DHHordeDirector.h"
#include "DHZombie.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

namespace
{
	/** Ground under a point (floors of walk-in buildings and base pieces count). */
	FVector GroundBelow(const UWorld* World, const FVector& Location)
	{
		FHitResult Hit;
		FCollisionObjectQueryParams Q(ECC_WorldStatic);
		Q.AddObjectTypesToQuery(ECC_WorldDynamic);
		if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.f, 0.f, 40.f), Location - FVector(0.f, 0.f, 500.f), Q))
		{
			return Hit.ImpactPoint;
		}
		return Location;
	}
}

// ============================================================================
// Molotov fire
// ============================================================================

ADHFireArea::ADHFireArea()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	InitialLifeSpan = Duration + 1.5f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ADHFireArea* ADHFireArea::Spawn(UWorld* World, const FVector& Location, APawn* InstigatorPawn, AController* InCredit)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.Instigator = InstigatorPawn;
	ADHFireArea* A = World->SpawnActor<ADHFireArea>(ADHFireArea::StaticClass(), GroundBelow(World, Location), FRotator::ZeroRotator, P);
	if (A)
	{
		A->Credit = InCredit;
	}
	return A;
}

void ADHFireArea::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// the same scatter of flames on every machine: seeded by where it landed
	const FVector At = GetActorLocation();
	FRandomStream Stream(GetTypeHash(FIntVector(FMath::RoundToInt(At.X), FMath::RoundToInt(At.Y), FMath::RoundToInt(At.Z))));
	for (int32 i = 0; i < 9; ++i)
	{
		UDHFireComponent* F = NewObject<UDHFireComponent>(this);
		F->SetupAttachment(RootComponent);
		F->RegisterComponent();
		if (i == 0)
		{
			F->Setup(130.f, false, 9000.f, 1300.f);
		}
		else
		{
			const float Ang = (i - 1) * 45.f + Stream.FRandRange(-15.f, 15.f);
			const float Dist = Stream.FRandRange(90.f, Radius * 0.85f);
			F->SetRelativeLocation(FRotator(0.f, Ang, 0.f).Vector() * Dist);
			F->Setup(Stream.FRandRange(60.f, 110.f));
		}
		Flames.Add(F);
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->MolotovSound), At, 3000.f, 1.f);
	if (USoundBase* Crackle = DHAssets::Load(Art->FireSound))
	{
		Loop = UGameplayStatics::SpawnSoundAttached(Crackle, RootComponent, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.9f);
	}
}

void ADHFireArea::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Loop)
	{
		Loop->Stop();
	}
	Super::EndPlay(Reason);
}

void ADHFireArea::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= Duration && !bOut)
	{
		bOut = true;
		if (Loop)
		{
			Loop->FadeOut(1.f, 0.f);
		}
	}
	// the outer flames die first
	for (int32 i = Flames.Num() - 1; i >= 0; --i)
	{
		const float OutAt = Duration - 1.2f + 1.2f * (1.f - (float)i / FMath::Max(1, Flames.Num()));
		if (Flames[i] && Flames[i]->IsBurning() && Age >= OutAt)
		{
			Flames[i]->SetBurning(false);
		}
	}
	if (!HasAuthority() || bOut || Age < NextDamage)
	{
		return;
	}
	NextDamage = Age + 0.5f;
	const FVector At = GetActorLocation();
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->ForEachNearbyZombie(At, Radius, [this, &At](ADHZombie* Z)
		{
			if (!Z->bDead && FMath::Abs(Z->GetActorLocation().Z - At.Z) < 200.f)
			{
				Z->Ignite(4.f, 22.f, Credit.Get());
			}
		});
	}
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		const FVector D = It->GetActorLocation() - At;
		if (!It->bDead && D.Size2D() < Radius * 0.9f && D.Z > -60.f && D.Z < 200.f)
		{
			UGameplayStatics::ApplyDamage(*It, 6.f, Credit.Get(), this, UDamageType::StaticClass());
		}
	}
}

// ============================================================================
// Smoke
// ============================================================================

ADHSmokeCloud::ADHSmokeCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	InitialLifeSpan = Duration + 3.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

ADHSmokeCloud* ADHSmokeCloud::Spawn(UWorld* World, const FVector& Location)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<ADHSmokeCloud>(ADHSmokeCloud::StaticClass(), GroundBelow(World, Location), FRotator::ZeroRotator, P);
}

float ADHSmokeCloud::CurrentRadius() const
{
	const float Grow = FMath::Clamp(Age / 2.f, 0.f, 1.f);
	const float Thin = FMath::Clamp((Duration - Age) / 2.f, 0.f, 1.f);
	return MaxRadius * FMath::Sqrt(Grow) * Thin;
}

bool ADHSmokeCloud::BlocksSight(const UWorld* World, const FVector& A, const FVector& B, FVector* OutCloud)
{
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ADHSmokeCloud> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const float R = It->CurrentRadius() * 0.85f;
		if (R < 60.f)
		{
			continue;
		}
		const FVector C = It->GetActorLocation();
		// a column of smoke about 4 m high
		if (A.Z > C.Z + 420.f && B.Z > C.Z + 420.f)
		{
			continue;
		}
		const FVector Closest = FMath::ClosestPointOnSegment(FVector(C.X, C.Y, 0.f), FVector(A.X, A.Y, 0.f), FVector(B.X, B.Y, 0.f));
		if (FVector::DistSquared2D(Closest, C) < R * R)
		{
			if (OutCloud)
			{
				*OutCloud = C;
			}
			return true;
		}
	}
	return false;
}

void ADHSmokeCloud::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->SmokeSound))
	{
		Hiss = UGameplayStatics::SpawnSoundAttached(Sound, RootComponent, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true, 0.8f);
	}
}

void ADHSmokeCloud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Hiss)
	{
		Hiss->Stop();
	}
	Super::EndPlay(Reason);
}

void ADHSmokeCloud::Puff()
{
	UNiagaraSystem* FX = DHAssets::Load(UDHAssetSettings::Get()->SmokeFX);
	if (!FX)
	{
		return;
	}
	// a few plumes spread over the cloud so it reads as one big wall of smoke
	const float R = CurrentRadius();
	const int32 N = Puffs.Num() == 0 ? 1 : 3;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector Offset = i == 0 ? FVector::ZeroVector : FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f).Vector() * FMath::FRandRange(0.3f, 0.7f) * R;
		if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttached(FX, RootComponent, NAME_None, Offset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true))
		{
			Puffs.Add(C);
		}
	}
}

void ADHSmokeCloud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Age >= NextPuff && Age < Duration - 3.f)
	{
		NextPuff = Age + 3.f;
		Puff();
	}
	if (Age >= Duration && Hiss && Hiss->IsPlaying())
	{
		Hiss->FadeOut(1.5f, 0.f);
	}
	Puffs.RemoveAll([](const UNiagaraComponent* C) { return !IsValid(C); });
}

// ============================================================================
// Flashbang
// ============================================================================

ADHFlashBurst::ADHFlashBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetNetCullDistanceSquared(FMath::Square(15000.f));
	InitialLifeSpan = 1.f;
	Flash = CreateDefaultSubobject<UPointLightComponent>(TEXT("Flash"));
	RootComponent = Flash;
	Flash->SetCastShadows(false);
	Flash->SetLightColor(FLinearColor(0.9f, 0.95f, 1.f));
	Flash->SetAttenuationRadius(2600.f);
	Flash->SetIntensity(0.f);
}

ADHFlashBurst* ADHFlashBurst::Spawn(UWorld* World, const FVector& Location, AController* Credit)
{
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.Instigator = Credit ? Credit->GetPawn() : nullptr;
	return World->SpawnActor<ADHFlashBurst>(ADHFlashBurst::StaticClass(), Location + FVector(0.f, 0.f, 20.f), FRotator::ZeroRotator, P);
}

void ADHFlashBurst::BeginPlay()
{
	Super::BeginPlay();
	const FVector At = GetActorLocation();
	FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	if (HasAuthority())
	{
		// every infected that has a line to it reels about, blind
		int32 Blinded = 0, Seen = 0;
		if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
		{
			Director->ForEachNearbyZombie(At, Range, [this, &At, &Walls, &Blinded, &Seen](ADHZombie* Z)
			{
				++Seen;
				const FVector Eye = Z->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				FHitResult Hit;
				if (Z->bDead || (GetWorld()->LineTraceSingleByObjectType(Hit, At, Eye, Walls) && Hit.GetActor() != Z))
				{
					return;
				}
				const float Near = 1.f - FVector::Dist(At, Eye) / Range;
				Z->Flash(2.5f + 3.f * Near);
				++Blinded;
			});
		}
		UE_LOG(LogTemp, Log, TEXT("DHTest flash: %d infected blinded (%d in range)"), Blinded, Seen);
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	Flash->SetIntensity(400000.f);
	DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->FlashbangSound), At, 4000.f, 1.f);
	// this machine's own survivor: how much of it did they see?
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ADHCharacter* Me = PC ? Cast<ADHCharacter>(PC->GetPawn()) : nullptr;
	if (!Me || Me->bDead)
	{
		return;
	}
	const FVector Eye = Me->GetCameraLocation();
	const float Dist = FVector::Dist(Eye, At);
	if (Dist > Range)
	{
		return;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHFlash), false, Me);
	if (GetWorld()->LineTraceTestByObjectType(Eye, At, Walls, Params))
	{
		Me->AddCameraShake(0.15f);
		return;
	}
	const float Facing = FVector::DotProduct(Me->GetCameraForward(), (At - Eye).GetSafeNormal());
	const float Look = Facing > 0.5f ? 1.f : Facing > 0.f ? 0.55f : 0.2f;
	const float Near = FMath::Clamp(1.f - Dist / Range, 0.f, 1.f);
	Me->Blind((1.f + 4.f * Near) * Look);
	UE_LOG(LogTemp, Log, TEXT("DHTest flash: you were blinded for %.1f s (%.0f m, facing %.2f)"), (1.f + 4.f * Near) * Look, Dist / 100.f, Facing);
	Me->AddCameraShake(0.3f * Near);
}

void ADHFlashBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (GetNetMode() != NM_DedicatedServer)
	{
		Flash->SetIntensity(400000.f * FMath::Clamp(1.f - Age / 0.3f, 0.f, 1.f));
	}
}
