#include "DHZombie.h"

#include "DHBuildable.h"
#include "DHCharacter.h"
#include "DHDamageTypes.h"
#include "DHFire.h"
#include "DHExplosion.h"
#include "DHGameMode.h"
#include "DHGib.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHNPC.h"
#include "DHInventoryComponent.h"
#include "DHPickup.h"
#include "DHPlayerState.h"
#include "DHProjectile.h"
#include "DHSurvivalComponent.h"
#include "DHThrowables.h"
#include "DHAssetSettings.h"
#include "DHArena.h"
#include "DHEffects.h"

#include "Animation/AnimMontage.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "PhysicsEngine/PhysicsAsset.h"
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

namespace
{
	/** Keeps a horde from turning into a wall of noise: at most Max sounds started within the last Window seconds. */
	struct FDHSoundBudget
	{
		TArray<float> Recent;
		bool Take(float Now, int32 Max, float Window)
		{
			Recent.RemoveAll([Now, Window](float T) { return T > Now || Now - T > Window; }); // (T > Now: a new world)
			if (Recent.Num() >= Max)
			{
				return false;
			}
			Recent.Add(Now);
			return true;
		}
	};
	FDHSoundBudget GVoices;
	FDHSoundBudget GSteps;

	// gore zombie: where each EDHLimb starts, where its piece ends, how thick it is (model units)
	struct FDHLimbInfo { const TCHAR* Bone; const TCHAR* Tip; float Radius; };
	const FDHLimbInfo GLimbs[(int32)EDHLimb::Num] =
	{
		{ TEXT("head"),       nullptr,             12.f },
		{ TEXT("upperarm_l"), TEXT("middle_02_l"), 9.f },
		{ TEXT("lowerarm_l"), TEXT("middle_02_l"), 8.f },
		{ TEXT("hand_l"),     TEXT("middle_02_l"), 6.f },
		{ TEXT("upperarm_r"), TEXT("middle_02_r"), 9.f },
		{ TEXT("lowerarm_r"), TEXT("middle_02_r"), 8.f },
		{ TEXT("hand_r"),     TEXT("middle_02_r"), 6.f },
		{ TEXT("thigh_l"),    TEXT("ball_l"),      12.f },
		{ TEXT("calf_l"),     TEXT("ball_l"),      9.f },
		{ TEXT("foot_l"),     TEXT("ball_l"),      7.f },
		{ TEXT("thigh_r"),    TEXT("ball_r"),      12.f },
		{ TEXT("calf_r"),     TEXT("ball_r"),      9.f },
		{ TEXT("foot_r"),     TEXT("ball_r"),      7.f },
	};

	uint16 LimbBit(int32 Limb) { return (uint16)(1 << Limb); }

	/** The limb and every part below it: upper arm -> forearm -> hand, thigh -> shin -> foot. */
	uint16 LimbAndBelow(int32 Limb)
	{
		if (Limb <= 0)
		{
			return LimbBit(0);
		}
		const int32 Last = ((Limb - 1) / 3) * 3 + 3;
		uint16 Bits = 0;
		for (int32 i = Limb; i <= Last; ++i)
		{
			Bits |= LimbBit(i);
		}
		return Bits;
	}

	/** Cut bits whose parent part is still on (the top of each cut). */
	bool IsTopOfCut(uint16 Bits, int32 Limb)
	{
		return Limb == 0 || (Limb - 1) % 3 == 0 || (Bits & LimbBit(Limb - 1)) == 0;
	}

	/** Bone's component space transform in the reference pose. */
	FTransform RefPose(const FReferenceSkeleton& Ref, int32 Index)
	{
		FTransform T = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			T = T * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		return T;
	}
}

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
	// far away ones animate at a lower rate
	GetMesh()->bEnableUpdateRateOptimizations = true;
}

void ADHZombie::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHZombie, Type);
	DOREPLIFETIME(ADHZombie, Severed);
	DOREPLIFETIME(ADHZombie, SeverPush);
	DOREPLIFETIME(ADHZombie, bDead);
	DOREPLIFETIME(ADHZombie, MeshIndex);
	DOREPLIFETIME(ADHZombie, bFuseLit);
	DOREPLIFETIME(ADHZombie, bOnFire);
}

void ADHZombie::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyVisuals();
}

void ADHZombie::EndPlay(const EEndPlayReason::Type Reason)
{
	if (IsBoss() && HasAuthority())
	{
		// a second boss still alive raises it again on its next tick
		if (ADHGameState* GS = GetWorld() ? GetWorld()->GetGameState<ADHGameState>() : nullptr)
		{
			GS->bBossAlive = false;
		}
	}
	Super::EndPlay(Reason);
}

void ADHZombie::BeginPlay()
{
	Super::BeginPlay();
	NextThinkTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.f, 0.3f);
	NextSpecialTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(2.f, 5.f);
	NextSummonTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(7.f, 10.f); // the matriarch shows herself before calling help
	WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
	AnimTime = FMath::FRandRange(0.f, 10.f);
	ADHArenaBreach::LetThrough(this);   // Last Stand: the holes in the wall are open to the infected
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
	// the gore zombie reads its skin, clothes and shirt from the bits of MeshIndex
	const int32 NumMeshes = UDHAssetSettings::Get()->GoreZombieMesh.IsNull() ? UDHAssetSettings::Get()->ZombieMeshes.Num() : 256;
	MeshIndex = NumMeshes > 0 ? FMath::RandRange(0, NumMeshes - 1) : -1;
	// some are dead survivors instead of Big Zombies (seeded: every machine dresses them alike)
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (const float* SlimChance = Art->InfectedChance.Find(InType))
	{
		float Chance = *SlimChance;
#if !UE_BUILD_SHIPPING
		FParse::Value(FCommandLine::Get(), TEXT("DHSlim="), Chance); // tests: 1 = every one that can be, 0 = none
#endif
		if ((!Art->Infected.Mesh.IsNull() || Art->InfectedBodies.Num() > 0) && FMath::FRand() < Chance)
		{
			MeshIndex = SlimIndexBase + FMath::RandRange(0, 0xFFFF);
		}
	}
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
	const FDHDifficultyDef& Difficulty = ADHGameState::DifficultyOf(this);
	Health *= Difficulty.Health;
	Damage *= Difficulty.Damage;
	MaxHealth = Health;
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	ApplyVisuals();
}

