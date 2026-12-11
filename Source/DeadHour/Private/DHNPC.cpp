#include "DHNPC.h"

#include "DHAssetSettings.h"
#include "DHEffects.h"
#include "DHCharacter.h"
#include "DHDamageTypes.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHLootContainer.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHThrowables.h"
#include "DHTracer.h"
#include "DHTrader.h"
#include "DHZombie.h"
#include "AIController.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"

// ============================================================================
// Animation
// ============================================================================

namespace
{
	struct FDHNPCAnimProxy : public FAnimInstanceProxy
	{
		explicit FDHNPCAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

		TArray<FDHNPCLayer, TInlineAllocator<10>> Layers;

		virtual void PreEvaluateAnimation(UAnimInstance* InAnimInstance) override
		{
			FAnimInstanceProxy::PreEvaluateAnimation(InAnimInstance);
			Layers = CastChecked<UDHNPCAnimInstance>(InAnimInstance)->Layers;
		}

		static void Extract(const FDHNPCLayer& L, FPoseContext& Ctx)
		{
			FAnimationPoseData Data(Ctx);
			// root motion locked: cycles that move their root stay in place, the capsule does the moving
			const FAnimExtractContext Extract((double)L.Time, true, FDeltaTimeRecord(), L.bLoop);
			L.Seq->GetAnimationPose(Data, Extract);
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			TArray<const FDHNPCLayer*, TInlineAllocator<10>> Use;
			float Total = 0.f;
			for (const FDHNPCLayer& L : Layers)
			{
				if (L.Seq && L.Weight > ZERO_ANIMWEIGHT_THRESH)
				{
					Use.Add(&L);
					Total += L.Weight;
				}
			}
			if (Use.Num() == 0)
			{
				return false;
			}
			if (Use.Num() == 1)
			{
				Extract(*Use[0], Output);
				return true;
			}
			TArray<FPoseContext, TInlineAllocator<10>> Poses;
			Poses.Reserve(Use.Num());
			TArray<const FCompactPose*, TInlineAllocator<10>> PosePtrs;
			TArray<const FBlendedCurve*, TInlineAllocator<10>> CurvePtrs;
			TArray<const UE::Anim::FStackAttributeContainer*, TInlineAllocator<10>> AttrPtrs;
			TArray<float, TInlineAllocator<10>> Weights;
			for (const FDHNPCLayer* L : Use)
			{
				FPoseContext& Ctx = Poses.Emplace_GetRef(this);
				Extract(*L, Ctx);
				Weights.Add(L->Weight / Total);
			}
			for (FPoseContext& Ctx : Poses)
			{
				PosePtrs.Add(&Ctx.Pose);
				CurvePtrs.Add(&Ctx.Curve);
				AttrPtrs.Add(&Ctx.CustomAttributes);
			}
			FAnimationPoseData Out(Output);
			FAnimationRuntime::BlendPosesTogetherIndirect(PosePtrs, CurvePtrs, AttrPtrs, Weights, Out);
			Output.Pose.NormalizeRotations();
			return true;
		}
	};

	float SeqLen(const UAnimSequence* Seq)
	{
		return Seq ? FMath::Max(Seq->GetPlayLength(), 0.05f) : 1.f;
	}
}

FAnimInstanceProxy* UDHNPCAnimInstance::CreateAnimInstanceProxy()
{
	return new FDHNPCAnimProxy(this);
}

void UDHNPCAnimInstance::SetAnims(const FDHNPCVisual& V)
{
	Idle = DHAssets::Load(V.Idle);
	IdleAlt = DHAssets::Load(V.IdleAlt);
	Combat = DHAssets::Load(V.Combat);
	Walk = DHAssets::Load(V.Walk);
	Run = DHAssets::Load(V.Run);
	Sprint = DHAssets::Load(V.Sprint);
	RunBack = DHAssets::Load(V.RunBack);
	RunLeft = DHAssets::Load(V.RunLeft);
	RunRight = DHAssets::Load(V.RunRight);
	WalkSpeed = V.WalkSpeed;
	RunSpeed = V.RunSpeed;
	SprintSpeed = V.SprintSpeed;
	IdleTime = FMath::FRandRange(0.f, SeqLen(Idle));
	Phase = FMath::FRand();
}

void UDHNPCAnimInstance::PlayAction(UAnimSequence* Seq, float Rate, float BlendIn, float BlendOut)
{
	if (!Seq)
	{
		return;
	}
	// a new action while one is showing takes over at the same weight (no pop)
	Action = Seq;
	ActionTime = 0.f;
	ActionRate = FMath::Max(Rate, 0.05f);
	ActionBlendIn = FMath::Max(BlendIn, 0.01f);
	ActionBlendOut = FMath::Max(BlendOut, 0.01f);
}

void UDHNPCAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	Layers.Reset();

	SmoothSpeed = FMath::FInterpTo(SmoothSpeed, Speed, DeltaSeconds, 8.f);
	SmoothDir += FMath::FindDeltaAngleDegrees(SmoothDir, Direction) * FMath::Clamp(DeltaSeconds * 8.f, 0.f, 1.f);
	SmoothDir = FRotator::NormalizeAxis(SmoothDir);
	CombatWeight = FMath::FInterpConstantTo(CombatWeight, bCombat ? 1.f : 0.f, DeltaSeconds, 4.f);
	AltWeight = FMath::FInterpConstantTo(AltWeight, bAltIdle && IdleAlt ? 1.f : 0.f, DeltaSeconds, 1.5f);

	// gaits by speed: idle, walk, run, sprint (whichever exist)
	struct FGait { UAnimSequence* Seq; float Speed; };
	TArray<FGait, TInlineAllocator<4>> Gaits;
	Gaits.Add({ nullptr, 0.f });
	if (Walk) Gaits.Add({ Walk.Get(), WalkSpeed });
	if (Run) Gaits.Add({ Run.Get(), FMath::Max(RunSpeed, Gaits.Last().Speed + 1.f) });
	if (Sprint && SprintSpeed > Gaits.Last().Speed) Gaits.Add({ Sprint.Get(), SprintSpeed });

	const float S = SmoothSpeed;
	int32 Lo = 0;
	float Alpha = 0.f;
	if (Gaits.Num() > 1)
	{
		if (S >= Gaits.Last().Speed)
		{
			Lo = Gaits.Num() - 2;
			Alpha = 1.f;
		}
		else
		{
			for (int32 i = 0; i < Gaits.Num() - 1; ++i)
			{
				if (S >= Gaits[i].Speed)
				{
					Lo = i;
					Alpha = (S - Gaits[i].Speed) / FMath::Max(Gaits[i + 1].Speed - Gaits[i].Speed, 1.f);
				}
			}
		}
	}
	float GaitWeight[4] = { 1.f, 0.f, 0.f, 0.f };
	if (Gaits.Num() > 1)
	{
		GaitWeight[0] = 0.f;
		GaitWeight[Lo] = 1.f - Alpha;
		GaitWeight[Lo + 1] = Alpha;
	}

	// one phase for every gait so the feet stay in step; play rate follows the speed
	{
		float Rate = 0.f, MoveW = 0.f, RefSpeed = 0.f;
		for (int32 i = 1; i < Gaits.Num(); ++i)
		{
			Rate += GaitWeight[i] / SeqLen(Gaits[i].Seq);
			RefSpeed += GaitWeight[i] * Gaits[i].Speed;
			MoveW += GaitWeight[i];
		}
		if (MoveW > KINDA_SMALL_NUMBER)
		{
			Rate /= MoveW;
			RefSpeed /= MoveW;
		}
		else if (Gaits.Num() > 1)
		{
			Rate = 1.f / SeqLen(Gaits[1].Seq);
			RefSpeed = Gaits[1].Speed;
		}
		const float Scale = Gaits.Num() > 1 ? FMath::Clamp(S / FMath::Max(Lo == 0 ? Gaits[1].Speed : RefSpeed, 1.f), 0.6f, 1.6f) : 1.f;
		Phase = FMath::Fmod(Phase + DeltaSeconds * Rate * Scale, 1.f);
	}

	const float Keep = 1.f - ActionWeight;
	auto Push = [this](UAnimSequence* Seq, float Time, float Weight, bool bLoop)
	{
		if (Seq && Weight > ZERO_ANIMWEIGHT_THRESH)
		{
			FDHNPCLayer& L = Layers.AddDefaulted_GetRef();
			L.Seq = Seq;
			L.Time = Time;
			L.Weight = Weight;
			L.bLoop = bLoop;
		}
	};

	// standing: idle / alternative idle / combat stance
	const float StandW = GaitWeight[0] * Keep;
	if (StandW > ZERO_ANIMWEIGHT_THRESH)
	{
		IdleTime += DeltaSeconds;
		UAnimSequence* Base = Idle ? Idle.Get() : (Combat ? Combat.Get() : nullptr);
		const float CW = Combat ? CombatWeight : 0.f;
		if (AltWeight > 0.f)
		{
			AltTime += DeltaSeconds;
		}
		else
		{
			AltTime = 0.f;
		}
		Push(Base, FMath::Fmod(IdleTime, SeqLen(Base)), StandW * (1.f - CW) * (1.f - AltWeight), true);
		Push(IdleAlt, FMath::Fmod(AltTime, SeqLen(IdleAlt)), StandW * (1.f - CW) * AltWeight, true);
		Push(Combat, FMath::Fmod(IdleTime, SeqLen(Combat)), StandW * CW, true);
	}

	// moving: each gait at the shared phase; the run strafes by direction when it has the sideways cycles
	const bool bStrafe = RunBack && RunLeft && RunRight;
	for (int32 i = 1; i < Gaits.Num(); ++i)
	{
		const float W = GaitWeight[i] * Keep;
		if (W <= ZERO_ANIMWEIGHT_THRESH)
		{
			continue;
		}
		UAnimSequence* Seq = Gaits[i].Seq;
		if (bStrafe && Seq == Run)
		{
			const float A = SmoothDir;
			const float Abs = FMath::Abs(A);
			float Fwd = 0.f, Side = 0.f, Back = 0.f;
			if (Abs <= 90.f)
			{
				Side = Abs / 90.f;
				Fwd = 1.f - Side;
			}
			else
			{
				Back = (Abs - 90.f) / 90.f;
				Side = 1.f - Back;
			}
			UAnimSequence* SideSeq = A >= 0.f ? RunRight.Get() : RunLeft.Get();
			Push(Run, Phase * SeqLen(Run), W * Fwd, true);
			Push(SideSeq, Phase * SeqLen(SideSeq), W * Side, true);
			Push(RunBack, Phase * SeqLen(RunBack), W * Back, true);
		}
		else
		{
			Push(Seq, Phase * SeqLen(Seq), W, true);
		}
	}

	// the action on top, fading in and out
	if (Action)
	{
		ActionTime += DeltaSeconds * ActionRate;
		const float Len = SeqLen(Action);
		if (ActionTime >= Len)
		{
			Action = nullptr;
			ActionWeight = 0.f;
		}
		else
		{
			const float In = FMath::Clamp(ActionTime / (ActionBlendIn * ActionRate), 0.f, 1.f);
			const float Out = FMath::Clamp((Len - ActionTime) / (ActionBlendOut * ActionRate), 0.f, 1.f);
			ActionWeight = FMath::Min(In, Out);
			Push(Action, ActionTime, ActionWeight, false);
		}
	}
	else
	{
		ActionWeight = 0.f;
	}
}

// ============================================================================
// NPC base
// ============================================================================

ADHNPC::ADHNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);
	SetNetCullDistanceSquared(FMath::Square(20000.f));
	SetNetUpdateFrequency(15.f);
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 400.f, 0.f);
	Move->MaxWalkSpeed = 300.f;
	Move->MaxStepHeight = 45.f;
	Move->bUseRVOAvoidance = false;

	// hits land on the body box and the head sphere, the mesh only shows
	BodyBox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyBox"));
	BodyBox->SetupAttachment(GetCapsuleComponent());
	HeadBox = CreateDefaultSubobject<USphereComponent>(TEXT("HeadBox"));
	HeadBox->SetupAttachment(GetMesh());
	HeadBox->InitSphereRadius(13.f);
	HeadBox->ComponentTags.Add(TEXT("Head"));
	for (UPrimitiveComponent* Box : { (UPrimitiveComponent*)BodyBox, (UPrimitiveComponent*)HeadBox })
	{
		Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Box->SetGenerateOverlapEvents(false);
		Box->SetHiddenInGame(true);
	}

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	GetMesh()->bEnableUpdateRateOptimizations = true;
	GetMesh()->SetAnimInstanceClass(UDHNPCAnimInstance::StaticClass());
}

void ADHNPC::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHNPC, Health);
	DOREPLIFETIME(ADHNPC, bDead);
	DOREPLIFETIME(ADHNPC, Kind);
}

const TCHAR* ADHNPC::KindName(EDHNPCKind InKind)
{
	switch (InKind)
	{
	case EDHNPCKind::Deer:   return TEXT("Deer");
	case EDHNPCKind::Stag:   return TEXT("Stag");
	case EDHNPCKind::Bandit: return TEXT("Bandit");
	case EDHNPCKind::Looter: return TEXT("Looter");
	default:                 return TEXT("?");
	}
}

const FDHNPCVisual& ADHNPC::Visual() const
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	switch (Kind)
	{
	case EDHNPCKind::Bandit: return Art->Bandit;
	case EDHNPCKind::Looter: return Art->Looter;
	default:                 return Art->Deer;
	}
}

USkeletalMesh* ADHNPC::PickBody(FRandomStream& Rng) const
{
	return DHAssets::Load(Visual().Mesh);
}

UDHNPCAnimInstance* ADHNPC::NPCAnim() const
{
	return Cast<UDHNPCAnimInstance>(GetMesh()->GetAnimInstance());
}

void ADHNPC::BeginPlay()
{
	Super::BeginPlay();
	SetupBody();
	NextThink = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.f, 0.4f);
	if (HasAuthority())
	{
		if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
		{
			Director->RegisterNPC(this);
		}
	}
}

void ADHNPC::SetupBody()
{
	const FDHNPCVisual& V = Visual();
	// body, gear and colour at random (the same on every machine: seeded by the actor's name)
	FRandomStream Rng(GetTypeHash(GetName()));
	if (USkeletalMesh* Body = PickBody(Rng))
	{
		GetMesh()->SetSkeletalMesh(Body);
		GetMesh()->SetRelativeTransform(V.MeshTransform);
		GetMesh()->SetAnimInstanceClass(UDHNPCAnimInstance::StaticClass());
		GetMesh()->InitAnim(true);
	}
	if (UDHNPCAnimInstance* Anim = NPCAnim())
	{
		Anim->SetAnims(V);
	}
	if (GetMesh()->DoesSocketExist(TEXT("head")))
	{
		HeadBox->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
	}
	if (Kind == EDHNPCKind::Stag)
	{
		if (UStaticMesh* HornMesh = DHAssets::Load(V.Horns))
		{
			UStaticMeshComponent* Horns = NewObject<UStaticMeshComponent>(this);
			const FName Socket = GetMesh()->DoesSocketExist(V.HornsSocket) ? V.HornsSocket : FName(TEXT("head"));
			Horns->SetupAttachment(GetMesh(), Socket);
			Horns->SetStaticMesh(HornMesh);
			Horns->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Horns->SetCastShadow(true);
			Horns->RegisterComponent();
		}
	}
	if (V.Tints.Num() > 0)
	{
		const FLinearColor Tint = V.Tints[Rng.RandHelper(V.Tints.Num())];
		for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
		{
			if (UMaterialInstanceDynamic* MID = GetMesh()->CreateDynamicMaterialInstance(Slot))
			{
				MID->SetVectorParameterValue(TEXT("Tint"), Tint);
			}
		}
	}
	for (const FDHNPCGear& Gear : V.Gear)
	{
		if (Gear.Options.Num() == 0 || Rng.FRand() >= Gear.Chance)
		{
			continue;
		}
		if (USkeletalMesh* PieceMesh = DHAssets::Load(Gear.Options[Rng.RandHelper(Gear.Options.Num())]))
		{
			USkeletalMeshComponent* Part = NewObject<USkeletalMeshComponent>(this);
			Part->SetupAttachment(GetMesh());
			Part->SetSkeletalMesh(PieceMesh);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetLeaderPoseComponent(GetMesh());
			Part->RegisterComponent();
			GearParts.Add(Part);
		}
	}
}

void ADHNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	const FVector Vel = GetVelocity();
	if (UDHNPCAnimInstance* Anim = NPCAnim())
	{
		Anim->Speed = Vel.Size2D();
		Anim->Direction = Vel.Size2D() > 10.f ? FRotator::NormalizeAxis(Vel.Rotation().Yaw - GetActorRotation().Yaw) : 0.f;
	}
	if (!HasAuthority())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (bFrozenForTest)
	{
		return;
	}
	if (Now >= NextThink)
	{
		NextThink = Now + 0.25f;
		Think(Now);
	}
	if (DesiredSpeed > 1.f && !MoveDir.IsNearlyZero())
	{
		GetCharacterMovement()->MaxWalkSpeed = DesiredSpeed;
		AddMovementInput(MoveDir);
	}
	if (AActor* Face = FaceTarget.Get())
	{
		const FRotator Want(0.f, (Face->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, DeltaSeconds, 10.f));
	}
}

bool ADHNPC::SteerAround(FVector& Desired, float LookAhead)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < AvoidUntil)
	{
		Desired = AvoidDir;
		return true;
	}
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 10.f);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHNPCSteer), false, this);
	const FCollisionShape Probe = FCollisionShape::MakeSphere(GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.8f);
	auto Clear = [&](const FVector& Dir)
	{
		FHitResult Hit;
		return !GetWorld()->SweepSingleByChannel(Hit, Start, Start + Dir * LookAhead, FQuat::Identity, ECC_WorldStatic, Probe, Params);
	};
	if (Desired.IsNearlyZero() || Clear(Desired))
	{
		return true;
	}
	const float Side = FMath::RandBool() ? 1.f : -1.f;
	for (const float Turn : { 45.f, 90.f, 135.f })
	{
		for (const float Sign : { Side, -Side })
		{
			const FVector Try = Desired.RotateAngleAxis(Turn * Sign, FVector::UpVector);
			if (Clear(Try))
			{
				AvoidDir = Try;
				AvoidUntil = Now + 0.8f;
				Desired = Try;
				return true;
			}
		}
	}
	Desired = -Desired;
	return false;
}

bool ADHNPC::CanSee(const AActor* Other) const
{
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 70.f);
	const FVector To = Other->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	if (ADHSmokeCloud::BlocksSight(GetWorld(), Eye, To, nullptr) && FVector::Dist(Eye, To) > 300.f)
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHNPCSight), false, this);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, To, ECC_Visibility, Params))
	{
		return true;
	}
	return Hit.GetActor() == Other;
}

float ADHNPC::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority() || DamageAmount <= 0.f)
	{
		return 0.f;
	}
	bool bHead = false;
	FVector Dir = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : FVector::ZeroVector;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		bHead = Point.HitInfo.GetComponent() && Point.HitInfo.GetComponent()->ComponentHasTag(TEXT("Head"));
		Dir = Point.ShotDirection;
	}
	Health -= DamageAmount;
	if (Health <= 0.f)
	{
		Die(EventInstigator, bHead, Dir * FMath::Clamp(DamageAmount * 8.f, 800.f, 6000.f) + FVector(0.f, 0.f, 300.f));
	}
	else
	{
		OnHurt(DamageCauser ? DamageCauser : (EventInstigator ? EventInstigator->GetPawn() : nullptr));
		if (FMath::FRand() < 0.6f)
		{
			MulticastAction(2, 1.f);
		}
	}
	return DamageAmount;
}

void ADHNPC::Die(AController* Killer, bool bHead, const FVector& Push)
{
	if (bDead)
	{
		return;
	}
	bDead = true;
	Health = 0.f;
	LastPush = Push;
	MoveDir = FVector::ZeroVector;
	DesiredSpeed = 0.f;
	UE_LOG(LogTemp, Log, TEXT("DHTest npc: %s %s died%s"), KindName(Kind), *GetName(), bHead ? TEXT(" (head)") : TEXT(""));
	DropLoot();
	if (Killer && Killer->IsPlayerController())
	{
		PayKiller(Killer, bHead);
	}
	OnRep_Dead();
	SetLifeSpan(60.f);
}

void ADHNPC::OnRep_Dead()
{
	if (bDead)
	{
		GoRagdoll(LastPush);
		DHFX::Corpse(GetMesh(), 70.f);
	}
}

void ADHNPC::GoRagdoll(const FVector& Push)
{
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	USkeletalMeshComponent* Body = GetMesh();
	if (Body->GetPhysicsAsset())
	{
		Body->SetCollisionProfileName(TEXT("Ragdoll"));
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Body->SetAllBodiesSimulatePhysics(true);
		Body->SetSimulatePhysics(true);
		Body->WakeAllRigidBodies();
		Body->AddImpulse(Push * 0.08f, NAME_None, true);
	}
}

void ADHNPC::MulticastAction_Implementation(uint8 Which, float Rate)
{
	if (GetNetMode() != NM_DedicatedServer && !bDead)
	{
		PlayActionLocal(Which, Rate);
	}
}

void ADHNPC::PlayActionLocal(uint8 Which, float Rate)
{
	UDHNPCAnimInstance* Anim = NPCAnim();
	if (!Anim)
	{
		return;
	}
	const FDHNPCVisual& V = Visual();
	if (Which == 0)
	{
		Anim->PlayAction(DHAssets::Load(V.Attack), Rate);
		DHAssets::PlaySound3D(this, DHAssets::Load(V.AttackSound), GetActorLocation(), 2500.f, 1.f);
	}
	else if (Which == 1)
	{
		Anim->PlayAction(DHAssets::Load(V.Reload), Rate, 0.15f, 0.25f);
	}
	else if (Which == 3)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(V.AlertSound), GetActorLocation(), 2500.f, 1.f);
	}
	else if (V.Hit.Num() > 0 && !Anim->IsActing())
	{
		Anim->PlayAction(DHAssets::Load(V.Hit[FMath::RandRange(0, V.Hit.Num() - 1)]), 1.2f, 0.05f, 0.2f);
	}
}

// ============================================================================
// Deer
// ============================================================================

ADHDeer::ADHDeer()
{
	Kind = EDHNPCKind::Deer;
	GetCapsuleComponent()->InitCapsuleSize(42.f, 72.f);
	// the body is long: a lying capsule from chest to rump
	BodyBox->InitCapsuleSize(34.f, 100.f);
	BodyBox->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	BodyBox->SetRelativeLocation(FVector(0.f, 0.f, 10.f));
	HeadBox->SetSphereRadius(16.f);
	GetCharacterMovement()->RotationRate = FRotator(0.f, 240.f, 0.f);
	Health = 90.f;
}

void ADHDeer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHDeer, bGrazing);
}

