#include "DHZombie.h"

#include "DHBuildable.h"
#include "DHCharacter.h"
#include "DHDamageTypes.h"
#include "DHExplosion.h"
#include "DHGameMode.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHInventoryComponent.h"
#include "DHPickup.h"
#include "DHPlayerState.h"
#include "DHProjectile.h"
#include "DHSurvivalComponent.h"
#include "DHAssetSettings.h"

#include "Animation/AnimMontage.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Sound/SoundBase.h"

#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

ADHZombie::ADHZombie()
{
	PrimaryActorTick.bCanEverTick = true;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(15.f);

	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 540.f, 0.f);
	Move->MaxWalkSpeed = 250.f;
	Move->MaxStepHeight = 50.f;
	Move->bUseRVOAvoidance = false;
	Move->JumpZVelocity = 420.f;

	auto MakePart = [this](const TCHAR* Name, bool bHitbox) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetCapsuleComponent());
		if (bHitbox) DHAssets::MakeHitbox(C); else DHAssets::MakeVisualOnly(C);
		return C;
	};
	BodyMesh = MakePart(TEXT("BodyMesh"), true);
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -18.f));
	BodyMesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.45f));
	HeadMesh = MakePart(TEXT("HeadMesh"), true);
	HeadMesh->SetRelativeLocation(FVector(8.f, 0.f, 70.f));
	HeadMesh->SetRelativeScale3D(FVector(0.34f));
	HeadMesh->ComponentTags.Add(TEXT("Head"));
	ArmL = MakePart(TEXT("ArmL"), false);
	ArmL->SetRelativeLocation(FVector(35.f, -24.f, 35.f));
	ArmL->SetRelativeScale3D(FVector(0.6f, 0.1f, 0.1f));
	ArmR = MakePart(TEXT("ArmR"), false);
	ArmR->SetRelativeLocation(FVector(35.f, 24.f, 35.f));
	ArmR->SetRelativeScale3D(FVector(0.6f, 0.1f, 0.1f));
	Extra = MakePart(TEXT("Extra"), false);
	Extra->SetVisibility(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(GetCapsuleComponent());
	Glow->SetRelativeLocation(FVector(30.f, 0.f, 60.f));
	Glow->SetCastShadows(false);
	Glow->SetIntensity(0.f);
	Glow->SetAttenuationRadius(300.f);

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// hundreds of zombies: only animate what someone can see
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void ADHZombie::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHZombie, Type);
	DOREPLIFETIME(ADHZombie, bDead);
	DOREPLIFETIME(ADHZombie, MeshIndex);
	DOREPLIFETIME(ADHZombie, bFuseLit);
}

void ADHZombie::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyVisuals();
}

void ADHZombie::BeginPlay()
{
	Super::BeginPlay();
	NextThinkTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.f, 0.3f);
	NextSpecialTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(2.f, 5.f);
	NextSummonTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(7.f, 10.f); // the matriarch shows herself before calling help
	WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
	AnimTime = FMath::FRandRange(0.f, 10.f);
	if (HasAuthority())
	{
		if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
		{
			Director->RegisterZombie(this);
		}
	}
}

void ADHZombie::Init(EDHZombieType InType, bool bInHorde, int32 Night)
{
	Type = InType;
	bHorde = bInHorde;
	const int32 NumMeshes = UDHAssetSettings::Get()->ZombieMeshes.Num();
	MeshIndex = NumMeshes > 0 ? FMath::RandRange(0, NumMeshes - 1) : -1;
	const FDHZombieDef& Def = DHData::GetZombie(Type);
	const float NightScale = FMath::Max(0, Night - 1);
	Health = Def.Health * (1.f + 0.12f * NightScale);
	Damage = Def.Damage * (1.f + 0.06f * NightScale);
	MoveSpeed = FMath::FRandRange(Def.SpeedMin, Def.SpeedMax);
	if (IsBoss())
	{
		// tougher with more survivors
		int32 Players = 0;
		for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It) { if (!It->bDead) ++Players; }
		Health *= 1.f + 0.6f * FMath::Max(0, Players - 1);
		bHorde = true;
	}
	MaxHealth = Health;
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	ApplyVisuals();
}

void ADHZombie::OnRep_Type()
{
	ApplyVisuals();
}