void ADHZombie::SetMoveSpeed(float Speed)
{
	MoveSpeed = Speed;
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

void ADHZombie::ScaleStats(float HealthFactor, float DamageFactor)
{
	Health *= HealthFactor;
	MaxHealth *= HealthFactor;
	Damage *= DamageFactor;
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
	if (IsSlim() && ApplySlimVisuals())
	{
		bGore = false;
		bHasCustomMesh = true;
		Extra->SetVisibility(false); // armour is worn as gear
		if (!BodyMesh->GetStaticMesh())
		{
			BodyMesh->SetStaticMesh(DHAssets::Mesh(EDHShape::Cylinder));
		}
		if (!HeadMesh->GetStaticMesh())
		{
			HeadMesh->SetStaticMesh(DHAssets::Mesh(EDHShape::Sphere));
		}
		// a slimmer body than the Big Zombie's
		BodyMesh->SetRelativeScale3D(FVector(0.5f, 0.5f, 1.45f));
		BodyMesh->SetHiddenInGame(true);
		HeadMesh->SetHiddenInGame(true);
		ArmL->SetHiddenInGame(true);
		ArmR->SetHiddenInGame(true);
		return;
	}
	ApplyGoreVisuals();
	USkeletalMesh* Model = (!bGore && Art->ZombieMeshes.IsValidIndex(MeshIndex)) ? DHAssets::Load(Art->ZombieMeshes[MeshIndex]) : nullptr;
	bHasCustomMesh = bGore || Model != nullptr;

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

	// the invisible hitboxes need their shapes with every model: the gore and custom models return before the
	// placeholder setup below, and without a mesh a hitbox lets every bullet through
	if (!BodyMesh->GetStaticMesh())
	{
		BodyMesh->SetStaticMesh(DHAssets::Mesh(EDHShape::Cylinder));
	}
	if (!HeadMesh->GetStaticMesh())
	{
		HeadMesh->SetStaticMesh(DHAssets::Mesh(EDHShape::Sphere));
	}
	if (bGore)
	{
		BodyMesh->SetHiddenInGame(true);
		HeadMesh->SetHiddenInGame(true);
		ArmL->SetHiddenInGame(true);
		ArmR->SetHiddenInGame(true);
		return;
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
	if (Now < BlindUntil)   Speed *= 0.3f;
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
	if (bOnFire && HasAuthority())
	{
		TickFire(DeltaSeconds);
		if (bDead)
		{
			return;
		}
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		TickSounds(Now, DeltaSeconds);
	}

	// bloater: belly pulses, fast when the fuse is lit
	if (Type == EDHZombieType::Bloater && GetNetMode() != NM_DedicatedServer)
	{
		const float Rate = bFuseLit ? 22.f : 3.f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * Rate);
		Glow->SetIntensity((bFuseLit ? 9000.f : 1500.f) * (0.4f + 0.6f * Pulse));
		Extra->SetRelativeScale3D(FVector(0.62f) * (1.f + (bFuseLit ? 0.12f : 0.04f) * Pulse));
	}

	// the gore zombie's run cycle is made for one speed and size: faster and bigger infected play it faster or slower
	if (bGore && GetNetMode() != NM_DedicatedServer)
	{
		const float Top = FMath::Max(UDHAssetSettings::Get()->GoreZombieAnimSpeed, 50.f);
		const float Size = FMath::Max(GetMesh()->GetComponentScale().X, 0.1f);
		const float Speed = GetVelocity().Size2D();
		GetMesh()->GlobalAnimRateScale = FMath::Clamp((Speed > Top ? Speed / Top : 1.f) / Size, 0.4f, 2.4f);
	}

	// slim infected: walk, run and sprint follow the speed
	if (IsSlim() && GetNetMode() != NM_DedicatedServer)
	{
		if (UDHNPCAnimInstance* Anim = SlimAnim())
		{
			const FVector Vel = GetVelocity();
			Anim->Speed = Vel.Size2D() / FMath::Max(GetActorScale3D().X, 0.1f);
			Anim->Direction = Vel.Size2D() > 10.f ? FRotator::NormalizeAxis(Vel.Rotation().Yaw - GetActorRotation().Yaw) : 0.f;
		}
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
	GetCharacterMovement()->MaxWalkSpeed = (bHasNoise || Target.IsValid() || Prey.IsValid() || Now < ChargeUntil) ? CurrentSpeed() : FMath::Min(CurrentSpeed(), 140.f);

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

	// Attack: players first, then whatever barricade is in our way (not while flashed)
	if (Now >= NextAttackTime && Now >= HoldUntil && Now >= BlindUntil)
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
		if (ADHNPC* Victim = Prey.Get())
		{
			const FVector Delta = Victim->GetActorLocation() - GetActorLocation();
			if (!Victim->bDead && Delta.Size2D() < 170.f * GetActorScale3D().X && FMath::Abs(Delta.Z) < 160.f && Type != EDHZombieType::Bloater)
			{
				NextAttackTime = Now + 1.3f;
				UGameplayStatics::ApplyDamage(Victim, Damage, GetController(), this, UDamageType::StaticClass());
				MulticastAttackFX();
				return;
			}
		}
		if (AActor* Smash = SmashTarget.Get())
		{
			if (FVector::Dist2D(Smash->GetActorLocation(), GetActorLocation()) < 450.f * FMath::Max(1.f, GetActorScale3D().X * 0.8f))
			{
				NextAttackTime = Now + 1.2f;
				float StructureDamage = Damage * (Type == EDHZombieType::Brute ? 3.f : IsBoss() ? 6.f : 1.f);
				const ADHGameState* SiegeGS = GetWorld()->GetGameState<ADHGameState>();
				if (SiegeGS && SiegeGS->NightEvent == EDHNightEvent::Siege && SiegeGS->Phase == EDHPhase::Horde && IsHorde())
				{
					StructureDamage *= 1.5f;
				}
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
	// what it walks through anyway (the survivors-only blockers of Last Stand's breaches) is no obstacle
	for (const UPrimitiveComponent* Ignored : GetCapsuleComponent()->GetMoveIgnoreComponents())
	{
		Params.AddIgnoredComponent(Ignored);
	}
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

	if (Now < BlindUntil)
	{
		// flashed: reels about and sees no one
		Target = nullptr;
		SmashTarget = nullptr;
		bHasNoise = false;
		if (FMath::FRand() < 0.4f || WanderDir.IsNearlyZero())
		{
			WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
		}
		MoveDir = WanderDir;
		NextThinkTime = Now + 0.4f;
		return;
	}

	// Find closest living survivor
	ADHCharacter* Best = nullptr;
	float BestDist = 1e9f;
	bool bSmoked = false;
	FVector SmokeAt = FVector::ZeroVector;
	// the nearest survivor, noticed or not: a roamer with nothing to do drifts that way
	const ADHCharacter* Nearest = nullptr;
	float NearestDist = 1e9f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		if (D < NearestDist)
		{
			NearestDist = D;
			Nearest = *It;
		}
		// nobody sees through smoke, not even the horde (right next to you they still find you)
		if (D > 250.f && ADHSmokeCloud::BlocksSight(GetWorld(), MyLoc + FVector(0.f, 0.f, 60.f), It->GetActorLocation() + FVector(0.f, 0.f, 40.f), &SmokeAt))
		{
			bSmoked = true;
			continue;
		}
		if (!bHorde)
		{
			// roaming infected notice you when they see you, or hear you right next to them;
			// crouching makes you harder to notice
			const ADHGameState* WeatherGS = GetWorld()->GetGameState<ADHGameState>();
			const float Sense = (It->bIsCrouched ? 0.55f : 1.f) * (WeatherGS ? WeatherGS->SenseFactor() : 1.f);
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
	if (!Best && !bHorde && !bSmoked && Target.IsValid() && !Target->bDead)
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
	if (!Best && bSmoked)
	{
		// lost you in the smoke: wander into the cloud where you were last seen
		Target = nullptr;
		bHasNoise = true;
		NoiseLocation = SmokeAt + FVector(FMath::FRandRange(-250.f, 250.f), FMath::FRandRange(-250.f, 250.f), 0.f);
	}

	// nobody to hunt: wildlife and bandits nearby will do (seen, or right next to us)
	Prey = nullptr;
	if (!Best && !bHorde)
	{
		float PreyDist = 1600.f;
		for (TActorIterator<ADHNPC> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(MyLoc, It->GetActorLocation());
			if (!It->bDead && D < PreyDist && (D < 600.f || CanSee(*It)))
			{
				PreyDist = D;
				Prey = *It;
			}
		}
	}

	// Think less often when far away from everyone (keeps 200+ zombies cheap)
	NextThinkTime = Now + (BestDist > 6000.f ? 0.8f : 0.2f) + FMath::FRandRange(0.f, 0.1f);

	FVector Desired = FVector::ZeroVector;
	if (Best)
	{
		// Last Stand: in through a breach and the open gates, not straight at the wall
		FVector Goal = Best->GetActorLocation();
		if (ADHHordeDirector* Arena = ADHHordeDirector::Get(this); Arena && Arena->IsArena())
		{
			Goal = Arena->ArenaWaypoint(MyLoc, Goal, ArenaBreach);
		}
		// a campaign: along the route's streets (the side streets are walled off)
		else if (Arena && Arena->IsCampaign())
		{
			Goal = Arena->CampaignWaypoint(MyLoc, Goal);
		}
		Desired = (Goal - MyLoc).GetSafeNormal2D();
		bHasNoise = false;
		ThinkSpecial(Now, BestDist, BestDist < 3000.f && CanSee(Best), Desired);
	}
	else if (const ADHNPC* Victim = Prey.Get())
	{
		Desired = (Victim->GetActorLocation() - MyLoc).GetSafeNormal2D();
		bHasNoise = false;
	}
	else if (bHasNoise)
	{
		Desired = (NoiseLocation - MyLoc).GetSafeNormal2D();
		if (FVector::Dist2D(NoiseLocation, MyLoc) < 300.f) bHasNoise = false;
	}
	else
	{
		// roamers spawn 30-60 m out and only notice you from 22 m: left to chance most never
		// cross your path, so beyond 25 m half their turns lean your way, never straight at you
		const bool bDrift = Nearest && !bGuard && NearestDist > 2500.f;
		if (FMath::FRand() < (bDrift ? 0.1f : 0.05f))
		{
			WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
			if (bDrift && FMath::RandBool())
			{
				WanderDir = (Nearest->GetActorLocation() - MyLoc).GetSafeNormal2D().RotateAngleAxis(FMath::FRandRange(-60.f, 60.f), FVector::UpVector);
			}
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
		if (Blocker && (Blocker->IsA<ADHBuildable>() || Blocker->ActorHasTag(TEXT("DHSmash"))))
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
	if (IsSlim())
	{
		if (UDHNPCAnimInstance* Anim = SlimAnim())
		{
			const TArray<TSoftObjectPtr<UAnimSequence>>& Swings = Art->InfectedAttacks;
			UAnimSequence* Swing = Swings.Num() > 0 ? DHAssets::Load(Swings[FMath::RandRange(0, Swings.Num() - 1)]) : DHAssets::Load(Art->Infected.Attack);
			Anim->PlayAction(Swing, 1.15f, 0.08f, 0.25f);
		}
	}
	else if (bHasCustomMesh)
	{
		if (UAnimMontage* Montage = DHAssets::Load(bGore ? Art->GoreZombieAttackMontage : Art->ZombieAttackMontage))
		{
			PlayAnimMontage(Montage, IsBoss() ? 0.7f : 1.f);
		}
	}
	// the snarl (the Spitter retches up its acid), the swoosh under it
	PlayVoice(Type == EDHZombieType::Spitter && Art->SpitterSounds.Num() > 0 ? Art->SpitterSounds : Art->ZombieAttackVoices, IsBoss() ? 4000.f : 2200.f, 1.f, 12);
	NextGrowlTime = FMath::Max(NextGrowlTime, GetWorld()->GetTimeSeconds() + 1.5f);
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ZombieAttackSound), GetActorLocation(), IsBoss() ? 4000.f : 2000.f, 0.7f, IsBoss() ? 0.7f : FMath::FRandRange(0.9f, 1.1f));
}

void ADHZombie::MulticastPain_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer || bDead || !HasLimb(EDHLimb::Head))
	{
		return;
	}
	PlayVoice(UDHAssetSettings::Get()->ZombiePainSounds, IsBoss() ? 4000.f : 2200.f, 0.9f, 12);
	NextGrowlTime = FMath::Max(NextGrowlTime, GetWorld()->GetTimeSeconds() + 1.5f);
}

float ADHZombie::VoicePitch() const
{
	float Base = 1.f;
	switch (Type)
	{
	case EDHZombieType::Runner:    Base = 1.1f;  break;
	case EDHZombieType::Brute:     Base = 0.8f;  break;
	case EDHZombieType::Spitter:   Base = 1.05f; break;
	case EDHZombieType::Bloater:   Base = 0.85f; break;
	case EDHZombieType::Screamer:  Base = 1.15f; break;
	case EDHZombieType::Armored:   Base = 0.92f; break;
	case EDHZombieType::Boss:      Base = 0.7f;  break;
	case EDHZombieType::Leaper:    Base = 1.12f; break;
	case EDHZombieType::Matriarch: Base = 0.9f;  break;
	default: break;
	}
	// every zombie its own voice (stable on this machine), and never quite the same twice
	const float Own = 0.93f + 0.14f * (float)((GetUniqueID() * 2654435761u) >> 24) / 255.f;
	return Base * Own * FMath::FRandRange(0.97f, 1.03f);
}

void ADHZombie::PlayVoice(const TArray<TSoftObjectPtr<USoundBase>>& Pool, float Falloff, float Volume, int32 MaxVoices, float Pitch)
{
	if (GetNetMode() == NM_DedicatedServer || Pool.Num() == 0)
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Ear = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	if (!PC || FVector::DistSquared(Ear, GetActorLocation()) > FMath::Square(Falloff))
	{
		return;
	}
	if (!GVoices.Take(GetWorld()->GetTimeSeconds(), MaxVoices, 1.2f))
	{
		return;
	}
	const FVector Mouth = GetActorLocation() + FVector(0.f, 0.f, 60.f * GetActorScale3D().Z);
	DHAssets::PlaySound3D(this, DHAssets::LoadRandom(Pool), Mouth, Falloff, Volume, Pitch > 0.f ? Pitch : VoicePitch());
}

void ADHZombie::TickSounds(float Now, float DeltaSeconds)
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const float Speed = GetVelocity().Size2D();

	// voice: moans while it shambles, short hard growls while it runs at you - the first one right when it starts
	const bool bChasing = Speed > 220.f && Art->ZombieChaseGrowls.Num() > 0;
	if (bChasing && !bWasChasing && NextGrowlTime > Now + 0.6f)
	{
		NextGrowlTime = Now + FMath::FRandRange(0.1f, 0.6f);
	}
	bWasChasing = bChasing;
	if (Now > NextGrowlTime)
	{
		NextGrowlTime = Now + (bChasing ? FMath::FRandRange(2.5f, 6.f) : FMath::FRandRange(4.f, 12.f));
		const bool bRetch = Type == EDHZombieType::Spitter && Art->SpitterSounds.Num() > 0 && FMath::FRand() < 0.3f;
		PlayVoice(bRetch ? Art->SpitterSounds : bChasing ? Art->ZombieChaseGrowls : Art->ZombieGrowls,
			IsBoss() ? 4000.f : 2500.f, IsBoss() ? 1.f : bChasing ? 0.85f : 0.7f, 8);
	}

	// steps of the ones close to you, so a runner coming up behind you can be heard
	if (Speed > 50.f && GetCharacterMovement()->IsMovingOnGround())
	{
		const float Size = GetActorScale3D().X;
		StrideLeft -= Speed * DeltaSeconds;
		if (StrideLeft <= 0.f)
		{
			StrideLeft = (Speed > 300.f ? 210.f : 140.f) * Size;
			const TArray<TSoftObjectPtr<USoundBase>>& Steps = Art->ZombieStepSounds.Num() > 0 ? Art->ZombieStepSounds : Art->FootstepSounds;
			const APlayerController* PC = GetWorld()->GetFirstPlayerController();
			const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
			if (Steps.Num() > 0 && Pawn && FVector::DistSquared(Pawn->GetActorLocation(), GetActorLocation()) < FMath::Square(1600.f) && GSteps.Take(Now, 6, 0.25f))
			{
				const bool bHeavy = IsBoss() || Type == EDHZombieType::Brute || Size > 1.3f;
				const float Volume = bHeavy ? 0.7f : Speed > 300.f ? 0.45f : 0.25f;
				const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
				DHAssets::PlaySound3D(this, DHAssets::LoadRandom(Steps), Feet, bHeavy ? 2000.f : 1500.f, Volume, bHeavy ? FMath::FRandRange(0.65f, 0.75f) : FMath::FRandRange(0.88f, 1.02f));
			}
		}
	}
	else
	{
		StrideLeft = FMath::Min(StrideLeft, 40.f);
	}
}

void ADHZombie::MulticastFlinch_Implementation()
{
	const TArray<TSoftObjectPtr<UAnimSequence>>& Hits = UDHAssetSettings::Get()->Infected.Hit;
	UDHNPCAnimInstance* Anim = SlimAnim();
	if (Anim && Hits.Num() > 0 && !bDead)
	{
		Anim->PlayAction(DHAssets::Load(Hits[FMath::RandHelper(Hits.Num())]), 1.25f, 0.05f, 0.2f);
	}
}

void ADHZombie::MulticastScream_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (IsSlim())
	{
		// throws its arms up and howls: the alternative idle, played as an action
		if (UDHNPCAnimInstance* Anim = SlimAnim())
		{
			Anim->PlayAction(DHAssets::Load(Art->Infected.IdleAlt), 1.f, 0.15f, 0.3f);
		}
	}
	else if (bHasCustomMesh)
	{
		UAnimMontage* Scream = bGore ? DHAssets::Load(Art->GoreZombieScreamMontage) : nullptr;
		if (UAnimMontage* Montage = Scream ? Scream : DHAssets::Load(bGore ? Art->GoreZombieAttackMontage : Art->ZombieAttackMontage))
		{
			PlayAnimMontage(Montage, Scream ? 1.f : 0.5f);
		}
	}
	// a long, loud call that carries far: the Screamer's scream, the Behemoth's roar, the Matriarch's shriek
	// (a pitched growl if those are not set up)
	const TArray<TSoftObjectPtr<USoundBase>>& Own = Type == EDHZombieType::Boss ? Art->BossRoars : Type == EDHZombieType::Matriarch ? Art->MatriarchShrieks : Art->ZombieScreams;
	const bool bOwn = Own.Num() > 0;
	if (USoundBase* Sound = DHAssets::LoadRandom(bOwn ? Own : Art->ZombieGrowls))
	{
		DHAssets::PlaySound3D(this, Sound, GetActorLocation(), IsBoss() ? 12000.f : 9000.f, 1.f, bOwn ? FMath::FRandRange(0.95f, 1.05f) : IsBoss() ? 0.55f : 1.6f);
	}
	NextGrowlTime = FMath::Max(NextGrowlTime, GetWorld()->GetTimeSeconds() + 3.f);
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
	EDHLimb Limb = EDHLimb::Num;
	FVector ShotDir = FVector::ZeroVector;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		bHead = Point.HitInfo.GetComponent() && Point.HitInfo.GetComponent()->ComponentHasTag(TEXT("Head"));
		ShotDir = Point.ShotDirection.GetSafeNormal();
		if (bGore)
		{
			Limb = bHead ? EDHLimb::Head : LimbAlongShot(Point.HitInfo.ImpactPoint, ShotDir);
		}
	}
	const bool bBlast = DamageEvent.DamageTypeClass == UDHBlastDamage::StaticClass() || Cast<ADHExplosion>(DamageCauser) != nullptr || Cast<ADHProjectile>(DamageCauser) != nullptr;
	if (Type == EDHZombieType::Armored && !bHead && !bBlast)
	{
		DamageAmount *= 0.3f; // riot gear
	}
	// Last Stand, Killshot: every survivor's hit kills
	if (EventInstigator && EventInstigator->IsPlayerController() && DamageAmount > 0.f)
	{
		const ADHGameState* KillGS = GetWorld()->GetGameState<ADHGameState>();
		if (KillGS && KillGS->bWaves && KillGS->KillshotLeft() > 0.f)
		{
			DamageAmount = FMath::Max(DamageAmount, Health + 1.f);
		}
	}
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health -= Applied;
	// Last Stand: a few points for every hit that does not kill
	if (Health > 0.f && Applied > 0.f && ADHGameState::IsWaves(this))
	{
		if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
		{
			GM->OnZombieHit(EventInstigator);
		}
	}
	// a cry now and then (not one for every pellet of a shotgun blast)
	const float Now = GetWorld()->GetTimeSeconds();
	if (Health > 0.f && Applied >= 4.f && Now >= NextPainTime)
	{
		NextPainTime = Now + FMath::FRandRange(0.7f, 1.2f);
		MulticastPain();
	}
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

	// melee weapons: blades cut limbs off sooner, the sledgehammer sends them flying
	float LimbFactor = 1.f;
	float StaggerFor = 0.25f;
	if (bLastHitMelee)
	{
		if (const ADHCharacter* Hitter = Cast<ADHCharacter>(DamageCauser))
		{
			LimbFactor = Hitter->LastMeleeCut;
			StaggerFor = FMath::Max(StaggerFor, Hitter->LastMeleeStagger);
			if (Hitter->LastMeleeStagger >= 1.f && Type != EDHZombieType::Brute && !IsBoss() && Health > 0.f)
			{
				LaunchCharacter((GetActorLocation() - Hitter->GetActorLocation()).GetSafeNormal2D() * 650.f + FVector(0.f, 0.f, 220.f), true, true);
			}
		}
	}
	// heavy hits make the small ones stumble
	if (Applied >= 20.f && Type != EDHZombieType::Brute && !IsBoss())
	{
		StaggerUntil = GetWorld()->GetTimeSeconds() + StaggerFor;
		if (IsSlim() && Health > 0.f)
		{
			MulticastFlinch();
		}
	}
	// getting shot makes them come for you
	if (EventInstigator)
	{
		if (ADHCharacter* Shooter = Cast<ADHCharacter>(EventInstigator->GetPawn()))
		{
			Target = Shooter;
		}
	}
	if (bGore)
	{
		HandleLimbHit(Limb, Applied * LimbFactor, ShotDir, bBlast, DamageCauser, Health <= 0.f);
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
	float Chance = 0.22f;
	if (Type == EDHZombieType::Brute || Type == EDHZombieType::Armored || Type == EDHZombieType::Screamer) Chance = 0.5f;
	if (Type == EDHZombieType::Spitter || Type == EDHZombieType::Bloater) Chance = 0.35f;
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
	const EDHPickupKind Kind = R < 0.6f ? EDHPickupKind::Ammo : R < 0.8f ? EDHPickupKind::Cash : R < 0.94f ? EDHPickupKind::Health : EDHPickupKind::Grenade;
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
	if (ADHGameState::IsWaves(this))
	{
		// Last Stand: nothing to loot, now and then a power-up instead
		if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
		{
			GM->ArenaZombieDied(GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), Killer);
		}
	}
	// small chance to drop building scrap directly into the killer's pockets
	else if (Killer)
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

void ADHZombie::Ignite(float Seconds, float DamagePerSecond, AController* Credit)
{
	if (bDead || !HasAuthority())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	FireUntil = FMath::Max(FireUntil, Now + Seconds);
	FireDPS = FMath::Max(bOnFire ? FireDPS : 0.f, DamagePerSecond);
	if (Credit)
	{
		FireCredit = Credit;
	}
	if (!bOnFire)
	{
		bOnFire = true;
		OnRep_OnFire();
	}
}

void ADHZombie::Flash(float Seconds)
{
	if (bDead || !HasAuthority())
	{
		return;
	}
	BlindUntil = FMath::Max(BlindUntil, GetWorld()->GetTimeSeconds() + Seconds);
	ChargeUntil = 0.f;
	NextThinkTime = 0.f;
}

bool ADHZombie::IsBlinded() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < BlindUntil;
}