void ADHDeer::BeginPlay()
{
	if (Kind == EDHNPCKind::Stag)
	{
		Health = 160.f;
		SetActorScale3D(FVector(1.12f));
	}
	Super::BeginPlay();
	MoveDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
}

void ADHDeer::Flee(const FVector& From, float Seconds)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= FleeUntil)
	{
		MulticastAction(3, 1.f); // alert snort
	}
	FleeFrom = From;
	FleeUntil = FMath::Max(FleeUntil, Now + Seconds);
	StandUntil = 0.f;
	bGrazing = false;
}

void ADHDeer::HearNoise(const FVector& Location)
{
	if (!bDead && FVector::Dist(Location, GetActorLocation()) < 5000.f && Kind == EDHNPCKind::Deer)
	{
		Flee(Location, FMath::FRandRange(5.f, 8.f));
	}
}

void ADHDeer::OnHurt(AActor* From)
{
	const FVector At = From ? From->GetActorLocation() : GetActorLocation() - GetActorForwardVector() * 500.f;
	if (Kind == EDHNPCKind::Stag && From && FMath::FRand() < 0.75f)
	{
		ChargeTarget = From;
		ChargeUntil = GetWorld()->GetTimeSeconds() + 7.f;
		FleeUntil = 0.f;
		bGrazing = false;
		return;
	}
	Flee(At, FMath::FRandRange(7.f, 10.f));
}

void ADHDeer::Think(float Now)
{
	const FVector MyLoc = GetActorLocation();

	// what is close: survivors (crouching ones get much closer), and the infected
	AActor* Threat = nullptr;
	float ThreatDist = 1e9f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
		const float Sense = (It->bIsCrouched ? 700.f : (It->GetVelocity().Size2D() > 450.f ? 2600.f : 1800.f)) * (GS ? GS->SenseFactor() : 1.f);
		if (D < Sense && D < ThreatDist)
		{
			Threat = *It;
			ThreatDist = D;
		}
	}
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->ForEachNearbyZombie(MyLoc, 1400.f, [&](ADHZombie* Z)
		{
			const float D = FVector::Dist(MyLoc, Z->GetActorLocation());
			if (D < ThreatDist)
			{
				Threat = Z;
				ThreatDist = D;
			}
		});
	}

	// a stag stands its ground against someone who comes right up to it
	if (Kind == EDHNPCKind::Stag && Threat && ThreatDist < 500.f && Now >= ChargeUntil && Threat->IsA<ADHCharacter>() && FMath::FRand() < 0.3f)
	{
		ChargeTarget = Threat;
		ChargeUntil = Now + 5.f;
	}

	FVector Desired = FVector::ZeroVector;
	if (Now < ChargeUntil && ChargeTarget.IsValid())
	{
		AActor* T = ChargeTarget.Get();
		const ADHCharacter* AsChar = Cast<ADHCharacter>(T);
		if (AsChar && AsChar->bDead)
		{
			ChargeUntil = 0.f;
		}
		else
		{
			const float D = FVector::Dist2D(MyLoc, T->GetActorLocation());
			Desired = (T->GetActorLocation() - MyLoc).GetSafeNormal2D();
			DesiredSpeed = D < 260.f ? 120.f : 620.f;
			if (D < 260.f && Now >= NextAttack)
			{
				NextAttack = Now + 1.5f;
				MulticastAction(0, 1.f);
				UGameplayStatics::ApplyDamage(T, 22.f, GetController(), this, UDamageType::StaticClass());
				if (ACharacter* C = Cast<ACharacter>(T))
				{
					C->LaunchCharacter(Desired * 500.f + FVector(0.f, 0.f, 220.f), true, true);
				}
			}
			NextThink = Now + 0.15f;
		}
	}
	else if (Threat && ThreatDist < (Now < FleeUntil ? 3500.f : 1600.f))
	{
		Flee(Threat->GetActorLocation(), FMath::FRandRange(4.f, 7.f));
	}

	if (Now < ChargeUntil && ChargeTarget.IsValid())
	{
		// handled above
	}
	else if (Now < FleeUntil)
	{
		Desired = (MyLoc - FleeFrom).GetSafeNormal2D();
		Desired = (Desired + FVector(FMath::FRandRange(-0.25f, 0.25f), FMath::FRandRange(-0.25f, 0.25f), 0.f)).GetSafeNormal2D();
		DesiredSpeed = 780.f;
		bGrazing = false;
	}
	else if (Now < StandUntil)
	{
		Desired = FVector::ZeroVector;
		DesiredSpeed = 0.f;
	}
	else if (DesiredSpeed > 1.f && FMath::FRand() < 0.08f)
	{
		// stop for a while: look about or graze
		StandUntil = Now + FMath::FRandRange(4.f, 12.f);
		bGrazing = FMath::FRand() < 0.65f;
		DesiredSpeed = 0.f;
	}
	else
	{
		if (FMath::FRand() < 0.1f || MoveDir.IsNearlyZero())
		{
			MoveDir = MoveDir.RotateAngleAxis(FMath::FRandRange(-60.f, 60.f), FVector::UpVector);
			if (MoveDir.IsNearlyZero()) MoveDir = GetActorForwardVector();
		}
		Desired = MoveDir;
		DesiredSpeed = FMath::FRand() < 0.15f ? 340.f : 120.f;
		bGrazing = false;
	}
	if (!Desired.IsNearlyZero())
	{
		SteerAround(Desired, DesiredSpeed > 400.f ? 450.f : 250.f);
		MoveDir = Desired;
	}
	if (UDHNPCAnimInstance* Anim = NPCAnim())
	{
		Anim->bAltIdle = bGrazing;
	}
}

void ADHDeer::DropLoot()
{
	TArray<FDHItemStack> Meat;
	Meat.Add(FDHItemStack(EDHItem::RawMeat, Kind == EDHNPCKind::Stag ? FMath::RandRange(3, 5) : FMath::RandRange(2, 3)));
	if (FMath::FRand() < 0.5f)
	{
		Meat.Add(FDHItemStack(EDHItem::Cloth, FMath::RandRange(1, 2))); // the hide
	}
	ADHLootContainer::SpawnBag(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 20.f), Meat);
}

void ADHDeer::PayKiller(AController* Killer, bool bHead)
{
	if (ADHPlayerState* PS = Killer->GetPlayerState<ADHPlayerState>())
	{
		const int32 Paid = PS->AddCash(Kind == EDHNPCKind::Stag ? 30 : 15);
		const int32 XP = Kind == EDHNPCKind::Stag ? 25 : 12;
		PS->AddXP(XP);
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(Killer))
		{
			PC->ClientReward(Paid, XP, bHead);
		}
	}
}

// ============================================================================
// Bandit
// ============================================================================

ADHBandit::ADHBandit()
{
	Kind = EDHNPCKind::Bandit;
	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
	BodyBox->InitCapsuleSize(30.f, 78.f);
	BodyBox->SetRelativeLocation(FVector(0.f, 0.f, -6.f));
	Health = 120.f;
	Gun = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Gun"));
	Gun->SetupAttachment(GetMesh());
	Gun->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Gun->SetCastShadow(true);
}

void ADHBandit::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHBandit, bEngaging);
}

void ADHBandit::BeginPlay()
{
	Super::BeginPlay();
	const FDHNPCVisual& V = Visual();
	if (USkeletalMesh* Rifle = DHAssets::Load(V.Gun))
	{
		Gun->SetSkeletalMesh(Rifle);
		Gun->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, V.HandSocket);
	}
	Mag = 30;
	if (PatrolGoal.IsNearlyZero())
	{
		PatrolGoal = GetActorLocation();
	}
}

void ADHBandit::HearNoise(const FVector& Location)
{
	if (!bDead && FVector::Dist(Location, GetActorLocation()) < 6000.f)
	{
		bHasNoise = true;
		NoiseAt = Location;
	}
}