void ADHZombie::ApplyVisuals()
{
	const FDHZombieDef& Def = DHData::GetZombie(Type);
	FVector Scale(Def.Scale);
	if (Type == EDHZombieType::Bloater)  Scale *= FVector(1.25f, 1.25f, 0.95f);
	if (Type == EDHZombieType::Screamer) Scale *= FVector(0.85f, 0.85f, 1.1f);
	if (Type == EDHZombieType::Leaper)   Scale *= FVector(0.8f, 0.8f, 1.f);
	SetActorScale3D(Scale);

	// glow: bloater belly, spitter mouth, boss eyes
	FLinearColor GlowColor = FLinearColor::Black;
	float GlowPower = 0.f;
	switch (Type)
	{
	case EDHZombieType::Bloater: GlowColor = FLinearColor(1.f, 0.55f, 0.1f); GlowPower = 2500.f; break;
	case EDHZombieType::Spitter: GlowColor = FLinearColor(0.5f, 1.f, 0.1f);  GlowPower = 1200.f; break;
	case EDHZombieType::Boss:    GlowColor = FLinearColor(1.f, 0.08f, 0.05f); GlowPower = 4000.f; break;
	case EDHZombieType::Screamer:GlowColor = FLinearColor(0.7f, 0.8f, 1.f);  GlowPower = 600.f; break;
	case EDHZombieType::Matriarch:GlowColor = FLinearColor(0.7f, 0.2f, 1.f); GlowPower = 4000.f; break;
	default: break;
	}
	Glow->SetLightColor(GlowColor);
	Glow->SetIntensity(GlowPower);
	Glow->SetVisibility(GlowPower > 0.f);

	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	USkeletalMesh* Model = Art->ZombieMeshes.IsValidIndex(MeshIndex) ? DHAssets::Load(Art->ZombieMeshes[MeshIndex]) : nullptr;
	bHasCustomMesh = Model != nullptr;

	// riot vest / swollen belly
	const bool bExtra = Type == EDHZombieType::Armored || Type == EDHZombieType::Bloater;
	Extra->SetVisibility(bExtra);
	if (bExtra)
	{
		const bool bVest = Type == EDHZombieType::Armored;
		DHAssets::Setup(Extra, bVest ? EDHShape::Cube : EDHShape::Sphere, bVest ? FLinearColor(0.03f, 0.035f, 0.05f) : FLinearColor(0.9f, 0.5f, 0.12f));
		Extra->SetRelativeLocation(bVest ? FVector(2.f, 0.f, 22.f) : FVector(14.f, 0.f, 2.f));
		Extra->SetRelativeScale3D(bVest ? FVector(0.42f, 0.55f, 0.62f) : FVector(0.62f, 0.62f, 0.58f));
	}

	if (bHasCustomMesh)
	{
		if (GetMesh()->GetSkeletalMeshAsset() != Model)
		{
			GetMesh()->SetSkeletalMeshAsset(Model);
			GetMesh()->SetRelativeTransform(Art->ZombieMeshTransform);
			if (UClass* Anim = DHAssets::LoadClass(Art->ZombieAnimClass))
			{
				GetMesh()->SetAnimInstanceClass(Anim);
			}
		}
		// human models get a sickly paint: the configured tints for the common infected, a type color for the specials
		if (Art->ZombieTintParameter != NAME_None)
		{
			const bool bCommon = Type == EDHZombieType::Shambler || Type == EDHZombieType::Runner || Type == EDHZombieType::Brute;
			const FLinearColor Tint = (bCommon && Art->ZombieTints.Num() > 0) ? Art->ZombieTints[(int32)Type % Art->ZombieTints.Num()] : Def.Skin;
			for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
			{
				if (UMaterialInstanceDynamic* MID = GetMesh()->CreateDynamicMaterialInstance(i))
				{
					MID->SetVectorParameterValue(Art->ZombieTintParameter, Tint);
				}
			}
		}
		// primitive hitboxes stay for hit detection but are invisible
		BodyMesh->SetHiddenInGame(true);
		HeadMesh->SetHiddenInGame(true);
		ArmL->SetHiddenInGame(true);
		ArmR->SetHiddenInGame(true);
		return;
	}
	DHAssets::Setup(BodyMesh, EDHShape::Cylinder, Def.Clothes);
	DHAssets::Setup(HeadMesh, EDHShape::Sphere, Def.Skin);
	DHAssets::Setup(ArmL, EDHShape::Cube, Def.Skin);
	DHAssets::Setup(ArmR, EDHShape::Cube, Def.Skin);
}

float ADHZombie::CurrentSpeed() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	float Speed = MoveSpeed;
	if (Now < EnragedUntil) Speed *= 1.35f;
	if (Now < StaggerUntil) Speed *= 0.35f;
	if (Now < ChargeUntil)  Speed = 1150.f;
	if (Now < HoldUntil)    Speed = 0.f;
	return Speed;
}

void ADHZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead || CustomTimeDilation <= 0.f)
	{
		return; // dead, or frozen for a test
	}
	const float Now = GetWorld()->GetTimeSeconds();

	// growls (client side, only near the local player)
	if (GetNetMode() != NM_DedicatedServer && Now > NextGrowlTime)
	{
		NextGrowlTime = Now + FMath::FRandRange(4.f, 12.f);
		const TArray<TSoftObjectPtr<USoundBase>>& Growls = UDHAssetSettings::Get()->ZombieGrowls;
		APlayerController* LocalPC = GetWorld()->GetFirstPlayerController();
		APawn* LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;
		if (Growls.Num() > 0 && LocalPawn && FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) < FMath::Square(2500.f))
		{
			DHAssets::PlaySound3D(this, DHAssets::Load(Growls[FMath::RandRange(0, Growls.Num() - 1)]), GetActorLocation(), 2500.f, IsBoss() ? 1.f : 0.8f);
		}
	}

	// bloater: belly pulses, fast when the fuse is lit
	if (Type == EDHZombieType::Bloater && GetNetMode() != NM_DedicatedServer)
	{
		const float Rate = bFuseLit ? 22.f : 3.f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * Rate);
		Glow->SetIntensity((bFuseLit ? 9000.f : 1500.f) * (0.4f + 0.6f * Pulse));
		Extra->SetRelativeScale3D(FVector(0.62f) * (1.f + (bFuseLit ? 0.12f : 0.04f) * Pulse));
	}

	// cheap procedural "animation" for the placeholder shapes: arm swing + body sway
	if (!bHasCustomMesh)
	{
		AnimTime += DeltaSeconds * (GetVelocity().Size2D() / 120.f + 1.f);
		const float Swing = FMath::Sin(AnimTime * 2.f) * 12.f;
		ArmL->SetRelativeRotation(FRotator(Swing - 10.f, 0.f, 0.f));
		ArmR->SetRelativeRotation(FRotator(-Swing - 10.f, 0.f, 0.f));
		BodyMesh->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Sin(AnimTime) * 6.f));
	}

	if (!HasAuthority())
	{
		return;
	}

	if (IsBoss())
	{
		if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
		{
			GS->BossHealth = GetHealthPct();
			GS->bBossAlive = true;
			GS->BossType = Type;
		}
	}

	if (Type == EDHZombieType::Bloater && bFuseLit && Now >= FuseTime)
	{
		BlowUp(nullptr);
		return;
	}

	if (Now >= NextThinkTime)
	{
		Think();
	}
	GetCharacterMovement()->MaxWalkSpeed = (bHasNoise || Target.IsValid() || Now < ChargeUntil) ? CurrentSpeed() : FMath::Min(CurrentSpeed(), 140.f);

	const FVector Dir = Now < ChargeUntil ? ChargeDir : MoveDir;
	if (!Dir.IsNearlyZero() && Now >= HoldUntil)
	{
		AddMovementInput(Dir, 1.f);
	}

	// Behemoth charge: the first survivor in the way gets run over
	ADHCharacter* T = Target.Get();
	if (Now < ChargeUntil && !bChargeHit && T && !T->bDead && FVector::Dist2D(T->GetActorLocation(), GetActorLocation()) < 260.f)
	{
		bChargeHit = true;
		ChargeUntil = Now;
		UGameplayStatics::ApplyDamage(T, Damage * 0.9f, GetController(), this, UDHBlastDamage::StaticClass());
		T->LaunchCharacter((T->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 400.f), true, true);
		MulticastAttackFX();
	}
	// Leaper: lands on you
	if (Now < LeapUntil && !bLeapHit && T && !T->bDead && FVector::Dist(T->GetActorLocation(), GetActorLocation()) < 170.f)
	{
		bLeapHit = true;
		NextAttackTime = Now + 0.8f;
		UGameplayStatics::ApplyDamage(T, Damage * 1.6f, GetController(), this, UDamageType::StaticClass());
		T->LaunchCharacter((T->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 350.f + FVector(0.f, 0.f, 150.f), true, true);
		if (FMath::FRand() < 0.4f) T->Survival->bBleeding = true;
		MulticastAttackFX();
	}

	// Attack: players first, then whatever barricade is in our way
	if (Now >= NextAttackTime && Now >= HoldUntil)
	{
		if (T && !T->bDead)
		{
			const FVector Delta = T->GetActorLocation() - GetActorLocation();
			const float Reach = (IsBoss() ? 130.f : 150.f) * GetActorScale3D().X;
			if (Delta.Size2D() < Reach && FMath::Abs(Delta.Z) < 160.f * GetActorScale3D().Z)
			{
				if (Type == EDHZombieType::Bloater)
				{
					// arms out, hissing: one second to get away
					if (!bFuseLit)
					{
						bFuseLit = true;
						FuseTime = Now + 0.9f;
						MulticastAttackFX();
					}
					return;
				}
				NextAttackTime = Now + (Type == EDHZombieType::Runner ? 0.9f : IsBoss() ? 1.6f : 1.3f);
				UGameplayStatics::ApplyDamage(T, Damage, GetController(), this, UDamageType::StaticClass());
				MulticastAttackFX();
				if (!T->bDead)
				{
					if (FMath::FRand() < 0.25f) T->Survival->bBleeding = true;
					if (FMath::FRand() < 0.08f) T->Survival->bInfected = true;
					if (IsBoss())
					{
						T->LaunchCharacter(Delta.GetSafeNormal2D() * 700.f + FVector(0.f, 0.f, 300.f), true, true);
					}
				}
				return;
			}
		}
		if (AActor* Smash = SmashTarget.Get())
		{
			if (FVector::Dist2D(Smash->GetActorLocation(), GetActorLocation()) < 450.f * FMath::Max(1.f, GetActorScale3D().X * 0.8f))
			{
				NextAttackTime = Now + 1.2f;
				const float StructureDamage = Damage * (Type == EDHZombieType::Brute ? 3.f : IsBoss() ? 6.f : 1.f);
				UGameplayStatics::ApplyDamage(Smash, StructureDamage, GetController(), this, UDamageType::StaticClass());
				MulticastAttackFX();
				if (Type == EDHZombieType::Bloater && !bFuseLit)
				{
					bFuseLit = true; // bloaters blow walls open
					FuseTime = Now + 0.9f;
				}
			}
		}
	}
}