void ADHZombie::TickFire(float DeltaSeconds)
{
	if (GetWorld()->GetTimeSeconds() >= FireUntil)
	{
		bOnFire = false;
		OnRep_OnFire();
		return;
	}
	// damage in chunks so the hit numbers stay readable
	FireDebt += FireDPS * DeltaSeconds;
	if (FireDebt >= 8.f)
	{
		const float Amount = FireDebt;
		FireDebt = 0.f;
		UGameplayStatics::ApplyDamage(this, Amount, FireCredit.Get(), this, UDamageType::StaticClass());
	}
}

void ADHZombie::OnRep_OnFire()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const bool bShow = bOnFire && !bDead;
	if (bShow && !BurnFX)
	{
		BurnFX = NewObject<UDHFireComponent>(this);
		BurnFX->SetupAttachment(GetCapsuleComponent());
		BurnFX->RegisterComponent();
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		BurnFX->SetRelativeLocation(FVector(0.f, 0.f, -HalfHeight * 0.9f));
		BurnFX->Setup(HalfHeight * 1.7f, false, 2500.f, 700.f);
	}
	if (BurnFX)
	{
		BurnFX->SetBurning(bShow);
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
	DHFX::Corpse(GetMesh(), IsBoss() ? 150.f : 75.f);
	// the last breath (not from a bloater that bursts, not without a head, not for a body that was already lying here)
	if (GetNetMode() != NM_DedicatedServer && Type != EDHZombieType::Bloater && HasLimb(EDHLimb::Head) && GetGameTimeSinceCreation() > 0.5f)
	{
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		const TArray<TSoftObjectPtr<USoundBase>>& BossCry = Type == EDHZombieType::Boss ? Art->BossRoars : Art->MatriarchShrieks;
		if (IsBoss() && BossCry.Num() > 0)
		{
			PlayVoice(BossCry, 9000.f, 1.f, 20, FMath::FRandRange(0.8f, 0.85f));
		}
		else
		{
			PlayVoice(Art->ZombieDeathSounds, 2500.f, 0.9f, 14);
		}
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	if (BurnFX)
	{
		BurnFX->SetBurning(false);
	}
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArmL->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ArmR->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Glow->SetIntensity(0.f);
	if (Type == EDHZombieType::Bloater)
	{
		Extra->SetVisibility(false); // burst
	}
	if (bHasCustomMesh && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
		// some physics assets pin the pelvis (kinematic, for hit reactions): a corpse lets go of everything
		for (FBodyInstance* Body : GetMesh()->Bodies)
		{
			if (Body && !Body->IsInstanceSimulatingPhysics())
			{
				Body->SetInstanceSimulatePhysics(true);
			}
		}
		GetMesh()->SetAllBodiesPhysicsBlendWeight(1.f);
		Extra->SetVisibility(false);
		// limbs already shot off must not hold the body up
		for (int32 i = 0; i < (int32)EDHLimb::Num; ++i)
		{
			if ((ShownSevered & LimbBit(i)) && IsTopOfCut(ShownSevered, i))
			{
				GetMesh()->TermBodiesBelow(GLimbs[i].Bone);
			}
		}
		return;
	}
	// topple over
	BodyMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -72.f), FRotator(90.f, 0.f, 0.f));
	HeadMesh->SetRelativeLocation(FVector(90.f, 0.f, -72.f));
	ArmL->SetRelativeLocation(FVector(40.f, -30.f, -80.f));
	ArmR->SetRelativeLocation(FVector(40.f, 30.f, -80.f));
	Extra->SetVisibility(false);
}