void ADHBandit::OnHurt(AActor* From)
{
	if (From && !Target.IsValid())
	{
		// shot at from somewhere: turn that way
		bHasNoise = true;
		NoiseAt = From->GetActorLocation();
	}
}

AActor* ADHBandit::FindTarget(float& OutDist) const
{
	const FVector MyLoc = GetActorLocation();
	AActor* Best = nullptr;
	float BestDist = 1e9f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
		const float Range = (It->bIsCrouched ? 2800.f : 4500.f) * (GS ? GS->SenseFactor() : 1.f);
		if (D < Range && D < BestDist && CanSee(*It))
		{
			Best = *It;
			BestDist = D;
		}
	}
	// the infected only when they come close, or nobody else is around
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(GetWorld()))
	{
		Director->ForEachNearbyZombie(MyLoc, 2000.f, [&](ADHZombie* Z)
		{
			const float D = FVector::Dist(MyLoc, Z->GetActorLocation());
			const float Rank = D * (D < 900.f ? 0.6f : 1.5f);
			if (Rank < BestDist && CanSee(Z))
			{
				Best = Z;
				BestDist = D;
			}
		});
	}
	OutDist = BestDist;
	return Best;
}

void ADHBandit::FireAt(AActor* T, float Dist)
{
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 70.f);
	const ADHCharacter* AsChar = Cast<ADHCharacter>(T);
	// worse far away and in the first seconds of a fight (the aim settles), against runners and crouchers
	const float Settle = FMath::GetMappedRangeValueClamped(FVector2D(0.f, 4.f), FVector2D(0.35f, 1.f), GetWorld()->GetTimeSeconds() - EngagedSince);
	float Chance = FMath::Clamp(0.5f - Dist / 6000.f, 0.1f, 0.5f) * Settle;
	if (AsChar)
	{
		if (T->GetVelocity().Size2D() > 350.f) Chance *= 0.6f;
		if (AsChar->bIsCrouched) Chance *= 0.75f;
	}
	else
	{
		Chance = 0.85f;
	}
	const bool bOnTarget = FMath::FRand() < Chance;
	const float Miss = bOnTarget ? 12.f : FMath::FRandRange(70.f, 160.f);
	const FVector Aim = T->GetActorLocation() + FVector(0.f, 0.f, FMath::FRandRange(0.f, 45.f)) + FMath::VRand() * Miss;
	const FVector Dir = (Aim - Eye).GetSafeNormal();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHBanditShot), false, this);
	for (TActorIterator<ADHBandit> It(GetWorld()); It; ++It)
	{
		Params.AddIgnoredActor(*It); // no friendly fire inside the group
	}
	FVector End = Eye + Dir * 8000.f;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, End, ECC_Visibility, Params))
	{
		End = Hit.ImpactPoint;
		AActor* Victim = Hit.GetActor();
		if (Victim && Victim->CanBeDamaged() && (Victim->IsA<ADHCharacter>() || Victim->IsA<ADHZombie>() || Victim->IsA<ADHNPC>()))
		{
			const float Dmg = Victim->IsA<ADHZombie>() ? 32.f : 6.f;
			UGameplayStatics::ApplyPointDamage(Victim, Dmg, Dir, Hit, GetController(), this, UDamageType::StaticClass());
		}
	}
	MulticastShot(End);
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->ReportNoise(GetActorLocation(), 4000.f);
	}
}

void ADHBandit::MulticastShot_Implementation(FVector_NetQuantize End)
{
	if (GetNetMode() == NM_DedicatedServer || bDead)
	{
		return;
	}
	const FDHNPCVisual& V = Visual();
	const FVector Muzzle = Gun->DoesSocketExist(TEXT("muzzle")) ? Gun->GetSocketLocation(TEXT("muzzle")) : GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 50.f);
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADHTracer* Tracer = GetWorld()->SpawnActor<ADHTracer>(ADHTracer::StaticClass(), Muzzle, FRotator::ZeroRotator, P))
	{
		Tracer->Init(Muzzle, End);
	}
	if (UNiagaraSystem* Flash = DHAssets::Load(V.MuzzleFlashFX))
	{
		const FName Socket = Gun->DoesSocketExist(TEXT("muzzleFlash")) ? FName(TEXT("muzzleFlash")) : FName(TEXT("muzzle"));
		UNiagaraFunctionLibrary::SpawnSystemAttached(Flash, Gun, Socket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
	}
	PlayActionLocal(0, 1.f);
}

void ADHBandit::PlayActionLocal(uint8 Which, float Rate)
{
	if (Which == 0)
	{
		// a shot: short kick of the firing pose and the crack
		const FDHNPCVisual& V = Visual();
		if (UDHNPCAnimInstance* Anim = NPCAnim())
		{
			Anim->PlayAction(DHAssets::Load(V.Attack), 1.f, 0.03f, 0.08f);
		}
		DHAssets::PlaySound3D(this, DHAssets::Load(V.AttackSound), GetActorLocation(), 5000.f, 1.f);
		return;
	}
	Super::PlayActionLocal(Which, Rate);
}

void ADHBandit::Think(float Now)
{
	const FVector MyLoc = GetActorLocation();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Now < ReloadUntil)
	{
		DesiredSpeed = Now < RepositionUntil ? 220.f : 0.f;
		MoveDir = RepositionDir;
		return;
	}

	float Dist = 0.f;
	AActor* T = FindTarget(Dist);
	FVector Desired = FVector::ZeroVector;
	if (T)
	{
		if (!Target.IsValid())
		{
			MulticastAction(3, 1.f);
			BurstLeft = 0;
			EngagedSince = Now;
			NextShot = Now + FMath::FRandRange(1.2f, 2.0f); // shouts, raises the rifle, takes aim
		}
		Target = T;
		LastSeen = T->GetActorLocation();
		LastSeenTime = Now;
		bEngaging = true;
		bHasNoise = false;
		NextThink = Now + 0.1f;

		if (Mag <= 0)
		{
			Mag = 30;
			ReloadUntil = Now + 2.2f;
			RepositionUntil = Now + 1.4f;
			RepositionDir = FVector::CrossProduct((T->GetActorLocation() - MyLoc).GetSafeNormal2D(), FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
			MulticastAction(1, 1.f);
			return;
		}
		if (Now < RepositionUntil)
		{
			Desired = RepositionDir;
			DesiredSpeed = 260.f;
		}
		else if (Dist > 3600.f)
		{
			Desired = (T->GetActorLocation() - MyLoc).GetSafeNormal2D();
			DesiredSpeed = 280.f;
		}
		else
		{
			DesiredSpeed = 0.f;
		}
		if (Now >= NextShot && Dist < 4800.f)
		{
			if (BurstLeft <= 0)
			{
				BurstLeft = FMath::RandRange(2, 4);
			}
			FireAt(T, Dist);
			--Mag;
			--BurstLeft;
			NextShot = Now + 0.13f;
			if (BurstLeft <= 0)
			{
				NextShot = Now + FMath::FRandRange(1.1f, 2.2f);
				if (FMath::FRand() < 0.4f)
				{
					// move to a new spot between bursts
					RepositionUntil = Now + FMath::FRandRange(0.9f, 1.8f);
					RepositionDir = FVector::CrossProduct((T->GetActorLocation() - MyLoc).GetSafeNormal2D(), FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
				}
			}
		}
	}
	else
	{
		Target = nullptr;
		bEngaging = false;
		if (Now - LastSeenTime < 10.f)
		{
			Desired = (LastSeen - MyLoc).GetSafeNormal2D();
			DesiredSpeed = 300.f;
			if (FVector::Dist2D(LastSeen, MyLoc) < 200.f) LastSeenTime = -100.f;
		}
		else if (bHasNoise)
		{
			Desired = (NoiseAt - MyLoc).GetSafeNormal2D();
			DesiredSpeed = 300.f;
			if (FVector::Dist2D(NoiseAt, MyLoc) < 400.f) bHasNoise = false;
		}
		else
		{
			if (FVector::Dist2D(PatrolGoal, MyLoc) < 400.f)
			{
				// look about, then on to somewhere close
				DesiredSpeed = 0.f;
				if (FMath::FRand() < 0.06f)
				{
					PatrolGoal = MyLoc + FVector(FMath::FRandRange(-2500.f, 2500.f), FMath::FRandRange(-2500.f, 2500.f), 0.f);
				}
			}
			else
			{
				Desired = (PatrolGoal - MyLoc).GetSafeNormal2D();
				DesiredSpeed = 200.f;
			}
		}
	}
	if (!Desired.IsNearlyZero())
	{
		if (!SteerAround(Desired, 260.f) && !T)
		{
			PatrolGoal = MyLoc + Desired * 1500.f;
		}
	}
	MoveDir = Desired;
	Move->bOrientRotationToMovement = !bEngaging;
	FaceTarget = bEngaging ? T : nullptr;
	if (UDHNPCAnimInstance* Anim = NPCAnim())
	{
		Anim->bCombat = bEngaging;
	}
}

void ADHBandit::DropLoot()
{
	TArray<FDHItemStack> Loot;
	Loot.Add(FDHItemStack(EDHItem::AmmoRifle, FMath::RandRange(15, 45)));
	Loot.Add(FDHItemStack(EDHItem::Cash, FMath::RandRange(25, 80)));
	if (FMath::FRand() < 0.4f) Loot.Add(FDHItemStack(EDHItem::Bandage, 1));
	if (FMath::FRand() < 0.15f) Loot.Add(FDHItemStack(EDHItem::Medkit, 1));
	if (FMath::FRand() < 0.25f) Loot.Add(FDHItemStack(FMath::RandBool() ? EDHItem::Food : EDHItem::Water, 1));
	if (FMath::FRand() < 0.2f) Loot.Add(FDHItemStack(FMath::RandBool() ? EDHItem::Molotov : EDHItem::Grenade, 1));
	if (FMath::FRand() < 0.15f) Loot.Add(FDHItemStack(EDHItem::WeaponM4A4, 1));
	ADHLootContainer::SpawnBag(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 70.f), Loot);
}

