#include "DHBuildable.h"

#include "DHZombie.h"
#include "DHCharacter.h"
#include "DHAssetSettings.h"
#include "DHEffects.h"
#include "DHExplosion.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHTracer.h"
#include "DHSaveGame.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
	// sentry turret layout (relative to the actor center, which sits Size.Z / 2 above the ground)
	constexpr float TurretPivotZ = 60.f;
	constexpr float TurretRange = 2800.f;
	constexpr float TurretShotInterval = 0.12f;
	constexpr int32 TurretBelt = 300;
	constexpr float ClaymoreTrigger = 320.f;
}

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
	DOREPLIFETIME(ADHBuildable, Ammo);
	DOREPLIFETIME(ADHBuildable, MaxAmmo);
	DOREPLIFETIME(ADHBuildable, AimYaw);
	DOREPLIFETIME(ADHBuildable, AimPitch);
	DOREPLIFETIME(ADHBuildable, bOn);
	DOREPLIFETIME(ADHBuildable, bPowered);
	DOREPLIFETIME(ADHBuildable, bActive);
	DOREPLIFETIME(ADHBuildable, Store);
	DOREPLIFETIME(ADHBuildable, GridMade);
	DOREPLIFETIME(ADHBuildable, GridUsed);
	DOREPLIFETIME(ADHBuildable, GridStored);
	DOREPLIFETIME(ADHBuildable, GridCapacity);
	DOREPLIFETIME(ADHBuildable, Crops);
	DOREPLIFETIME(ADHBuildable, Stash);
}

void ADHBuildable::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		MaxHealth = DHData::GetBuild(Piece).Health * HealthScale;
		Health = MaxHealth;
		if (IsTurret())
		{
			MaxAmmo = FMath::RoundToInt(TurretBelt * (HealthScale > 1.01f ? 1.5f : 1.f));
			Ammo = MaxAmmo;
		}
		// powered gear starts switched on, planters empty
		bOn = IsConsumer();
		if (IsPlanter())
		{
			const int32 Slots = Piece == EDHBuildPiece::BigPlanter ? 4 : 1;
			Crops.SetNum(Slots);
			CropGrowth.Init(0.f, Slots);
			CropWater.Init(0.f, Slots);
		}
	}
	FacingDir = GetActorForwardVector().GetSafeNormal2D();
	AimYaw = ShownYaw = GetActorRotation().Yaw;
	ApplyVisuals();
}

void ADHBuildable::SaveTo(FDHSavedPiece& Out) const
{
	Out.Piece = Piece;
	Out.Xform = GetActorTransform();
	Out.Health = Health;
	Out.HealthScale = HealthScale;
	Out.Ammo = Ammo;
	Out.bOn = bOn;
	Out.Store = Store;
	Out.Crops = Crops;
	Out.CropGrowth = CropGrowth;
	Out.CropWater = CropWater;
	Out.Stash = Stash;
}

void ADHBuildable::LoadFrom(const FDHSavedPiece& In)
{
	if (!HasAuthority())
	{
		return;
	}
	Health = FMath::Clamp(In.Health, 1.f, MaxHealth);
	if (IsTurret())
	{
		Ammo = FMath::Clamp(In.Ammo, 0, MaxAmmo);
	}
	bOn = In.bOn;
	Store = FMath::Clamp(In.Store, 0.f, FMath::Max(MaxStore(), In.Store));
	if (IsPlanter() && In.Crops.Num() == Crops.Num())
	{
		Crops = In.Crops;
		if (In.CropGrowth.Num() == Crops.Num()) CropGrowth = In.CropGrowth;
		if (In.CropWater.Num() == Crops.Num()) CropWater = In.CropWater;
	}
	Stash = In.Stash;
	// what a client would see from replication
	ApplyVisuals();
	UpdateStateVisuals();
	UpdateCropVisuals();
}

void ADHBuildable::OnRep_Piece()
{
	ApplyVisuals();
}