bool ADHZombie::IsBlocked(const FVector& Dir, AActor*& OutBlocker) const
{
	OutBlocker = nullptr;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHZombieProbe), false, this);
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 10.f);
	const FVector End = Start + Dir * 140.f * FMath::Max(1.f, GetActorScale3D().X * 0.7f);
	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(28.f), Params))
	{
		AActor* A = Hit.GetActor();
		if (A && (A->IsA<APawn>()))
		{
			return false; // other bodies are handled by separation
		}
		OutBlocker = A;
		return true;
	}
	return false;
}

bool ADHZombie::CanSee(const AActor* Other) const
{
	if (!Other)
	{
		return false;
	}
	FCollisionObjectQueryParams Walls(ECC_WorldStatic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHZombieSight), false, this);
	return !GetWorld()->LineTraceTestByObjectType(GetActorLocation() + FVector(0.f, 0.f, 60.f), Other->GetActorLocation() + FVector(0.f, 0.f, 40.f), Walls, Params);
}

void ADHZombie::Think()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector MyLoc = GetActorLocation();

	// Find closest living survivor
	ADHCharacter* Best = nullptr;
	float BestDist = 1e9f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		if (!bHorde)
		{
			// roaming infected notice you when they see you, or hear you right next to them;
			// crouching makes you harder to notice
			const float Sense = It->bIsCrouched ? 0.55f : 1.f;
			if (D > 2200.f * Sense || (D > 900.f * Sense && !CanSee(*It)))
			{
				continue;
			}
		}
		if (D < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	// once on your trail they keep following for a while, even around a corner
	if (!Best && !bHorde && Target.IsValid() && !Target->bDead)
	{
		const float D = FVector::Dist(MyLoc, Target->GetActorLocation());
		if (D < 3500.f)
		{
			Best = Target.Get();
			BestDist = D;
		}
	}
	if (Best || !Target.IsValid() || Target->bDead)
	{
		Target = Best;
	}

	// Think less often when far away from everyone (keeps 200+ zombies cheap)
	NextThinkTime = Now + (BestDist > 6000.f ? 0.8f : 0.2f) + FMath::FRandRange(0.f, 0.1f);

	FVector Desired = FVector::ZeroVector;
	if (Best)
	{
		Desired = (Best->GetActorLocation() - MyLoc).GetSafeNormal2D();
		bHasNoise = false;
		ThinkSpecial(Now, BestDist, BestDist < 3000.f && CanSee(Best), Desired);
	}
	else if (bHasNoise)
	{
		Desired = (NoiseLocation - MyLoc).GetSafeNormal2D();
		if (FVector::Dist2D(NoiseLocation, MyLoc) < 300.f) bHasNoise = false;
	}
	else
	{
		if (FMath::FRand() < 0.05f)
		{
			WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
		}
		Desired = WanderDir;
	}

	// Separation from the pack
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		FVector Push = FVector::ZeroVector;
		const float Space = 140.f * FMath::Max(1.f, GetActorScale3D().X);
		Director->ForEachNearbyZombie(MyLoc, Space, [&](ADHZombie* Other)
		{
			if (Other != this)
			{
				const FVector Away = (MyLoc - Other->GetActorLocation());
				const float D = FMath::Max(Away.Size2D(), 1.f);
				Push += Away.GetSafeNormal2D() * (1.f - D / Space);
			}
		});
		Desired = (Desired + Push * (IsBoss() ? 0.1f : 0.8f)).GetSafeNormal2D();
	}

	// Obstacles: smash player barricades, steer around buildings
	SmashTarget = nullptr;
	if (Now < AvoidUntil)
	{
		Desired = AvoidDir;
	}
	AActor* Blocker = nullptr;
	if (!Desired.IsNearlyZero() && IsBlocked(Desired, Blocker))
	{
		if (Blocker && Blocker->IsA<ADHBuildable>())
		{
			SmashTarget = Blocker;
			Desired *= 0.15f; // lean on the wall
			ChargeUntil = 0.f;
		}
		else
		{
			const FVector Left = Desired.RotateAngleAxis(-70.f, FVector::UpVector);
			const FVector Right = Desired.RotateAngleAxis(70.f, FVector::UpVector);
			AActor* Dummy = nullptr;
			const bool bLeftFree = !IsBlocked(Left, Dummy);
			const bool bRightFree = !IsBlocked(Right, Dummy);
			if (bLeftFree || bRightFree)
			{
				AvoidDir = (bLeftFree && (!bRightFree || FMath::RandBool())) ? Left : Right;
			}
			else
			{
				AvoidDir = -Desired;
			}
			AvoidUntil = Now + 0.8f;
			Desired = AvoidDir;
			ChargeUntil = 0.f; // a charge stops at walls
			if (GetCharacterMovement()->IsMovingOnGround() && FMath::FRand() < 0.15f)
			{
				Jump(); // climb small obstacles / cars
			}
		}
	}
	MoveDir = Desired;

	// stuck detection
	if (FVector::DistSquared2D(LastPos, MyLoc) < FMath::Square(15.f) && !MoveDir.IsNearlyZero() && !SmashTarget.IsValid() && Now >= HoldUntil)
	{
		StuckTime += 0.2f;
		if (StuckTime > 1.5f)
		{
			Jump();
			AvoidDir = MoveDir.RotateAngleAxis(FMath::RandBool() ? 90.f : -90.f, FVector::UpVector);
			AvoidUntil = Now + 1.f;
			StuckTime = 0.f;
		}
	}
	else
	{
		StuckTime = 0.f;
	}
	LastPos = MyLoc;
}