void ADHBandit::PayKiller(AController* Killer, bool bHead)
{
	if (ADHPlayerState* PS = Killer->GetPlayerState<ADHPlayerState>())
	{
		const int32 Paid = PS->AddCash(bHead ? 100 : 70, true);
		const int32 XP = bHead ? 55 : 45;
		PS->AddXP(XP);
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(Killer))
		{
			PC->ClientReward(Paid, XP, bHead);
		}
	}
}

// ============================================================================
// Looter
// ============================================================================

namespace
{
	/** Nothing overhead: a container out in the open, not in a building (looters keep to the streets). */
	bool IsInTheOpen(const UWorld* World, const ADHLootContainer* C)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHLooterOpen), false, C);
		const FVector From = C->GetActorLocation() + FVector(0.f, 0.f, 60.f);
		return !World->LineTraceTestByChannel(From, From + FVector(0.f, 0.f, 2500.f), ECC_Visibility, Params);
	}

	bool IsDown(const AActor* A)
	{
		if (const ADHCharacter* C = Cast<ADHCharacter>(A)) return C->bDead;
		if (const ADHZombie* Z = Cast<ADHZombie>(A)) return Z->bDead;
		if (const ADHNPC* N = Cast<ADHNPC>(A)) return N->bDead;
		return A == nullptr;
	}

	constexpr float LooterHealth = 100.f;
	constexpr float LooterFleeHealth = 40.f;
}

ADHLooter::ADHLooter()
{
	Kind = EDHNPCKind::Looter;
	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);
	BodyBox->InitCapsuleSize(30.f, 78.f);
	BodyBox->SetRelativeLocation(FVector(0.f, 0.f, -6.f));
	Health = LooterHealth;
	Held = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Held"));
	Held->SetupAttachment(GetMesh());
	Held->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Held->SetCastShadow(true);
}

void ADHLooter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHLooter, bFighting);
	DOREPLIFETIME(ADHLooter, bResting);
}

USkeletalMesh* ADHLooter::PickBody(FRandomStream& Rng) const
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	return Art->LooterBodies.Num() > 0 ? DHAssets::Load(Art->LooterBodies[Rng.RandHelper(Art->LooterBodies.Num())]) : Super::PickBody(Rng);
}

void ADHLooter::BeginPlay()
{
	Super::BeginPlay();
	// the weapon in its hand (the same on every machine, like the gear)
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (Art->LooterWeapons.Num() > 0)
	{
		FRandomStream Rng(GetTypeHash(GetName()) * 7 + 3);
		const FDHHeldItem& Weapon = Art->LooterWeapons[Rng.RandHelper(Art->LooterWeapons.Num())];
		if (UStaticMesh* WeaponMesh = DHAssets::Load(Weapon.Mesh))
		{
			Held->SetStaticMesh(WeaponMesh);
			Held->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Weapon.Socket);
			Held->SetRelativeTransform(Weapon.Offset);
		}
		WeaponItem = Weapon.Item;
	}
	if (Camp.IsNearlyZero())
	{
		Camp = GetActorLocation();
	}
	const float A = FMath::FRandRange(0.f, 2.f * PI);
	HomeSpot = Camp + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * FMath::FRandRange(280.f, 480.f);
	NextRaid = GetWorld()->GetTimeSeconds() + FMath::FRandRange(4.f, 30.f);
}

void ADHLooter::SetHeldOffset(const FTransform& Offset)
{
	Held->SetRelativeTransform(Offset);
}

void ADHLooter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	if (UDHNPCAnimInstance* Anim = NPCAnim())
	{
		Anim->bCombat = bFighting;
		Anim->bAltIdle = bResting;
	}
	if (HasAuthority() && bResting)
	{
		// sitting by the fire, facing it
		const FRotator Want(0.f, (Camp - GetActorLocation()).Rotation().Yaw, 0.f);
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Want, DeltaSeconds, 3.f));
	}
}

bool ADHLooter::IsDaylight() const
{
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	return !GS || GS->Phase == EDHPhase::Day;
}

void ADHLooter::HearNoise(const FVector& Location)
{
	if (!bDead && FVector::Dist(Location, GetActorLocation()) < 3500.f)
	{
		AlertUntil = GetWorld()->GetTimeSeconds() + 12.f; // looks harder for whoever is about
	}
}

void ADHLooter::OnHurt(AActor* From)
{
	const float Now = GetWorld()->GetTimeSeconds();
	AlertUntil = Now + 15.f;
	if (Health < LooterFleeHealth)
	{
		FleeFrom = From ? From->GetActorLocation() : GetActorLocation() - GetActorForwardVector() * 500.f;
		FleeUntil = Now + FMath::FRandRange(8.f, 11.f);
		SetState(EState::Flee, Now);
		return;
	}
	if (From && State != EState::Flee && (From->IsA<ADHCharacter>() || From->IsA<ADHZombie>()))
	{
		Target = From;
		LastSeenTime = Now;
		if (State != EState::Fight)
		{
			SetState(EState::Fight, Now);
		}
	}
}

void ADHLooter::SetState(EState NewState, float Now)
{
	State = NewState;
	StateSince = Now;
	BestDist = 1e9f;
	ProgressCheck = Now + 5.f;
	Stalls = 0;
	bFighting = NewState == EState::Fight;
	bResting = false;
	FaceTarget = nullptr;
	GetCharacterMovement()->bOrientRotationToMovement = true;
}