void ADHBuildable::OnRep_Health()
{
	if (LastSeenHealth >= 0.f && Health < LastSeenHealth - 0.01f && GetWorld())
	{
		LastHitTime = GetWorld()->GetTimeSeconds();
	}
	LastSeenHealth = Health;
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
	// the box stays as collision (lamp posts and shock fences are built from parts)
	Mesh->SetHiddenInGame(Model != nullptr || Piece == EDHBuildPiece::Lamp || Piece == EDHBuildPiece::ShockFence);
	Visual->SetStaticMesh(Model);
	Visual->SetVisibility(Model != nullptr);
	if (Model)
	{
		const FTransform Base(GetActorRotation(), GetActorLocation() - FVector(0.f, 0.f, Def.Size.Z * 0.5f));
		Visual->SetWorldTransform(PieceFit(Model) * Base);
	}

	// doors, windows and stairs collide with boxes of their own (BuildBaseParts)
	const bool bOwnBoxes = Piece == EDHBuildPiece::Door || Piece == EDHBuildPiece::WindowWall || Piece == EDHBuildPiece::Stairs;
	if (bOwnBoxes)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else if (Def.bBlocksPath)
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

	if (IsTurret())
	{
		SetActorTickInterval(0.f);
		BuildTurretVisuals();
		// the gun is the visual, the box only collides
		Mesh->SetHiddenInGame(true);
		Visual->SetVisibility(false);
	}
	else if (Piece == EDHBuildPiece::Claymore)
	{
		SetActorTickInterval(0.1f);
	}
	else if (Piece >= EDHBuildPiece::StoneWall)
	{
		BuildBaseParts();
		switch (Piece)
		{
		case EDHBuildPiece::Door: case EDHBuildPiece::WindTurbine: case EDHBuildPiece::Sprinkler: case EDHBuildPiece::Generator:
		case EDHBuildPiece::Campfire: case EDHBuildPiece::Flamethrower: case EDHBuildPiece::ShockFence:
			SetActorTickInterval(0.f);
			break;
		default:
			// nothing to animate: the once-a-second base logic runs from the game mode
			SetActorTickEnabled(false);
			break;
		}
	}
	else if (Piece != EDHBuildPiece::Spikes)
	{
		SetActorTickEnabled(false);
	}
}