// ---------- slim infected ----------

UDHNPCAnimInstance* ADHZombie::SlimAnim() const
{
	return Cast<UDHNPCAnimInstance>(GetMesh()->GetAnimInstance());
}

bool ADHZombie::ApplySlimVisuals()
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FDHNPCVisual& V = Art->Infected;
	FRandomStream Rng(MeshIndex - SlimIndexBase);
	USkeletalMesh* Body = Art->InfectedBodies.Num() > 0 ? DHAssets::Load(Art->InfectedBodies[Rng.RandHelper(Art->InfectedBodies.Num())]) : nullptr;
	if (!Body)
	{
		Body = DHAssets::Load(V.Mesh);
	}
	if (!Body)
	{
		return false;
	}
	if (GetMesh()->GetSkeletalMeshAsset() == Body && SlimAnim())
	{
		return true; // already dressed
	}
	// (it may have been a Big Zombie a moment ago: the first look comes before the type and seed arrive)
	if (Shirt)
	{
		Shirt->SetVisibility(false);
	}
	GetMesh()->SetSkeletalMeshAsset(Body);
	GetMesh()->SetRelativeTransform(V.MeshTransform);
	GetMesh()->GlobalAnimRateScale = 1.f;
	GetMesh()->SetAnimInstanceClass(UDHNPCAnimInstance::StaticClass());
	if (UDHNPCAnimInstance* Anim = SlimAnim())
	{
		Anim->SetAnims(V);
	}

	// gear: the riot set on the armored ones, otherwise each slot at random
	for (USkeletalMeshComponent* Old : SlimGear)
	{
		if (Old)
		{
			Old->DestroyComponent();
		}
	}
	SlimGear.Reset();
	auto Wear = [this](USkeletalMesh* Piece)
	{
		if (!Piece)
		{
			return;
		}
		USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(this);
		Part->SetupAttachment(GetMesh());
		Part->SetSkeletalMeshAsset(Piece);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetLeaderPoseComponent(GetMesh());
		Part->RegisterComponent();
		SlimGear.Add(Part);
	};
	if (Type == EDHZombieType::Armored && Art->InfectedArmor.Num() > 0)
	{
		for (const TSoftObjectPtr<USkeletalMesh>& Piece : Art->InfectedArmor)
		{
			Wear(DHAssets::Load(Piece));
		}
	}
	else
	{
		for (const FDHNPCGear& Gear : V.Gear)
		{
			if (Gear.Options.Num() > 0 && Rng.FRand() < Gear.Chance)
			{
				Wear(DHAssets::Load(Gear.Options[Rng.RandHelper(Gear.Options.Num())]));
			}
		}
	}

	// infected skin: the common ones one of the tints, the special ones their own colour
	const bool bCommon = Type == EDHZombieType::Shambler || Type == EDHZombieType::Runner;
	const FLinearColor Tint = (bCommon && V.Tints.Num() > 0) ? V.Tints[Rng.RandHelper(V.Tints.Num())] : DHData::GetZombie(Type).Skin;
	for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
	{
		if (UMaterialInstanceDynamic* MID = GetMesh()->CreateDynamicMaterialInstance(Slot))
		{
			MID->SetVectorParameterValue(TEXT("Tint"), Tint);
			if (Art->ZombieTintParameter != NAME_None)
			{
				MID->SetVectorParameterValue(Art->ZombieTintParameter, Tint);
			}
		}
	}
	FitGoreHitboxes(false);
	return true;
}