void ADHZombie::ThinkSpecial(float Now, float Dist, bool bSees, FVector& Desired)
{
	ADHCharacter* T = Target.Get();
	if (!T)
	{
		return;
	}
	const FVector ToTarget = (T->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	switch (Type)
	{
	case EDHZombieType::Spitter:
	{
		// keep 8-16 m away and lob acid
		if (Dist < 700.f)
		{
			Desired = -ToTarget + ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * 0.4f;
		}
		else if (Dist < 1700.f && bSees)
		{
			Desired = ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * 0.3f; // shuffle sideways
		}
		if (bSees && Dist < 2200.f && Now >= NextSpecialTime)
		{
			NextSpecialTime = Now + FMath::FRandRange(2.4f, 3.4f);
			HoldUntil = Now + 0.6f;
			const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 70.f * GetActorScale3D().Z) + ToTarget * 40.f;
			// aim where the target will be, roughly
			const FVector Lead = T->GetVelocity() * FMath::Clamp(Dist / 1500.f, 0.f, 1.2f) * 0.6f;
			const FVector Aim = T->GetActorLocation() + Lead - FVector(0.f, 0.f, 40.f);
			FVector Velocity;
			if (!UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, Velocity, Start, Aim, GetWorld()->GetGravityZ(), 0.35f))
			{
				Velocity = (Aim - Start).GetSafeNormal() * 1500.f + FVector(0.f, 0.f, 400.f);
			}
			ADHProjectile::Launch(GetWorld(), EDHProjectile::Acid, Start, Velocity, this, GetController());
			SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
			MulticastAttackFX();
		}
		break;
	}
	case EDHZombieType::Screamer:
	{
		if (bSees && Dist < 2600.f && Now >= NextSpecialTime)
		{
			NextSpecialTime = Now + 11.f;
			HoldUntil = Now + 1.4f;
			SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
			MulticastScream();
			if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
			{
				Director->ReportNoise(GetActorLocation(), 4500.f);
				Director->ForEachNearbyZombie(GetActorLocation(), 2000.f, [this](ADHZombie* Z) { if (Z != this) Z->Enrage(8.f); });
			}
		}
		if (Dist < 900.f)
		{
			Desired = -ToTarget; // runs from you, makes you chase it
		}
		break;
	}
	case EDHZombieType::Leaper:
	{
		// zig-zags in, then jumps at you from a few meters away
		if (Dist > 900.f && Dist < 2500.f)
		{
			const float Side = FMath::Sin(Now * 2.2f + AnimTime) * 0.6f;
			Desired = (ToTarget + ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * Side).GetSafeNormal2D();
		}
		if (bSees && Dist > 320.f && Dist < 1000.f && Now >= NextSpecialTime && Now >= LeapUntil && GetCharacterMovement()->IsMovingOnGround())
		{
			NextSpecialTime = Now + FMath::FRandRange(3.f, 4.5f);
			HoldUntil = Now + 0.35f; // crouch before the jump
			SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
			MulticastAttackFX();
			TWeakObjectPtr<ADHZombie> WeakThis = this;
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis]()
			{
				ADHZombie* Z = WeakThis.Get();
				ADHCharacter* Prey = Z ? Z->Target.Get() : nullptr;
				if (Z && !Z->bDead && Prey && !Prey->bDead)
				{
					const FVector To = Prey->GetActorLocation() - Z->GetActorLocation();
					Z->Leap(To.GetSafeNormal2D(), To.Size2D());
				}
			}), 0.35f, false);
		}
		break;
	}
	case EDHZombieType::Matriarch:
	{
		// keeps 9-16 m away, lobs acid volleys, calls runners, shoves you off when you get close
		if (Dist < 900.f)
		{
			Desired = (-ToTarget + ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * 0.5f).GetSafeNormal2D();
		}
		else if (Dist < 1600.f && bSees)
		{
			Desired = ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * 0.4f;
		}
		if (Dist < 450.f && Now >= NextSpecialTime)
		{
			NextSpecialTime = Now + 5.f;
			HoldUntil = Now + 0.6f;
			MulticastAttackFX();
			ADHExplosion::Explode(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 80.f * GetActorScale3D().Z), 550.f, Damage * 0.6f, GetController(), this, EDHBlast::Bile, 2.f, false);
			break;
		}
		if (Now >= NextSummonTime && Dist < 3500.f)
		{
			NextSummonTime = Now + 15.f;
			HoldUntil = Now + 1.2f;
			MulticastScream();
			if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
			{
				for (int32 i = 0; i < 5; ++i)
				{
					const float Angle = i * (2.f * PI / 5.f);
					const FVector Spot = GetActorLocation() + FVector(FMath::Cos(Angle) * 350.f, FMath::Sin(Angle) * 350.f, 20.f);
					if (ADHZombie* Child = Director->SpawnZombie(Spot, true, i == 0 ? EDHZombieType::Leaper : EDHZombieType::Runner))
					{
						Child->Target = T;
						Child->Enrage(10.f);
					}
				}
			}
			break;
		}
		if (bSees && Dist < 2600.f && Now >= NextSpecialTime)
		{
			NextSpecialTime = Now + FMath::FRandRange(2.6f, 3.4f);
			HoldUntil = Now + 0.7f;
			SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
			const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 70.f * GetActorScale3D().Z) + ToTarget * 60.f;
			for (int32 i = -1; i <= 1; ++i)
			{
				// a fan of three globs around where you are going
				const FVector Lead = T->GetVelocity() * FMath::Clamp(Dist / 1500.f, 0.f, 1.2f) * 0.6f;
				const FVector Aim = T->GetActorLocation() + Lead - FVector(0.f, 0.f, 40.f) + ToTarget.RotateAngleAxis(90.f, FVector::UpVector) * (i * 260.f);
				FVector Velocity;
				if (!UGameplayStatics::SuggestProjectileVelocity_CustomArc(this, Velocity, Start, Aim, GetWorld()->GetGravityZ(), 0.4f))
				{
					Velocity = (Aim - Start).GetSafeNormal() * 1500.f + FVector(0.f, 0.f, 450.f);
				}
				ADHProjectile::Launch(GetWorld(), EDHProjectile::Acid, Start, Velocity, this, GetController());
			}
			MulticastAttackFX();
		}
		break;
	}
	case EDHZombieType::Boss:
	{
		if (Now < NextSpecialTime || Now < ChargeUntil)
		{
			break;
		}
		if (Dist < 520.f)
		{
			// ground slam: knocks everyone around, wrecks walls
			NextSpecialTime = Now + 6.f;
			HoldUntil = Now + 0.8f;
			MulticastAttackFX();
			TWeakObjectPtr<ADHZombie> WeakThis = this;
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis]()
			{
				if (ADHZombie* Z = WeakThis.Get())
				{
					if (!Z->bDead)
					{
						ADHExplosion::Explode(Z->GetWorld(), Z->GetActorLocation() - FVector(0.f, 0.f, 80.f * Z->GetActorScale3D().Z), 650.f, Z->Damage * 0.7f, Z->GetController(), Z, EDHBlast::Slam, 3.f, false);
					}
				}
			}), 0.55f, false);
		}
		else if (Dist > 900.f && Dist < 2600.f && bSees)
		{
			// charge
			NextSpecialTime = Now + 9.f;
			ChargeUntil = Now + 1.8f;
			ChargeDir = ToTarget;
			bChargeHit = false;
			MulticastScream();
		}
		break;
	}
	default:
		break;
	}
}