void ADHBuildable::BuildTurretVisuals()
{
	if (bTurretVisualsBuilt)
	{
		return;
	}
	bTurretVisualsBuilt = true;
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	const FVector Center = GetActorLocation();
	const float GroundZ = -Def.Size.Z * 0.5f;

	auto MakePart = [this](USceneComponent* Parent, EDHShape Shape, const FLinearColor& Color) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetupAttachment(Parent);
		C->RegisterComponent();
		DHAssets::MakeVisualOnly(C);
		C->SetCastShadow(true);
		DHAssets::Setup(C, Shape, Color);
		TurretParts.Add(C);
		return C;
	};
	const FLinearColor Metal(0.07f, 0.075f, 0.07f);
	const FLinearColor Olive(0.17f, 0.19f, 0.12f);

	// tripod: a scene root that does not inherit the collision box scale
	USceneComponent* Base = NewObject<USceneComponent>(this);
	Base->SetupAttachment(Mesh);
	Base->SetUsingAbsoluteScale(true);
	Base->RegisterComponent();
	Base->SetWorldLocationAndRotation(Center, GetActorRotation());
	for (int32 i = 0; i < 3; ++i)
	{
		const float A = FMath::DegreesToRadians(i * 120.f + 30.f);
		const FVector Foot(FMath::Cos(A) * 48.f, FMath::Sin(A) * 48.f, GroundZ);
		const FVector Top(0.f, 0.f, TurretPivotZ - 18.f);
		UStaticMeshComponent* Leg = MakePart(Base, EDHShape::Cylinder, Metal);
		Leg->SetRelativeLocation((Foot + Top) * 0.5f);
		Leg->SetRelativeRotation(FRotationMatrix::MakeFromZ(Top - Foot).Rotator());
		Leg->SetRelativeScale3D(FVector(0.05f, 0.05f, (Top - Foot).Size() / 100.f));
	}
	UStaticMeshComponent* Column = MakePart(Base, EDHShape::Cylinder, Olive);
	Column->SetRelativeLocation(FVector(0.f, 0.f, TurretPivotZ - 14.f));
	Column->SetRelativeScale3D(FVector(0.16f, 0.16f, 0.16f));

	// pivot: turns and tilts toward the target
	TurretPivot = NewObject<USceneComponent>(this);
	TurretPivot->SetupAttachment(Mesh);
	TurretPivot->SetUsingAbsoluteLocation(true);
	TurretPivot->SetUsingAbsoluteRotation(true);
	TurretPivot->SetUsingAbsoluteScale(true);
	TurretPivot->RegisterComponent();
	TurretPivot->SetWorldLocationAndRotation(Center + FVector(0.f, 0.f, TurretPivotZ), FRotator(0.f, ShownYaw, 0.f));

	if (USkeletalMesh* Gun = DHAssets::Load(Art->TurretGunMesh))
	{
		TurretGun = NewObject<USkeletalMeshComponent>(this);
		TurretGun->SetupAttachment(TurretPivot);
		TurretGun->RegisterComponent();
		TurretGun->SetSkeletalMeshAsset(Gun);
		TurretGun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// template guns point along +Y with the grip near the origin
		TurretGun->SetRelativeLocationAndRotation(FVector(-18.f, 0.f, 0.f), FRotator(0.f, -90.f, 0.f));
		TurretGun->SetRelativeScale3D(FVector(1.3f));
	}
	else
	{
		UStaticMeshComponent* Body = MakePart(TurretPivot, EDHShape::Cube, Olive);
		Body->SetRelativeLocation(FVector(5.f, 0.f, 6.f));
		Body->SetRelativeScale3D(FVector(0.55f, 0.16f, 0.2f));
		UStaticMeshComponent* Barrel = MakePart(TurretPivot, EDHShape::Cylinder, Metal);
		Barrel->SetRelativeLocation(FVector(48.f, 0.f, 8.f));
		Barrel->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		Barrel->SetRelativeScale3D(FVector(0.05f, 0.05f, 0.5f));
	}
	if (UStaticMesh* Box = DHAssets::Load(Art->TurretAmmoMesh))
	{
		UStaticMeshComponent* AmmoBox = NewObject<UStaticMeshComponent>(this);
		AmmoBox->SetupAttachment(TurretPivot);
		AmmoBox->RegisterComponent();
		DHAssets::MakeVisualOnly(AmmoBox);
		AmmoBox->SetStaticMesh(Box);
		AmmoBox->SetRelativeLocationAndRotation(FVector(-8.f, 15.f, -16.f), FRotator(0.f, 90.f, 0.f));
		TurretParts.Add(AmmoBox);
	}
	else
	{
		UStaticMeshComponent* AmmoBox = MakePart(TurretPivot, EDHShape::Cube, Olive);
		AmmoBox->SetRelativeLocation(FVector(-8.f, 16.f, -6.f));
		AmmoBox->SetRelativeScale3D(FVector(0.3f, 0.14f, 0.2f));
	}
	// the gun is the visual now, the box only collides
	Mesh->SetHiddenInGame(true);
	Visual->SetVisibility(false);
}

FVector ADHBuildable::TurretMuzzle() const
{
	if (TurretGun && TurretGun->DoesSocketExist(TEXT("muzzleFlash")))
	{
		return TurretGun->GetSocketLocation(TEXT("muzzleFlash"));
	}
	const FRotator Aim(AimPitch, AimYaw, 0.f);
	return GetActorLocation() + FVector(0.f, 0.f, TurretPivotZ + 6.f) + Aim.Vector() * 70.f;
}

int32 ADHBuildable::Refill(int32 RifleRounds)
{
	if (!IsTurret() || RifleRounds <= 0 || Ammo >= MaxAmmo)
	{
		return 0;
	}
	const int32 Used = FMath::Min(RifleRounds, FMath::DivideAndRoundUp(MaxAmmo - Ammo, 2));
	Ammo = FMath::Min(MaxAmmo, Ammo + Used * 2);
	return Used;
}

void ADHBuildable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsTurret())
	{
		TickTurret(DeltaSeconds);
		return;
	}
	if (Piece >= EDHBuildPiece::StoneWall)
	{
		// door leaves swing everywhere (their box blocks), the rest only where someone looks
		if (GetNetMode() != NM_DedicatedServer || Piece == EDHBuildPiece::Door)
		{
			TickBaseVisuals(DeltaSeconds);
		}
		if (HasAuthority() && (Piece == EDHBuildPiece::Flamethrower || Piece == EDHBuildPiece::ShockFence))
		{
			TrapTimer += DeltaSeconds;
			if (TrapTimer >= 0.25f)
			{
				TrapTimer = 0.f;
				TickTrap();
			}
		}
		return;
	}
	if (!HasAuthority())
	{
		return;
	}
	if (Piece == EDHBuildPiece::Claymore)
	{
		TickClaymore();
		return;
	}
	if (Piece != EDHBuildPiece::Spikes)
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