// ---------- gore zombie ----------

void ADHZombie::ApplyGoreVisuals()
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	USkeletalMesh* Whole = DHAssets::Load(Art->GoreZombieMesh);
	bGore = Whole != nullptr;
	if (!bGore)
	{
		return;
	}
	const int32 Seed = FMath::Max(MeshIndex, 0);
	SkinMat = Art->GoreZombieSkins.Num() > 0 ? DHAssets::Load(Art->GoreZombieSkins[Seed % Art->GoreZombieSkins.Num()]) : nullptr;
	ClothesMat = Art->GoreZombieClothes.Num() > 0 ? DHAssets::Load(Art->GoreZombieClothes[(Seed / 4) % Art->GoreZombieClothes.Num()]) : nullptr;

	// still in one piece: the whole body
	if (PartComps.Num() == 0 && GetMesh()->GetSkeletalMeshAsset() != Whole)
	{
		GetMesh()->SetSkeletalMeshAsset(Whole);
		GetMesh()->SetRelativeTransform(Art->GoreZombieTransform);
		if (UClass* Anim = DHAssets::LoadClass(Art->GoreZombieAnimClass))
		{
			GetMesh()->SetAnimInstanceClass(Anim);
		}
		FitGoreHitboxes();
	}
	ApplyGoreMaterials(GetMesh());
	for (USkeletalMeshComponent* Part : PartComps)
	{
		if (Part)
		{
			ApplyGoreMaterials(Part);
		}
	}

	// a shirt on about half of them (the vest and the belly stay bare)
	const bool bShirt = !Art->GoreZombieShirt.IsNull() && (Seed / 16) % 2 == 0 && Type != EDHZombieType::Armored && Type != EDHZombieType::Bloater;
	if (bShirt && !Shirt)
	{
		if (USkeletalMesh* ShirtMesh = DHAssets::Load(Art->GoreZombieShirt))
		{
			Shirt = NewObject<USkeletalMeshComponent>(this);
			Shirt->SetupAttachment(GetMesh());
			Shirt->SetSkeletalMeshAsset(ShirtMesh);
			Shirt->SetLeaderPoseComponent(GetMesh());
			Shirt->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Shirt->SetGenerateOverlapEvents(false);
			Shirt->RegisterComponent();
		}
	}
	if (Shirt)
	{
		Shirt->SetVisibility(bShirt);
		ApplyGoreMaterials(Shirt);
	}
}