void ADHLooter::Resume(float Now)
{
	Target = nullptr;
	if (IsDaylight() && Searched < TripSize && Carried.Num() < 8)
	{
		SetState(EState::Raid, Now);
	}
	else
	{
		SetState(EState::Return, Now);
	}
}

AActor* ADHLooter::FindThreat(float& OutDist, int32& OutInfected) const
{
	const FVector MyLoc = GetActorLocation();
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const float Sense = (GS ? GS->SenseFactor() : 1.f) * (GetWorld()->GetTimeSeconds() < AlertUntil ? 1.6f : 1.f);
	AActor* Best = nullptr;
	float BestD = 1e9f;
	// survivors who come close (crouching ones much closer)
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		const float Range = (It->bIsCrouched ? 700.f : 1500.f) * Sense;
		if (D < BestD && (D < 300.f || (D < Range && CanSee(*It))))
		{
			Best = *It;
			BestD = D;
		}
	}
	// the infected right by them
	OutInfected = 0;
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(GetWorld()))
	{
		Director->ForEachNearbyZombie(MyLoc, 1300.f, [&](ADHZombie* Z)
		{
			if (Z->bDead) return;
			++OutInfected;
			const float D = FVector::Dist(MyLoc, Z->GetActorLocation());
			if (D < 800.f && D * 1.2f < BestD && (D < 350.f || CanSee(Z)))
			{
				Best = Z;
				BestD = D * 1.2f;
			}
		});
	}
	OutDist = BestD;
	return Best;
}

ADHLootContainer* ADHLooter::PickContainer() const
{
	const FVector MyLoc = GetActorLocation();
	TArray<const ADHLootContainer*, TInlineAllocator<16>> Claimed;
	for (TActorIterator<ADHLooter> It(GetWorld()); It; ++It)
	{
		if (*It != this && !It->bDead && It->GetGoal())
		{
			Claimed.Add(It->GetGoal());
		}
	}
	const ADHHordeDirector* Director = ADHHordeDirector::Get(GetWorld());
	struct FOption { ADHLootContainer* C; float Score; };
	TArray<FOption> Options;
	for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
	{
		ADHLootContainer* C = *It;
		if (C->bEmpty || C->Kind == EDHContainer::Bag || Claimed.Contains(C) || GaveUp.Contains(C) || C->GetActorLocation().Z > 120.f)
		{
			continue;
		}
		const bool bDrop = C->Kind == EDHContainer::Airdrop;
		if (bDrop && !CastChecked<ADHAirdrop>(C)->bLanded)
		{
			continue;
		}
		// within reach of home, and not in a camp (that is where the loot goes)
		if (FVector::Dist2D(C->GetActorLocation(), Camp) > (bDrop ? 30000.f : 20000.f))
		{
			continue;
		}
		bool bInCamp = false;
		if (Director)
		{
			for (const FTransform& Other : Director->GetCamps())
			{
				bInCamp |= FVector::Dist2D(Other.GetLocation(), C->GetActorLocation()) < 2500.f;
			}
		}
		if (bInCamp)
		{
			continue;
		}
		// the closest, give or take; the supply drop and guns and ammo are worth a longer walk
		float Score = FVector::Dist2D(C->GetActorLocation(), MyLoc) * FMath::FRandRange(0.7f, 1.3f);
		Score -= bDrop ? 8000.f : (C->Kind == EDHContainer::AmmoCache || C->Kind == EDHContainer::Military ? 1500.f : 0.f);
		Options.Add({ C, Score });
	}
	Options.Sort([](const FOption& A, const FOption& B) { return A.Score < B.Score; });
	for (int32 i = 0; i < FMath::Min(Options.Num(), 8); ++i)
	{
		if (IsInTheOpen(GetWorld(), Options[i].C))
		{
			return Options[i].C;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("DHTest looter: %s finds nothing to loot (%d in reach, none in the open)"), *GetName(), Options.Num());
	return nullptr;
}

bool ADHLooter::MoveTo(const FVector& Spot, float Radius, float Speed, float Now)
{
	const FVector MyLoc = GetActorLocation();
	const float D = FVector::Dist2D(Spot, MyLoc);
	if (D <= Radius)
	{
		DesiredSpeed = 0.f;
		MoveDir = FVector::ZeroVector;
		return true;
	}
	FVector Desired = (Spot - MyLoc).GetSafeNormal2D();
	// not getting any closer: a detour to one side for a moment
	if (D < BestDist - 120.f)
	{
		BestDist = D;
		ProgressCheck = Now + 5.f;
		Stalls = 0;
	}
	else if (Now >= ProgressCheck)
	{
		++Stalls;
		ProgressCheck = Now + 4.f;
		AvoidDir = Desired.RotateAngleAxis(FMath::RandBool() ? 90.f : -90.f, FVector::UpVector);
		AvoidUntil = Now + 1.6f;
	}
	SteerAround(Desired, Speed > 300.f ? 320.f : 240.f);
	MoveDir = Desired;
	DesiredSpeed = Speed;
	return false;
}

void ADHLooter::Think(float Now)
{
	const FVector MyLoc = GetActorLocation();
	const FDHNPCVisual& V = Visual();
	float ThreatDist = 0.f;
	int32 Infected = 0;
	AActor* Threat = FindThreat(ThreatDist, Infected);

	// outnumbered by the infected or badly hurt: run for it; anyone else close: fight
	if (State != EState::Flee && (Infected >= 3 || (Threat && Health < LooterFleeHealth)))
	{
		FleeFrom = Threat ? Threat->GetActorLocation() : MyLoc;
		FleeUntil = Now + FMath::FRandRange(7.f, 10.f);
		SetState(EState::Flee, Now);
	}
	else if (Threat && State != EState::Flee && State != EState::Fight)
	{
		Target = Threat;
		LastSeenTime = Now;
		MulticastAction(3, 1.f);
		SetState(EState::Fight, Now);
		UE_LOG(LogTemp, Log, TEXT("DHTest looter: %s goes for %s"), *GetName(), *Threat->GetName());
	}

	switch (State)
	{
	case EState::Fight:
	{
		AActor* T = Target.Get();
		if (T && T == Threat)
		{
			LastSeenTime = Now;
		}
		else if (Threat && (!T || IsDown(T)))
		{
			Target = Threat; // the next one
			T = Threat;
			LastSeenTime = Now;
		}
		if (!T || IsDown(T) || Now - LastSeenTime > 6.f || FVector::Dist2D(T->GetActorLocation(), Camp) > 14000.f)
		{
			Resume(Now);
			break;
		}
		const FVector To = T->GetActorLocation() - MyLoc;
		const float D = To.Size2D();
		const bool bClose = D < 450.f;
		GetCharacterMovement()->bOrientRotationToMovement = !bClose;
		FaceTarget = bClose ? T : nullptr;
		if (D < 165.f && FMath::Abs(To.Z) < 150.f)
		{
			DesiredSpeed = 0.f;
			MoveDir = FVector::ZeroVector;
			if (Now >= NextSwing)
			{
				NextSwing = Now + FMath::FRandRange(1.3f, 1.7f);
				MulticastAction(0, 1.f);
				GetWorldTimerManager().SetTimer(SwingTimer, this, &ADHLooter::LandSwing, 0.38f, false);
			}
		}
		else
		{
			FVector Desired = To.GetSafeNormal2D();
			SteerAround(Desired, 260.f);
			MoveDir = Desired;
			DesiredSpeed = V.RunSpeed;
		}
		NextThink = Now + 0.1f;
		break;
	}
	case EState::Flee:
	{
		// away from the danger, homewards if home is not that way
		FVector Away = (MyLoc - FleeFrom).GetSafeNormal2D();
		const FVector ToCamp = (Camp - MyLoc).GetSafeNormal2D();
		if (FVector::DotProduct(Away, ToCamp) > -0.2f)
		{
			Away = (Away + ToCamp * 0.8f).GetSafeNormal2D();
		}
		SteerAround(Away, 350.f);
		MoveDir = Away;
		DesiredSpeed = V.RunSpeed * 1.25f;
		if (Now >= FleeUntil)
		{
			Target = nullptr;
			SetState(EState::Return, Now);
		}
		break;
	}
	case EState::Raid:
	{
		if (!IsDaylight())
		{
			SetState(EState::Return, Now);
			break;
		}
		ADHLootContainer* C = Goal.Get();
		if (!C || C->bEmpty || Stalls >= 3)
		{
			if (C && Stalls >= 3)
			{
				GaveUp.Add(C); // cannot get there
			}
			C = PickContainer();
			Goal = C;
			BestDist = 1e9f;
			ProgressCheck = Now + 5.f;
			Stalls = 0;
			if (!C)
			{
				SetState(EState::Return, Now);
				break;
			}
			UE_LOG(LogTemp, Log, TEXT("DHTest looter: %s heads for %s at %s"), *GetName(), *C->GetLabel(), *C->GetActorLocation().ToString());
		}
		const float D = FVector::Dist2D(C->GetActorLocation(), MyLoc);
		if (MoveTo(C->GetActorLocation(), 150.f, D > 2000.f ? V.RunSpeed : V.WalkSpeed, Now))
		{
			// there: crouch down and go through it (car trunks standing)
			SetState(EState::Search, Now);
			SearchUntil = Now + 2.3f;
			FaceTarget = C;
			GetCharacterMovement()->bOrientRotationToMovement = false;
			MulticastAction(C->Kind == EDHContainer::CarTrunk || C->Kind == EDHContainer::Dumpster ? 5 : 4, 1.f);
		}
		break;
	}
	case EState::Search:
	{
		DesiredSpeed = 0.f;
		MoveDir = FVector::ZeroVector;
		ADHLootContainer* C = Goal.Get();
		if (!C || C->bEmpty)
		{
			Goal = nullptr; // somebody was quicker
			Resume(Now);
		}
		else if (Now >= SearchUntil)
		{
			const TArray<FDHItemStack> Taken = C->TakeAll();
			Carried.Append(Taken);
			UE_LOG(LogTemp, Log, TEXT("DHTest looter: %s ransacked %s at %s (%d stacks, carrying %d)"), *GetName(), *C->GetLabel(), *C->GetActorLocation().ToString(), Taken.Num(), Carried.Num());
			Goal = nullptr;
			++Searched;
			Resume(Now);
		}
		break;
	}
	case EState::Return:
	{
		const float D = FVector::Dist2D(HomeSpot, MyLoc);
		if (MoveTo(HomeSpot, 120.f, D > 2000.f ? V.RunSpeed : V.WalkSpeed, Now))
		{
			Deposit();
			Searched = 0;
			TripSize = FMath::RandRange(2, 3);
			NextRaid = Now + FMath::FRandRange(30.f, 70.f);
			SetState(EState::Home, Now);
		}
		break;
	}
	case EState::Home:
	default:
	{
		if (FVector::Dist2D(HomeSpot, MyLoc) > 220.f)
		{
			MoveTo(HomeSpot, 120.f, V.WalkSpeed, Now);
			bResting = false;
		}
		else
		{
			DesiredSpeed = 0.f;
			MoveDir = FVector::ZeroVector;
			bResting = true;
			Health = FMath::Min(LooterHealth, Health + 0.5f); // mends by the fire
		}
		if (IsDaylight() && Now >= NextRaid)
		{
			Goal = nullptr;
			SetState(EState::Raid, Now);
		}
		break;
	}
	}
}

void ADHLooter::LandSwing()
{
	AActor* T = Target.Get();
	if (bDead || !T || State != EState::Fight || IsDown(T))
	{
		return;
	}
	const FVector To = T->GetActorLocation() - GetActorLocation();
	if (To.Size2D() > 240.f || FMath::Abs(To.Z) > 160.f || FVector::DotProduct(To.GetSafeNormal2D(), GetActorForwardVector()) < 0.2f)
	{
		return; // stepped out of reach
	}
	const float Damage = T->IsA<ADHZombie>() ? 45.f : (T->IsA<ADHCharacter>() ? 15.f : 25.f);
	UGameplayStatics::ApplyDamage(T, Damage, GetController(), this, UDHMeleeDamage::StaticClass());
	MulticastHitSound();
}

void ADHLooter::MulticastHitSound_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->LooterHitSound), GetActorLocation() + GetActorForwardVector() * 100.f, 1800.f, 1.f);
	}
}