// ---------------------------------------------------------------------------
// Claymore
// ---------------------------------------------------------------------------

void ADHBuildable::TickClaymore()
{
	if (bClaymoreFired)
	{
		return;
	}
	ADHHordeDirector* Director = ADHHordeDirector::Get(this);
	if (!Director)
	{
		return;
	}
	const FVector Loc = GetActorLocation();
	bool bTrip = false;
	Director->ForEachNearbyZombie(Loc, ClaymoreTrigger, [&](ADHZombie* Z)
	{
		// only what walks past the front
		if (FVector::DotProduct((Z->GetActorLocation() - Loc).GetSafeNormal2D(), FacingDir) > 0.15f)
		{
			bTrip = true;
		}
	});
	if (!bTrip)
	{
		return;
	}
	bClaymoreFired = true;
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const int32 Night = GS ? GS->DayNumber : 1;
	// the blast is thrown forward: its center sits in front of the mine
	ADHExplosion::Explode(GetWorld(), Loc + FacingDir * 140.f + FVector(0.f, 0.f, 20.f), 540.f, 260.f * (1.f + 0.08f * (Night - 1)), GetInstigatorController(), this, EDHBlast::Frag, 0.25f, true);
	Destroy();
}

// ---------------------------------------------------------------------------
// Sentry turret
// ---------------------------------------------------------------------------

ADHZombie* ADHBuildable::FindTurretTarget() const
{
	ADHHordeDirector* Director = ADHHordeDirector::Get(this);
	if (!Director)
	{
		return nullptr;
	}
	const FVector Loc = GetActorLocation();
	TArray<TPair<float, ADHZombie*>> Candidates;
	Director->ForEachNearbyZombie(Loc, TurretRange, [&](ADHZombie* Z)
	{
		Candidates.Emplace(FVector::DistSquared(Z->GetActorLocation(), Loc), Z);
	});
	Candidates.Sort([](const TPair<float, ADHZombie*>& A, const TPair<float, ADHZombie*>& B) { return A.Key < B.Key; });
	// nearest one it can actually shoot: the first thing in the line of fire is an infected (a few traces at most)
	const FVector Eye = Loc + FVector(0.f, 0.f, TurretPivotZ + 6.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHTurretSight), false, this);
	for (int32 i = 0; i < FMath::Min(Candidates.Num(), 6); ++i)
	{
		ADHZombie* Z = Candidates[i].Value;
		const FVector Chest = Z->GetActorLocation() + FVector(0.f, 0.f, 25.f * Z->GetActorScale3D().Z);
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Chest, ECC_Visibility, Params) || Cast<ADHZombie>(Hit.GetActor()))
		{
			return Z;
		}
	}
	return nullptr;
}