void ADHZombie::ApplyGoreMaterials(USkeletalMeshComponent* C) const
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (SkinMat && C->GetMaterialIndex(Art->GoreZombieSkinSlot) != INDEX_NONE)
	{
		C->SetMaterialByName(Art->GoreZombieSkinSlot, SkinMat);
	}
	if (ClothesMat && C->GetMaterialIndex(Art->GoreZombieClothesSlot) != INDEX_NONE)
	{
		C->SetMaterialByName(Art->GoreZombieClothesSlot, ClothesMat);
	}
}

void ADHZombie::FitGoreHitboxes(bool bGoreHead)
{
	const USkeletalMesh* Model = GetMesh()->GetSkeletalMeshAsset();
	if (!Model)
	{
		return;
	}
	const FReferenceSkeleton& Ref = Model->GetRefSkeleton();
	// a cylinder from Bone towards Tip (plus Extra), riding on Bone
	auto Fit = [this, &Ref](UStaticMeshComponent* C, FName Bone, FName Tip, float Radius, float Extra)
	{
		const int32 B = Ref.FindBoneIndex(Bone);
		const int32 T = Ref.FindBoneIndex(Tip);
		if (B == INDEX_NONE || T == INDEX_NONE)
		{
			return;
		}
		const FVector P = RefPose(Ref, B).InverseTransformPosition(RefPose(Ref, T).GetLocation());
		const FVector Dir = P.GetSafeNormal();
		const float Len = P.Size() + Extra;
		C->SetStaticMesh(DHAssets::Mesh(EDHShape::Cylinder));
		DHAssets::MakeHitbox(C);
		C->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Bone);
		C->SetRelativeLocationAndRotation(Dir * Len * 0.5f, FRotationMatrix::MakeFromZ(Dir).Rotator());
		C->SetRelativeScale3D(FVector(Radius * 0.02f, Radius * 0.02f, Len * 0.01f));
	};
	// zombies reach out: the body cylinder misses their forearms and hands
	Fit(ArmL, TEXT("lowerarm_l"), TEXT("hand_l"), 9.f, 16.f);
	Fit(ArmR, TEXT("lowerarm_r"), TEXT("hand_r"), 9.f, 16.f);

	// the head sphere follows the head bone, centred on the head part
	const int32 H = Ref.FindBoneIndex(TEXT("head"));
	if (H != INDEX_NONE)
	{
		const FTransform HeadPose = RefPose(Ref, H);
		FVector Center(10.f, 0.f, 0.f);
		float Radius = bGoreHead ? 14.f : 13.f;
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		if (const USkeletalMesh* HeadPart = (bGoreHead && Art->GoreZombieLimbs.IsValidIndex((int32)EDHLimb::Head)) ? DHAssets::Load(Art->GoreZombieLimbs[(int32)EDHLimb::Head]) : nullptr)
		{
			const FBoxSphereBounds Bounds = HeadPart->GetBounds();
			Center = HeadPose.InverseTransformPosition(Bounds.Origin);
			Radius = Bounds.BoxExtent.GetMax();
		}
		HeadMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("head"));
		HeadMesh->SetRelativeLocationAndRotation(Center, FRotator::ZeroRotator);
		HeadMesh->SetRelativeScale3D(FVector(Radius * 0.02f));
	}
}