void ADHZombie::Leap(const FVector& ToTarget, float Dist)
{
	// flat, fast jump that reaches about where the target stands
	const float Flight = 0.55f;
	const FVector Velocity = ToTarget * FMath::Clamp(Dist / Flight, 600.f, 1700.f) + FVector(0.f, 0.f, 380.f);
	LaunchCharacter(Velocity, true, true);
	LeapUntil = GetWorld()->GetTimeSeconds() + 0.9f;
	bLeapHit = false;
}

void ADHZombie::Enrage(float Seconds)
{
	EnragedUntil = FMath::Max(EnragedUntil, GetWorld()->GetTimeSeconds() + Seconds);
	if (!Target.IsValid())
	{
		NextThinkTime = 0.f;
	}
}

void ADHZombie::MulticastAttackFX_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (bHasCustomMesh)
	{
		if (UAnimMontage* Montage = DHAssets::Load(Art->ZombieAttackMontage))
		{
			PlayAnimMontage(Montage, IsBoss() ? 0.7f : 1.f);
		}
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ZombieAttackSound), GetActorLocation(), IsBoss() ? 4000.f : 2000.f);
}

void ADHZombie::MulticastScream_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (bHasCustomMesh)
	{
		if (UAnimMontage* Montage = DHAssets::Load(Art->ZombieAttackMontage))
		{
			PlayAnimMontage(Montage, 0.5f);
		}
	}
	// a long, loud growl that carries far
	const TArray<TSoftObjectPtr<USoundBase>>& Growls = Art->ZombieGrowls;
	if (Growls.Num() > 0)
	{
		if (USoundBase* Sound = DHAssets::Load(Growls[FMath::RandRange(0, Growls.Num() - 1)]))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), 1.f, IsBoss() ? 0.55f : 1.6f);
		}
	}
	// the local player sees a warning
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->GetPawn() && FVector::Dist(PC->GetPawn()->GetActorLocation(), GetActorLocation()) < 4000.f)
		{
			if (ADHCharacter* Char = Cast<ADHCharacter>(PC->GetPawn()))
			{
				Char->AddCameraShake(IsBoss() ? 0.5f : 0.2f);
			}
		}
	}
}