void ADHBuildable::TickTurret(float DeltaSeconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (HasAuthority())
	{
		if (Now >= NextTargetTime)
		{
			NextTargetTime = Now + 0.25f;
			ADHZombie* Current = TurretTarget.Get();
			if (!Current || Current->bDead || FVector::Dist(Current->GetActorLocation(), GetActorLocation()) > TurretRange)
			{
				TurretTarget = Ammo > 0 ? FindTurretTarget() : nullptr;
			}
		}
		ADHZombie* Z = TurretTarget.Get();
		if (Z && !Z->bDead)
		{
			const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, TurretPivotZ + 6.f);
			const FVector Chest = Z->GetActorLocation() + FVector(0.f, 0.f, 25.f * Z->GetActorScale3D().Z);
			const FRotator Want = (Chest - Eye).Rotation();
			AimYaw = FMath::FixedTurn(AimYaw, Want.Yaw, 420.f * DeltaSeconds);
			AimPitch = FMath::FixedTurn(AimPitch, FMath::Clamp(Want.Pitch, -35.f, 40.f), 240.f * DeltaSeconds);
			const bool bOnTarget = FMath::Abs(FMath::FindDeltaAngleDegrees(AimYaw, Want.Yaw)) < 8.f;
			if (bOnTarget && Ammo > 0 && Now >= NextShotTime)
			{
				NextShotTime = Now + TurretShotInterval;
				Ammo--;
				const FVector Start = Eye + FRotator(AimPitch, AimYaw, 0.f).Vector() * 60.f;
				const FVector Dir = FMath::VRandCone((Chest - Start).GetSafeNormal(), FMath::DegreesToRadians(1.3f));
				FVector End = Start + Dir * (TurretRange + 400.f);
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(DHTurretShot), false, this);
				bool bFlesh = false;
				if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
				{
					End = Hit.ImpactPoint;
					if (ADHZombie* HitZ = Cast<ADHZombie>(Hit.GetActor()))
					{
						const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
						const int32 Night = GS ? GS->DayNumber : 1;
						const bool bHead = Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
						const float Damage = 15.f * (1.f + 0.08f * (Night - 1)) * (bHead ? 2.f : 1.f);
						UGameplayStatics::ApplyPointDamage(HitZ, Damage, Dir, Hit, GetInstigatorController(), this, UDamageType::StaticClass());
						bFlesh = true;
					}
				}
				MulticastTurretShot(End, bFlesh);
				if (Now >= NextNoiseTime)
				{
					NextNoiseTime = Now + 2.f;
					if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
					{
						Director->ReportNoise(GetActorLocation(), 2500.f);
					}
				}
			}
		}
		ShownYaw = AimYaw;
		ShownPitch = AimPitch;
	}
	else
	{
		// smooth the replicated aim
		ShownYaw = FMath::FixedTurn(ShownYaw, AimYaw, 500.f * DeltaSeconds);
		ShownPitch = FMath::FixedTurn(ShownPitch, AimPitch, 300.f * DeltaSeconds);
	}
	if (TurretPivot)
	{
		TurretPivot->SetWorldRotation(FRotator(ShownPitch, ShownYaw, 0.f));
	}
}

void ADHBuildable::MulticastTurretShot_Implementation(FVector_NetQuantize End, bool bFlesh)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FVector Start = TurretMuzzle();
	const FDHWeaponVisual* V = Art->FindWeapon(EDHWeaponId::LMG);
	if (!V) V = Art->FindWeapon(EDHWeaponId::Rifle);
	if (V)
	{
		if (UNiagaraSystem* Flash = DHAssets::Load(V->MuzzleFlashFX))
		{
			if (TurretGun && TurretGun->DoesSocketExist(V->MuzzleFlashSocket))
			{
				UNiagaraFunctionLibrary::SpawnSystemAttached(Flash, TurretGun, V->MuzzleFlashSocket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
			}
			else
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Flash, Start, FRotator(ShownPitch, ShownYaw, 0.f), FVector(1.f), true);
			}
		}
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADHTracer* Tracer = GetWorld()->SpawnActor<ADHTracer>(ADHTracer::StaticClass(), Start, FRotator::ZeroRotator, P))
	{
		Tracer->Init(Start, End);
	}
	if (bFlesh)
	{
		DHFX::BloodHit(this, End, (End - Start).GetSafeNormal());
	}
	else
	{
		if (UNiagaraSystem* Impact = DHAssets::Load(Art->ImpactFX))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Impact, End, (Start - End).Rotation(), FVector(1.f), true);
		}
		DHFX::BulletHole(this, End, (Start - End).GetSafeNormal());
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->TurretFireSound), Start, 3500.f, 0.55f);
}

float ADHBuildable::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (!HasAuthority())
	{
		return 0.f;
	}
	Health -= DamageAmount;
	if (DamageAmount > 0.f)
	{
		LastHitTime = GetWorld()->GetTimeSeconds();
	}
	OnRep_Health();
	if (Health <= 0.f)
	{
		if (Piece == EDHBuildPiece::Claymore && !bClaymoreFired)
		{
			// shot or caught in a blast: it goes off
			bClaymoreFired = true;
			ADHExplosion::Explode(GetWorld(), GetActorLocation() + FacingDir * 140.f, 540.f, 260.f, GetInstigatorController(), this, EDHBlast::Frag, 0.25f, true);
		}
		Destroy();
	}
	return DamageAmount;
}