void ADHZombie::BuildParts()
{
	if (PartComps.Num() > 0)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	USkeletalMesh* Torso = DHAssets::Load(Art->GoreZombieTorso);
	if (!Torso || Art->GoreZombieLimbs.Num() < (int32)EDHLimb::Num)
	{
		return;
	}
	// the torso takes over the animation; the ragdoll keeps the whole body's physics
	UPhysicsAsset* WholeBody = GetMesh()->GetPhysicsAsset();
	GetMesh()->SetSkeletalMeshAsset(Torso);
	if (WholeBody)
	{
		GetMesh()->SetPhysicsAsset(WholeBody, true);
	}
	ApplyGoreMaterials(GetMesh());
	PartComps.SetNum((int32)EDHLimb::Num);
	for (int32 i = 0; i < (int32)EDHLimb::Num; ++i)
	{
		USkeletalMesh* PartMesh = DHAssets::Load(Art->GoreZombieLimbs[i]);
		if (!PartMesh)
		{
			continue;
		}
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this);
		C->SetupAttachment(GetMesh());
		C->SetSkeletalMeshAsset(PartMesh);
		C->SetLeaderPoseComponent(GetMesh());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		ApplyGoreMaterials(C);
		C->RegisterComponent();
		PartComps[i] = C;
	}
}

EDHLimb ADHZombie::LimbAlongShot(const FVector& At, const FVector& Dir) const
{
	const USkeletalMeshComponent* M = GetMesh();
	if (Dir.IsNearlyZero() || !M->GetSkeletalMeshAsset())
	{
		return EDHLimb::Num;
	}
	// every part the shot passes close enough to, the first one along the shot wins; the torso hides what is behind it
	struct FSeg { EDHLimb Limb; const TCHAR* A; const TCHAR* B; float Radius; };
	static const FSeg Segs[] =
	{
		{ EDHLimb::ArmL, TEXT("upperarm_l"), TEXT("lowerarm_l"), 9.f },  { EDHLimb::ForeArmL, TEXT("lowerarm_l"), TEXT("hand_l"), 8.f },
		{ EDHLimb::HandL, TEXT("hand_l"), TEXT("middle_02_l"), 7.f },    { EDHLimb::ArmR, TEXT("upperarm_r"), TEXT("lowerarm_r"), 9.f },
		{ EDHLimb::ForeArmR, TEXT("lowerarm_r"), TEXT("hand_r"), 8.f },  { EDHLimb::HandR, TEXT("hand_r"), TEXT("middle_02_r"), 7.f },
		{ EDHLimb::LegL, TEXT("thigh_l"), TEXT("calf_l"), 11.f },        { EDHLimb::KneeL, TEXT("calf_l"), TEXT("foot_l"), 9.f },
		{ EDHLimb::FootL, TEXT("foot_l"), TEXT("ball_l"), 8.f },         { EDHLimb::LegR, TEXT("thigh_r"), TEXT("calf_r"), 11.f },
		{ EDHLimb::KneeR, TEXT("calf_r"), TEXT("foot_r"), 9.f },         { EDHLimb::FootR, TEXT("foot_r"), TEXT("ball_r"), 8.f },
		{ EDHLimb::Num, TEXT("pelvis"), TEXT("neck_01"), 22.f },
	};
	const float Size = M->GetComponentScale().X;
	const FVector RayA = At - Dir * 100.f * Size;
	const FVector RayB = At + Dir * 150.f * Size;
	EDHLimb Best = EDHLimb::Num;
	float BestT = TNumericLimits<float>::Max();
	for (const FSeg& S : Segs)
	{
		if (S.Limb != EDHLimb::Num && !HasLimb(S.Limb))
		{
			continue;
		}
		FVector OnRay, OnSeg;
		FMath::SegmentDistToSegmentSafe(RayA, RayB, M->GetBoneLocation(S.A), M->GetBoneLocation(S.B), OnRay, OnSeg);
		if (FVector::Dist(OnRay, OnSeg) > S.Radius * Size)
		{
			continue;
		}
		const float T = FVector::DotProduct(OnRay - RayA, Dir);
		if (T < BestT)
		{
			BestT = T;
			Best = S.Limb;
		}
	}
	return Best;
}