void ADHZombie::HearNoise(const FVector& Location)
{
	if (!Target.IsValid())
	{
		NoiseLocation = Location;
		bHasNoise = true;
		NextThinkTime = 0.f;
	}
}

float ADHZombie::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority())
	{
		return 0.f;
	}
	// headshot? (point damage knows the hit component)
	bool bHead = false;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		bHead = Point.HitInfo.GetComponent() && Point.HitInfo.GetComponent()->ComponentHasTag(TEXT("Head"));
	}
	const bool bBlast = DamageEvent.DamageTypeClass == UDHBlastDamage::StaticClass() || Cast<ADHExplosion>(DamageCauser) != nullptr || Cast<ADHProjectile>(DamageCauser) != nullptr;
	if (Type == EDHZombieType::Armored && !bHead && !bBlast)
	{
		DamageAmount *= 0.3f; // riot gear
	}
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health -= Applied;
	bLastHitHead = bHead;
	bLastHitMelee = DamageEvent.DamageTypeClass == UDHMeleeDamage::StaticClass();
	bLastHitBlast = bBlast;
	LastHitWeapon = EDHWeaponId::None;
	if (!bLastHitMelee && !bBlast)
	{
		if (const ADHCharacter* Shooter = Cast<ADHCharacter>(DamageCauser))
		{
			LastHitWeapon = Shooter->GetActiveWeaponId();
		}
	}

	// heavy hits make the small ones stumble
	if (Applied >= 20.f && Type != EDHZombieType::Brute && !IsBoss())
	{
		StaggerUntil = GetWorld()->GetTimeSeconds() + 0.25f;
	}
	// getting shot makes them come for you
	if (EventInstigator)
	{
		if (ADHCharacter* Shooter = Cast<ADHCharacter>(EventInstigator->GetPawn()))
		{
			Target = Shooter;
		}
	}
	if (Health <= 0.f)
	{
		Die(EventInstigator);
	}
	return Applied;
}

