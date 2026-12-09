#include "DHZombie.h"

#include "DHBuildable.h"
#include "DHCharacter.h"
#include "DHGameMode.h"
#include "DHHordeDirector.h"
#include "DHInventoryComponent.h"
#include "DHSurvivalComponent.h"
#include "DHAssetSettings.h"

#include "Animation/AnimMontage.h"
#include "Materials/MaterialInstanceDynamic.h"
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

void ADHZombie::Init(EDHZombieType InType, bool bInHorde)
{
	Type = InType;
	bHorde = bInHorde;
	const int32 NumMeshes = UDHAssetSettings::Get()->ZombieMeshes.Num();
	MeshIndex = NumMeshes > 0 ? FMath::RandRange(0, NumMeshes - 1) : -1;
	switch (Type)
	{
	case EDHZombieType::Shambler: Health = 100.f; Damage = 15.f; MoveSpeed = FMath::FRandRange(170.f, 260.f); break;
	case EDHZombieType::Runner:   Health = 75.f;  Damage = 12.f; MoveSpeed = FMath::FRandRange(470.f, 580.f); break;
	case EDHZombieType::Brute:    Health = 450.f; Damage = 40.f; MoveSpeed = FMath::FRandRange(300.f, 360.f); break;
	}
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	ApplyVisuals();
}

void ADHZombie::OnRep_Type()
{
	ApplyVisuals();
}