void ADHZombie::HandleLimbHit(EDHLimb Limb, float Applied, const FVector& Dir, bool bBlast, const AActor* Causer, bool bKilled)
{
	FVector Push = (Dir.IsNearlyZero() ? -GetActorForwardVector() : Dir) * 380.f + FVector(0.f, 0.f, 260.f);
	if (bBlast)
	{
		const FVector From = (Causer && Causer != this) ? Causer->GetActorLocation() : GetActorLocation() + FMath::VRand() * 100.f;
		Push = (GetActorLocation() - From).GetSafeNormal2D() * 650.f + FVector(0.f, 0.f, 520.f);
		if (bKilled)
		{
			// torn apart: a few pieces fly
			static const EDHLimb Tearable[] = { EDHLimb::ArmL, EDHLimb::ForeArmL, EDHLimb::ArmR, EDHLimb::ForeArmR, EDHLimb::LegL, EDHLimb::KneeL, EDHLimb::LegR, EDHLimb::KneeR };
			const int32 Count = FMath::RandRange(1, 3);
			for (int32 i = 0; i < Count; ++i)
			{
				Sever(Tearable[FMath::RandRange(0, UE_ARRAY_COUNT(Tearable) - 1)], Push + FMath::VRand() * 260.f);
			}
			if (FMath::FRand() < 0.3f)
			{
				Sever(EDHLimb::Head, Push + FVector(0.f, 0.f, 300.f));
			}
		}
		else if (Applied >= 0.3f * MaxHealth)
		{
			Sever(FMath::RandBool() ? EDHLimb::ForeArmL : EDHLimb::ForeArmR, Push);
		}
		return;
	}
	if (Limb == EDHLimb::Num)
	{
		return;
	}
	if (Limb == EDHLimb::Head)
	{
		// a heavy killing blow takes the head off
		if (bKilled && (Applied >= 45.f || FMath::FRand() < 0.35f))
		{
			Sever(EDHLimb::Head, Push + FVector(0.f, 0.f, 200.f));
		}
		return;
	}
	LimbDamage[(int32)Limb] += Applied;
	if (bKilled)
	{
		Sever(Limb, Push);
		return;
	}
	// still standing: arms, hands and feet come off once they have taken enough, legs only with the killing blow
	float Share = 0.f;
	switch (Limb)
	{
	case EDHLimb::ArmL: case EDHLimb::ArmR:         Share = 0.6f; break;
	case EDHLimb::ForeArmL: case EDHLimb::ForeArmR: Share = 0.4f; break;
	case EDHLimb::HandL: case EDHLimb::HandR:       Share = 0.25f; break;
	case EDHLimb::FootL: case EDHLimb::FootR:       Share = 0.35f; break;
	default: return;
	}
	if (LimbDamage[(int32)Limb] >= Share * MaxHealth)
	{
		Sever(Limb, Push);
	}
}

void ADHZombie::Sever(EDHLimb Limb, const FVector& Push)
{
	const int32 L = (int32)Limb;
	if (!bGore || !HasAuthority() || L < 0 || L >= (int32)EDHLimb::Num || !HasLimb(Limb)
		|| UDHAssetSettings::Get()->GoreZombieLimbs.Num() < (int32)EDHLimb::Num)
	{
		return;
	}
	const uint16 Old = Severed;
	Severed |= LimbAndBelow(L);
	UE_LOG(LogTemp, Verbose, TEXT("DHZombie %s: limb %d off (dead %d)"), *GetName(), L, bDead ? 1 : 0);
	SeverPush = Push;
	if (!bDead)
	{
		// maimed: an arm less hits softer, a foot less limps
		const bool bLeft = Limb == EDHLimb::ArmL || Limb == EDHLimb::ForeArmL;
		const bool bRight = Limb == EDHLimb::ArmR || Limb == EDHLimb::ForeArmR;
		const uint16 SideArm = bLeft ? (LimbBit((int32)EDHLimb::ArmL) | LimbBit((int32)EDHLimb::ForeArmL)) : (LimbBit((int32)EDHLimb::ArmR) | LimbBit((int32)EDHLimb::ForeArmR));
		if ((bLeft || bRight) && (Old & SideArm) == 0)
		{
			Damage *= 0.7f;
		}
		else if ((Limb == EDHLimb::HandL || Limb == EDHLimb::HandR) && (Old & LimbBit(L)) == 0)
		{
			Damage *= 0.9f;
		}
		if (Limb == EDHLimb::FootL || Limb == EDHLimb::FootR)
		{
			MoveSpeed *= 0.6f;
		}
	}
	ShowSevered();
	ForceNetUpdate();
}

void ADHZombie::OnRep_Severed(uint16 OldSevered)
{
	ShowSevered();
}

void ADHZombie::ShowSevered()
{
	const uint16 New = Severed & ~ShownSevered;
	if (New == 0)
	{
		return;
	}
	// nothing left to shoot at where a part was
	if (!HasLimb(EDHLimb::ForeArmL)) ArmL->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (!HasLimb(EDHLimb::ForeArmR)) ArmR->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (!HasLimb(EDHLimb::Head))     HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (GetNetMode() != NM_DedicatedServer && Art->GoreZombieLimbs.Num() >= (int32)EDHLimb::Num)
	{
		TMap<FName, UMaterialInterface*> Mats;
		Mats.Add(Art->GoreZombieSkinSlot, SkinMat);
		Mats.Add(Art->GoreZombieClothesSlot, ClothesMat);
		const FVector Push = SeverPush.IsZero() ? FVector(0.f, 0.f, 300.f) : FVector(SeverPush);
		// throw the pieces first, from the pose the body has right now; each cut flies as one piece
		for (int32 i = 0; i < (int32)EDHLimb::Num; ++i)
		{
			if ((New & LimbBit(i)) == 0 || !IsTopOfCut(New, i))
			{
				continue;
			}
			TArray<USkeletalMesh*> Pieces;
			const uint16 Chain = LimbAndBelow(i) & New;
			for (int32 b = i; b < (int32)EDHLimb::Num; ++b)
			{
				if (Chain & LimbBit(b))
				{
					Pieces.Add(DHAssets::Load(Art->GoreZombieLimbs[b]));
				}
			}
			ADHGib::Spawn(GetMesh(), Pieces, GLimbs[i].Bone, GLimbs[i].Tip ? FName(GLimbs[i].Tip) : NAME_None, GLimbs[i].Radius, Mats,
				Push + FMath::VRand() * 120.f);
			// the stump bleeds: a burst that follows it, tearing flesh and a splash on the ground
			const FVector Stump = GetMesh()->GetBoneLocation(GLimbs[i].Bone);
			DHFX::BloodBurstAttached(GetMesh(), GLimbs[i].Bone, 1.6f);
			DHFX::PlayRandom(this, Art->GibSounds, Stump, 1800.f, 0.8f);
			DHFX::BloodPool(this, Stump, 40.f);
		}
	}
	ShownSevered = Severed;

	// the whole body becomes torso + parts, minus what is gone
	BuildParts();
	for (int32 i = 0; i < PartComps.Num(); ++i)
	{
		if (PartComps[i])
		{
			PartComps[i]->SetVisibility(HasLimb((EDHLimb)i));
		}
	}
	// already a ragdoll (the kill arrived first): drop the bodies of the new cuts
	if (bDead && GetMesh()->IsSimulatingPhysics())
	{
		for (int32 i = 0; i < (int32)EDHLimb::Num; ++i)
		{
			if ((New & LimbBit(i)) && IsTopOfCut(Severed, i))
			{
				GetMesh()->TermBodiesBelow(GLimbs[i].Bone);
			}
		}
	}
}