void ADHZombie::BlowUp(AController* Credit)
{
	if (bExploded)
	{
		return;
	}
	bExploded = true;
	ADHExplosion::Explode(GetWorld(), GetActorLocation(), 430.f, Damage, Credit, this, EDHBlast::Bile, 1.5f, true);
	if (!bDead)
	{
		Die(nullptr);
	}
}

void ADHZombie::DropLoot(AController* Killer)
{
	const ADHPlayerState* PS = Killer ? Killer->GetPlayerState<ADHPlayerState>() : nullptr;
	if (!PS)
	{
		return;
	}
	const FVector At = GetActorLocation();
	if (IsBoss())
	{
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Ammo, At + FVector(80.f, 0.f, 0.f));
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Ammo, At + FVector(-80.f, 0.f, 0.f));
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Health, At + FVector(0.f, 80.f, 0.f), 50);
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Grenade, At + FVector(0.f, -80.f, 0.f));
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Grenade, At + FVector(60.f, 60.f, 0.f));
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Armor, At + FVector(-60.f, -60.f, 0.f), 100);
		return;
	}
	float Chance = 0.12f;
	if (Type == EDHZombieType::Brute || Type == EDHZombieType::Armored || Type == EDHZombieType::Screamer) Chance = 0.4f;
	if (Type == EDHZombieType::Spitter || Type == EDHZombieType::Bloater) Chance = 0.25f;
	Chance *= 1.f + 0.5f * PS->GetPerk(EDHPerk::Scavenger);
	if (Type == EDHZombieType::Armored && FMath::FRand() < 0.5f)
	{
		ADHPickup::Spawn(GetWorld(), EDHPickupKind::Armor, At + FVector(40.f, 0.f, 0.f), 25);
	}
	if (FMath::FRand() >= Chance)
	{
		return;
	}
	const float R = FMath::FRand();
	const EDHPickupKind Kind = R < 0.45f ? EDHPickupKind::Ammo : R < 0.75f ? EDHPickupKind::Cash : R < 0.93f ? EDHPickupKind::Health : EDHPickupKind::Grenade;
	ADHPickup::Spawn(GetWorld(), Kind, At, Kind == EDHPickupKind::Cash ? FMath::RandRange(20, 50) : 0);
}

void ADHZombie::Die(AController* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	MoveDir = FVector::ZeroVector;

	if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
	{
		GM->OnZombieKilled(Killer, Type, bLastHitHead, bLastHitMelee, bLastHitBlast, LastHitWeapon, bHorde);
	}
	// small chance to drop building scrap directly into the killer's pockets
	if (Killer)
	{
		if (ADHCharacter* KC = Cast<ADHCharacter>(Killer->GetPawn()))
		{
			if (FMath::FRand() < 0.2f)
			{
				KC->Inventory->Add(EDHItem::Scrap, 1);
			}
		}
		DropLoot(Killer);
	}
	if (IsBoss())
	{
		if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
		{
			GS->bBossAlive = false;
			GS->BossHealth = 0.f;
		}
	}
	// a shot bloater still bursts - a moment later, so chains ripple through the horde
	if (Type == EDHZombieType::Bloater && !bExploded)
	{
		TWeakObjectPtr<ADHZombie> WeakThis = this;
		TWeakObjectPtr<AController> WeakKiller = Killer;
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [WeakThis, WeakKiller]()
		{
			if (ADHZombie* Z = WeakThis.Get())
			{
				Z->BlowUp(WeakKiller.Get());
			}
		}), 0.15f, false);
	}
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->UnregisterZombie(this);
	}
	OnRep_Dead();
	SetLifeSpan(6.f);
	if (AController* C = GetController())
	{
		C->UnPossess();
		C->Destroy();
	}
}

void ADHZombie::Burn()
{
	if (!bDead)
	{
		bExploded = true; // bloaters just burn at dawn
		Die(nullptr);
	}
}

void ADHZombie::OnRep_Dead()
{
	if (!bDead)
	{
		return;
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow->SetIntensity(0.f);
	if (Type == EDHZombieType::Bloater)
	{
		Extra->SetVisibility(false); // burst
	}
	if (bHasCustomMesh && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
		Extra->SetVisibility(false);
		return;
	}
	// topple over
	BodyMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -72.f), FRotator(90.f, 0.f, 0.f));
	HeadMesh->SetRelativeLocation(FVector(90.f, 0.f, -72.f));
	ArmL->SetRelativeLocation(FVector(40.f, -30.f, -80.f));
	ArmR->SetRelativeLocation(FVector(40.f, 30.f, -80.f));
	Extra->SetVisibility(false);
}