void ADHZombie::ApplyVisuals()
{
	FLinearColor Skin(0.35f, 0.42f, 0.30f);
	FLinearColor Clothes(0.22f, 0.18f, 0.16f);
	float Size = 1.f;
	switch (Type)
	{
	case EDHZombieType::Shambler: Skin = FLinearColor(0.38f, 0.43f, 0.32f); Clothes = FLinearColor(0.25f, 0.20f, 0.18f); break;
	case EDHZombieType::Runner:   Skin = FLinearColor(0.50f, 0.32f, 0.28f); Clothes = FLinearColor(0.12f, 0.10f, 0.10f); Size = 0.92f; break;
	case EDHZombieType::Brute:    Skin = FLinearColor(0.30f, 0.30f, 0.25f); Clothes = FLinearColor(0.15f, 0.20f, 0.25f); Size = 1.35f; break;
	}
	SetActorScale3D(FVector(Size));

	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	USkeletalMesh* Model = Art->ZombieMeshes.IsValidIndex(MeshIndex) ? DHAssets::Load(Art->ZombieMeshes[MeshIndex]) : nullptr;
	bHasCustomMesh = Model != nullptr;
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
		// human models get a sickly paint (same on every machine: picked by zombie type)
		if (Art->ZombieTintParameter != NAME_None && Art->ZombieTints.Num() > 0)
		{
			const FLinearColor Tint = Art->ZombieTints[(int32)Type % Art->ZombieTints.Num()];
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
	DHAssets::Setup(BodyMesh, EDHShape::Cylinder, Clothes);
	DHAssets::Setup(HeadMesh, EDHShape::Sphere, Skin);
	DHAssets::Setup(ArmL, EDHShape::Cube, Skin);
	DHAssets::Setup(ArmR, EDHShape::Cube, Skin);
}

void ADHZombie::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}

	// growls (client side, only near the local player)
	if (GetNetMode() != NM_DedicatedServer && GetWorld()->GetTimeSeconds() > NextGrowlTime)
	{
		NextGrowlTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(4.f, 12.f);
		const TArray<TSoftObjectPtr<USoundBase>>& Growls = UDHAssetSettings::Get()->ZombieGrowls;
		APlayerController* LocalPC = GetWorld()->GetFirstPlayerController();
		APawn* LocalPawn = LocalPC ? LocalPC->GetPawn() : nullptr;
		if (Growls.Num() > 0 && LocalPawn && FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) < FMath::Square(2500.f))
		{
			DHAssets::PlaySound3D(this, DHAssets::Load(Growls[FMath::RandRange(0, Growls.Num() - 1)]), GetActorLocation(), 2500.f, 0.8f);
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

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextThinkTime)
	{
		Think();
	}

	if (!MoveDir.IsNearlyZero())
	{
		AddMovementInput(MoveDir, 1.f);
	}

	// Attack: players first, then whatever barricade is in our way
	if (Now >= NextAttackTime)
	{
		ADHCharacter* T = Target.Get();
		if (T && !T->bDead)
		{
			const FVector Delta = T->GetActorLocation() - GetActorLocation();
			if (Delta.Size2D() < 150.f * GetActorScale3D().X && FMath::Abs(Delta.Z) < 160.f)
			{
				NextAttackTime = Now + (Type == EDHZombieType::Runner ? 0.9f : 1.3f);
				UGameplayStatics::ApplyDamage(T, Damage, GetController(), this, UDamageType::StaticClass());
				MulticastAttackFX();
				if (!T->bDead)
				{
					if (FMath::FRand() < 0.25f) T->Survival->bBleeding = true;
					if (FMath::FRand() < 0.08f) T->Survival->bInfected = true;
				}
				return;
			}
		}
		if (AActor* Smash = SmashTarget.Get())
		{
			if (FVector::Dist2D(Smash->GetActorLocation(), GetActorLocation()) < 450.f)
			{
				NextAttackTime = Now + 1.2f;
				const float StructureDamage = Damage * (Type == EDHZombieType::Brute ? 3.f : 1.f);
				UGameplayStatics::ApplyDamage(Smash, StructureDamage, GetController(), this, UDamageType::StaticClass());
				MulticastAttackFX();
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
	const FVector End = Start + Dir * 140.f;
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

void ADHZombie::Think()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector MyLoc = GetActorLocation();

	// Find closest living survivor
	ADHCharacter* Best = nullptr;
	float BestDist = bHorde ? 1e9f : 3500.f;
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDead) continue;
		const float D = FVector::Dist(MyLoc, It->GetActorLocation());
		// ambient infected only notice you when close, crouching makes you quieter
		const float Sense = It->bIsCrouched ? 0.55f : 1.f;
		if (D * (bHorde ? 1.f : 1.f / Sense) < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	Target = Best;

	// Think less often when far away from everyone (keeps 200+ zombies cheap)
	NextThinkTime = Now + (BestDist > 6000.f ? 0.8f : 0.2f) + FMath::FRandRange(0.f, 0.1f);

	FVector Desired = FVector::ZeroVector;
	if (Best)
	{
		Desired = (Best->GetActorLocation() - MyLoc).GetSafeNormal2D();
		bHasNoise = false;
		GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	}
	else if (bHasNoise)
	{
		Desired = (NoiseLocation - MyLoc).GetSafeNormal2D();
		if (FVector::Dist2D(NoiseLocation, MyLoc) < 300.f) bHasNoise = false;
		GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	}
	else
	{
		if (FMath::FRand() < 0.05f)
		{
			WanderDir = FVector(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), 0.f).GetSafeNormal();
		}
		Desired = WanderDir;
		GetCharacterMovement()->MaxWalkSpeed = FMath::Min(MoveSpeed, 140.f);
	}

	// Separation from the pack
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		FVector Push = FVector::ZeroVector;
		Director->ForEachNearbyZombie(MyLoc, 140.f, [&](ADHZombie* Other)
		{
			if (Other != this)
			{
				const FVector Away = (MyLoc - Other->GetActorLocation());
				const float D = FMath::Max(Away.Size2D(), 1.f);
				Push += Away.GetSafeNormal2D() * (1.f - D / 140.f);
			}
		});
		Desired = (Desired + Push * 0.8f).GetSafeNormal2D();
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
			if (GetCharacterMovement()->IsMovingOnGround() && FMath::FRand() < 0.15f)
			{
				Jump(); // climb small obstacles / cars
			}
		}
	}
	MoveDir = Desired;

	// stuck detection
	if (FVector::DistSquared2D(LastPos, MyLoc) < FMath::Square(15.f) && !MoveDir.IsNearlyZero() && !SmashTarget.IsValid())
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
			PlayAnimMontage(Montage);
		}
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ZombieAttackSound), GetActorLocation(), 2000.f);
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
	const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	Health -= Applied;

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
		GM->OnZombieKilled(Killer);
	}
	// small chance to drop building scrap directly into the killer's pockets
	if (Killer)
	{
		if (ADHCharacter* KC = Cast<ADHCharacter>(Killer->GetPawn()))
		{
			if (FMath::FRand() < 0.3f)
			{
				KC->Inventory->Add(EDHItem::Scrap, 1);
			}
		}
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
	if (bHasCustomMesh && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
		return;
	}
	// topple over
	BodyMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -72.f), FRotator(90.f, 0.f, 0.f));
	HeadMesh->SetRelativeLocation(FVector(90.f, 0.f, -72.f));
	ArmL->SetRelativeLocation(FVector(40.f, -30.f, -80.f));
	ArmR->SetRelativeLocation(FVector(40.f, 30.f, -80.f));
}