void ADHLooter::PlayActionLocal(uint8 Which, float Rate)
{
	UDHNPCAnimInstance* Anim = NPCAnim();
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (Which == 0 && Anim)
	{
		// a swing: one of the swings, and the swoosh
		const TArray<TSoftObjectPtr<UAnimSequence>>& Swings = Art->LooterAttacks;
		Anim->PlayAction(Swings.Num() > 0 ? DHAssets::Load(Swings[FMath::RandRange(0, Swings.Num() - 1)]) : DHAssets::Load(Art->Looter.Attack), Rate, 0.06f, 0.2f);
		DHAssets::PlaySound3D(this, DHAssets::Load(Art->Looter.AttackSound), GetActorLocation(), 1500.f, 1.f);
		return;
	}
	if ((Which == 4 || Which == 5) && Anim)
	{
		Anim->PlayAction(DHAssets::Load(Which == 4 ? Art->LooterSearch : Art->LooterSearchHigh), Rate, 0.2f, 0.3f);
		return;
	}
	Super::PlayActionLocal(Which, Rate);
}

void ADHLooter::Deposit()
{
	if (Carried.Num() == 0)
	{
		return;
	}
	// into one of the camp's stashes
	TArray<ADHLootContainer*, TInlineAllocator<8>> Stashes;
	for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
	{
		if (It->Kind == EDHContainer::Stash && FVector::Dist2D(It->GetActorLocation(), Camp) < 2200.f)
		{
			Stashes.Add(*It);
		}
	}
	if (Stashes.Num() > 0)
	{
		ADHLootContainer* Into = Stashes[FMath::RandRange(0, Stashes.Num() - 1)];
		Into->Stock(Carried);
		UE_LOG(LogTemp, Log, TEXT("DHTest looter: %s stocked a stash at camp %d with %d stacks"), *GetName(), CampIndex, Carried.Num());
		Carried.Reset();
	}
}

void ADHLooter::DropLoot()
{
	TArray<FDHItemStack> Loot = MoveTemp(Carried);
	Carried.Reset();
	Loot.Add(FDHItemStack(EDHItem::Cash, FMath::RandRange(5, 30)));
	if (FMath::FRand() < 0.35f) Loot.Add(FDHItemStack(FMath::RandBool() ? EDHItem::Food : EDHItem::Water, 1));
	if (FMath::FRand() < 0.3f) Loot.Add(FDHItemStack(EDHItem::Bandage, 1));
	if (FMath::FRand() < 0.3f) Loot.Add(FDHItemStack(EDHItem::Scrap, FMath::RandRange(1, 3)));
	if (WeaponItem != EDHItem::None && FMath::FRand() < 0.25f) Loot.Add(FDHItemStack(WeaponItem, 1));
	ADHLootContainer::SpawnBag(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 70.f), Loot);
}

void ADHLooter::PayKiller(AController* Killer, bool bHead)
{
	if (ADHPlayerState* PS = Killer->GetPlayerState<ADHPlayerState>())
	{
		const int32 Paid = PS->AddCash(bHead ? 50 : 35);
		const int32 XP = bHead ? 40 : 30;
		PS->AddXP(XP);
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(Killer))
		{
			PC->ClientReward(Paid, XP, bHead);
		}
	}
}
