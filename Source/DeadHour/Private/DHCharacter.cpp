#include "DHCharacter.h"
#include "DHStats.h"
#include "DHInputDevice.h"

#include "DHSurvivalComponent.h"
#include "DHInventoryComponent.h"
#include "DHLootContainer.h"
#include "DHBuildable.h"
#include "DHZombie.h"
#include "DHNPC.h"
#include "DHGameMode.h"
#include "DHGameState.h"
#include "DHPlayerController.h"
#include "DHHordeDirector.h"
#include "DHTracer.h"
#include "DHAssetSettings.h"
#include "DHEffects.h"
#include "DHWorkbench.h"
#include "DHHUD.h"
#include "DHMenu.h"
#include "DHFPAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMeshSocket.h"
#include "DHTrader.h"
#include "DHProjectile.h"
#include "DHPlayerState.h"
#include "DHDamageTypes.h"
#include "DHThrowables.h"
#include "DHArena.h"

#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	bool IsActorDead(AActor* Actor)
	{
		if (const ADHCharacter* C = Cast<ADHCharacter>(Actor)) return C->bDead;
		if (const ADHZombie* Z = Cast<ADHZombie>(Actor))       return Z->bDead;
		if (const ADHNPC* N = Cast<ADHNPC>(Actor))             return N->bDead;
		return false;
	}

	const FVector HipOffset(28.f, 14.f, -16.f);
	const FVector AdsOffset(22.f, 0.f, -7.5f);

	/** Parts a weapon comes with (the SMG-90 has its sight built into the frame, the DMR ships with a prism). */
	FDHWeaponMods FactoryMods(EDHWeaponId Id)
	{
		FDHWeaponMods M;
		M.Skin = DHData::FactorySkin(Id);
		if (Id == EDHWeaponId::P90 || Id == EDHWeaponId::Arc)
		{
			M.Optic = EDHMod::RedDot;
		}
		else if (Id == EDHWeaponId::DMR)
		{
			M.Optic = EDHMod::PrismScope;
		}
		else if (Id == EDHWeaponId::M4A4)
		{
			M.Optic = EDHMod::RedDot;
		}
		return M;
	}
}

ADHCharacter::ADHCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(38.f, 92.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxWalkSpeedCrouched = 230.f;
	Move->NavAgentProps.bCanCrouch = true;
	Move->JumpZVelocity = 470.f;
	Move->AirControl = 0.35f;
	Move->GroundFriction = 8.f;
	Move->BrakingDecelerationWalking = 2400.f;
	Move->MaxStepHeight = 50.f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 66.f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(HipFov);

	WeaponRoot = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponRoot"));
	WeaponRoot->SetupAttachment(Camera);
	WeaponRoot->SetRelativeLocation(HipOffset);

	auto MakeGunPart = [this](const TCHAR* Name) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(WeaponRoot);
		C->SetOnlyOwnerSee(true);
		DHAssets::MakeVisualOnly(C);
		return C;
	};
	GunBody = MakeGunPart(TEXT("GunBody"));
	GunBarrel = MakeGunPart(TEXT("GunBarrel"));
	GunMag = MakeGunPart(TEXT("GunMag"));
	GunSight = MakeGunPart(TEXT("GunSight"));

	MuzzleLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleLight"));
	MuzzleLight->SetupAttachment(WeaponRoot);
	MuzzleLight->SetRelativeLocation(FVector(60.f, 0.f, 0.f));
	MuzzleLight->SetIntensity(0.f);
	MuzzleLight->SetAttenuationRadius(700.f);
	MuzzleLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.35f));
	MuzzleLight->SetCastShadows(false);

	Flashlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Flashlight"));
	Flashlight->SetupAttachment(Camera);
	Flashlight->SetRelativeLocation(FVector(10.f, 18.f, -10.f));
	Flashlight->SetIntensity(0.f);
	Flashlight->SetInnerConeAngle(12.f);
	Flashlight->SetOuterConeAngle(30.f);
	Flashlight->SetAttenuationRadius(3500.f);
	Flashlight->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
	Flashlight->SetCastShadows(false);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -17.f));
	BodyMesh->SetRelativeScale3D(FVector(0.62f, 0.62f, 1.5f));
	BodyMesh->SetOwnerNoSee(true);
	DHAssets::MakeHitbox(BodyMesh);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 74.f));
	HeadMesh->SetRelativeScale3D(FVector(0.34f));
	HeadMesh->SetOwnerNoSee(true);
	HeadMesh->ComponentTags.Add(TEXT("Head"));
	DHAssets::MakeHitbox(HeadMesh);

	ThirdPersonGun = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ThirdPersonGun"));
	ThirdPersonGun->SetupAttachment(GetCapsuleComponent());
	ThirdPersonGun->SetRelativeLocation(FVector(40.f, 22.f, 30.f));
	ThirdPersonGun->SetRelativeScale3D(FVector(0.7f, 0.08f, 0.12f));
	ThirdPersonGun->SetOwnerNoSee(true);
	DHAssets::MakeVisualOnly(ThirdPersonGun);

	BuildGhost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BuildGhost"));
	BuildGhost->SetupAttachment(GetCapsuleComponent());
	BuildGhost->SetUsingAbsoluteLocation(true);
	BuildGhost->SetUsingAbsoluteRotation(true);
	BuildGhost->SetUsingAbsoluteScale(true);
	BuildGhost->SetOnlyOwnerSee(true);
	BuildGhost->SetHiddenInGame(true);
	DHAssets::MakeVisualOnly(BuildGhost);

	// Optional real art (Project Settings > Dead Hour Assets)
	GetMesh()->SetOwnerNoSee(true);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	FPWeaponStatic = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FPWeaponStatic"));
	FPWeaponStatic->SetupAttachment(WeaponRoot);
	FPWeaponStatic->SetOnlyOwnerSee(true);
	DHAssets::MakeVisualOnly(FPWeaponStatic);
	FPWeaponStatic->SetVisibility(false);

	FPWeaponSkeletal = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPWeaponSkeletal"));
	FPWeaponSkeletal->SetupAttachment(WeaponRoot);
	FPWeaponSkeletal->SetOnlyOwnerSee(true);
	FPWeaponSkeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPWeaponSkeletal->SetCastShadow(false);
	FPWeaponSkeletal->SetVisibility(false);

	TPWeaponStatic = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TPWeaponStatic"));
	TPWeaponStatic->SetupAttachment(GetMesh());
	TPWeaponStatic->SetOwnerNoSee(true);
	DHAssets::MakeVisualOnly(TPWeaponStatic);
	TPWeaponStatic->SetVisibility(false);

	FPArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FPArms"));
	FPArms->SetupAttachment(WeaponRoot);
	FPArms->SetOnlyOwnerSee(true);
	FPArms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FPArms->SetCastShadow(false);
	FPArms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	FPArms->SetVisibility(false);

	FPMelee = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FPMelee"));
	FPMelee->SetupAttachment(FPArms);
	FPMelee->SetOnlyOwnerSee(true);
	DHAssets::MakeVisualOnly(FPMelee);
	FPMelee->SetCastShadow(false);
	FPMelee->SetVisibility(false);

	TPWeaponSkeletal = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("TPWeaponSkeletal"));
	TPWeaponSkeletal->SetupAttachment(GetMesh());
	TPWeaponSkeletal->SetOwnerNoSee(true);
	TPWeaponSkeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TPWeaponSkeletal->SetVisibility(false);

	for (int32 i = 0; i < 3; ++i)
	{
		FPAttach[i] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("FPAttach%d"), i));
		FPAttach[i]->SetupAttachment(WeaponRoot);
		FPAttach[i]->SetOnlyOwnerSee(true);
		DHAssets::MakeVisualOnly(FPAttach[i]);
		FPAttach[i]->SetVisibility(false);

		TPAttach[i] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("TPAttach%d"), i));
		TPAttach[i]->SetupAttachment(GetMesh());
		TPAttach[i]->SetOwnerNoSee(true);
		DHAssets::MakeVisualOnly(TPAttach[i]);
		TPAttach[i]->SetVisibility(false);
	}

	Survival = CreateDefaultSubobject<UDHSurvivalComponent>(TEXT("Survival"));
	Inventory = CreateDefaultSubobject<UDHInventoryComponent>(TEXT("Inventory"));

	Slots[0] = EDHWeaponId::None;
	Slots[1] = EDHWeaponId::None;
	MagAmmo[0] = 0;
	MagAmmo[1] = 0;
}

void ADHCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	DHAssets::Setup(BodyMesh, EDHShape::Cylinder, FLinearColor(0.18f, 0.22f, 0.14f));
	DHAssets::Setup(HeadMesh, EDHShape::Sphere, FLinearColor(0.75f, 0.58f, 0.45f));
	DHAssets::Setup(ThirdPersonGun, EDHShape::Cube, FLinearColor(0.05f, 0.05f, 0.05f));
	DHAssets::Setup(GunBody, EDHShape::Cube, FLinearColor::Black);
	DHAssets::Setup(GunBarrel, EDHShape::Cylinder, FLinearColor(0.03f, 0.03f, 0.03f));
	DHAssets::Setup(GunMag, EDHShape::Cube, FLinearColor(0.08f, 0.08f, 0.08f));
	DHAssets::Setup(GunSight, EDHShape::Cube, FLinearColor(0.02f, 0.02f, 0.02f));
	DHAssets::Setup(BuildGhost, EDHShape::Cube, FLinearColor(0.f, 1.f, 0.f));
	ApplyCharacterArt();
	ApplyWeaponVisuals();
}

void ADHCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHCharacter, Slots);
	DOREPLIFETIME_CONDITION(ADHCharacter, MagAmmo, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ADHCharacter, MeleeItem, COND_OwnerOnly);
	DOREPLIFETIME(ADHCharacter, Mods);
	DOREPLIFETIME(ADHCharacter, ActiveSlot);
	DOREPLIFETIME(ADHCharacter, bReloading);
	DOREPLIFETIME_CONDITION(ADHCharacter, bSprinting, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ADHCharacter, bAiming, COND_SkipOwner);
	DOREPLIFETIME(ADHCharacter, bFlashlightOn);
	DOREPLIFETIME(ADHCharacter, bDead);
	DOREPLIFETIME(ADHCharacter, Boosts);
	DOREPLIFETIME(ADHCharacter, bDowned);
	DOREPLIFETIME(ADHCharacter, DownHealth);
	DOREPLIFETIME(ADHCharacter, DownCount);
	DOREPLIFETIME(ADHCharacter, Reviver);
	DOREPLIFETIME(ADHCharacter, ReviveStart);
}

// ============================================================================
// Input
// ============================================================================

void ADHCharacter::SetupPlayerInputComponent(UInputComponent* PIC)
{
	Super::SetupPlayerInputComponent(PIC);

	PIC->BindAxis(TEXT("MoveForward"), this, &ADHCharacter::MoveForward);
	PIC->BindAxis(TEXT("MoveRight"), this, &ADHCharacter::MoveRight);
	PIC->BindAxis(TEXT("TurnMouse"), this, &ADHCharacter::TurnMouse);
	PIC->BindAxis(TEXT("LookUpMouse"), this, &ADHCharacter::LookUpMouse);
	PIC->BindAxis(TEXT("TurnRate"), this, &ADHCharacter::TurnRate);
	PIC->BindAxis(TEXT("LookUpRate"), this, &ADHCharacter::LookUpRate);

	PIC->BindAction(TEXT("Jump"), IE_Pressed, this, &ADHCharacter::JumpPressed);
	PIC->BindAction(TEXT("Jump"), IE_Released, this, &ADHCharacter::JumpReleased);
	PIC->BindAction(TEXT("Sprint"), IE_Pressed, this, &ADHCharacter::SprintPressed);
	PIC->BindAction(TEXT("Sprint"), IE_Released, this, &ADHCharacter::SprintReleased);
	PIC->BindAction(TEXT("Crouch"), IE_Pressed, this, &ADHCharacter::CrouchPressed);
	PIC->BindAction(TEXT("Fire"), IE_Pressed, this, &ADHCharacter::FirePressed);
	PIC->BindAction(TEXT("Fire"), IE_Released, this, &ADHCharacter::FireReleased);
	PIC->BindAction(TEXT("Aim"), IE_Pressed, this, &ADHCharacter::AimPressed);
	PIC->BindAction(TEXT("Aim"), IE_Released, this, &ADHCharacter::AimReleased);
	PIC->BindAction(TEXT("Reload"), IE_Pressed, this, &ADHCharacter::ReloadPressed);
	PIC->BindAction(TEXT("Interact"), IE_Pressed, this, &ADHCharacter::InteractPressed);
	PIC->BindAction(TEXT("Melee"), IE_Pressed, this, &ADHCharacter::MeleePressed);
	PIC->BindAction(TEXT("Weapon1"), IE_Pressed, this, &ADHCharacter::SelectSlot0);
	PIC->BindAction(TEXT("Weapon2"), IE_Pressed, this, &ADHCharacter::SelectSlot1);
	PIC->BindAction(TEXT("SwapWeapon"), IE_Pressed, this, &ADHCharacter::SwapWeapon);
	PIC->BindAction(TEXT("CycleSpare"), IE_Pressed, this, &ADHCharacter::CycleSpareWeapon);
	PIC->BindAction(TEXT("BuildMode"), IE_Pressed, this, &ADHCharacter::ToggleBuildMode);
	PIC->BindAction(TEXT("BuildNext"), IE_Pressed, this, &ADHCharacter::NextBuildPiece);
	PIC->BindAction(TEXT("BuildRotate"), IE_Pressed, this, &ADHCharacter::RotateBuildPiece);
	PIC->BindAction(TEXT("Flashlight"), IE_Pressed, this, &ADHCharacter::ToggleFlashlight);
	PIC->BindAction(TEXT("Eat"), IE_Pressed, this, &ADHCharacter::UseFood);
	PIC->BindAction(TEXT("Drink"), IE_Pressed, this, &ADHCharacter::UseWater);
	PIC->BindAction(TEXT("Bandage"), IE_Pressed, this, &ADHCharacter::UseBandage);
	PIC->BindAction(TEXT("Medkit"), IE_Pressed, this, &ADHCharacter::UseMedkit);
	PIC->BindAction(TEXT("Antibiotics"), IE_Pressed, this, &ADHCharacter::UseAntibiotics);
	PIC->BindAction(TEXT("CloseMenu"), IE_Pressed, this, &ADHCharacter::CloseMenuPressed);
	PIC->BindAction(TEXT("Grenade"), IE_Pressed, this, &ADHCharacter::ThrowGrenade);
	// N gets you ready; the gamepad VIEW button opens inventory / map (holding it gets you ready)
	PIC->BindKey(EKeys::N, IE_Pressed, this, &ADHCharacter::ReadyPressed);
	PIC->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &ADHCharacter::ViewPressed);
	PIC->BindKey(EKeys::Gamepad_Special_Left, IE_Released, this, &ADHCharacter::ViewReleased);
	PIC->BindKey(EKeys::I, IE_Pressed, this, &ADHCharacter::ToggleInventory);
	PIC->BindKey(EKeys::M, IE_Pressed, this, &ADHCharacter::ToggleMap);
	PIC->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &ADHCharacter::PadUp);
	PIC->BindKey(EKeys::Gamepad_DPad_Down, IE_Pressed, this, &ADHCharacter::PadDown);
	PIC->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &ADHCharacter::PadLeft);
	PIC->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &ADHCharacter::PadRight);
	PIC->BindAction(TEXT("Perks"), IE_Pressed, this, &ADHCharacter::PerksPressed);
	// base: craft tab, build menu pages, mouse wheel picks the piece in build mode
	PIC->BindKey(EKeys::K, IE_Pressed, this, &ADHCharacter::ToggleCraft);
	// H: which throwable the grenade key throws
	PIC->BindKey(EKeys::H, IE_Pressed, this, &ADHCharacter::CycleThrowable);
	PIC->BindKey(EKeys::X, IE_Pressed, this, &ADHCharacter::BuildCategoryKey);
	PIC->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ADHCharacter::MouseWheelUp);
	PIC->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ADHCharacter::MouseWheelDown);
	// gamepad extras (DefaultInput.ini maps d-pad left to BuildRotate, this adds supplies outside build mode)
	PIC->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &ADHCharacter::UseSuppliesPad);
}

void ADHCharacter::MoveForward(float Value)
{
	ForwardInput = Value;
	if (Screen != EDHScreen::None)
	{
		const bool bHeld = FMath::Abs(Value) > 0.5f;
		if (bHeld && !bNavHeldY) ScreenStep(0, Value > 0.f ? -1 : 1); // forward = up the grid
		bNavHeldY = bHeld;
		ForwardInput = 0.f;
		return;
	}
	if (bEditorOpen)
	{
		const bool bHeld = FMath::Abs(Value) > 0.5f;
		if (bHeld && !bNavHeldY) EditorStepSlot(Value > 0.f ? -1 : 1); // forward = up the list
		bNavHeldY = bHeld;
		ForwardInput = 0.f;
		return;
	}
	if (Value != 0.f && !bDead)
	{
		AddMovementInput(GetActorForwardVector(), Value);
	}
}

void ADHCharacter::MoveRight(float Value)
{
	RightInput = Value;
	if (Screen != EDHScreen::None)
	{
		const bool bHeld = FMath::Abs(Value) > 0.5f;
		if (bHeld && !bNavHeldX) ScreenStep(Value > 0.f ? 1 : -1, 0);
		bNavHeldX = bHeld;
		RightInput = 0.f;
		return;
	}
	if (bEditorOpen)
	{
		const bool bHeld = FMath::Abs(Value) > 0.5f;
		if (bHeld && !bNavHeldX) EditorStepChoice(Value > 0.f ? 1 : -1);
		bNavHeldX = bHeld;
		RightInput = 0.f;
		return;
	}
	if (Value != 0.f && !bDead)
	{
		AddMovementInput(GetActorRightVector(), Value);
	}
}

void ADHCharacter::TurnMouse(float Value)
{
	const float Sens = MouseSensitivity * FMath::Lerp(1.f, CurrentWeapon().AdsFov / HipFov, AdsAlpha);
	AddLook(Value * Sens, 0.f);
}

void ADHCharacter::LookUpMouse(float Value)
{
	const float Sens = MouseSensitivity * FMath::Lerp(1.f, CurrentWeapon().AdsFov / HipFov, AdsAlpha);
	AddLook(0.f, Value * Sens * (bInvertMouseY ? -1.f : 1.f));
}

namespace
{
	/** Right stick response: fine aim near the centre, full speed at full tilt. */
	float StickCurve(float Value)
	{
		return FMath::Sign(Value) * FMath::Pow(FMath::Abs(Value), 1.8f);
	}
}

void ADHCharacter::TurnRate(float Value)
{
	const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
	// held all the way sideways for a moment: turn faster, to spin round at the horde behind you
	TurnBoostTime = FMath::Abs(Value) > 0.97f ? TurnBoostTime + DeltaSeconds : 0.f;
	const float Boost = FMath::Lerp(1.f, 1.6f, FMath::Clamp((TurnBoostTime - 0.25f) / 0.35f, 0.f, 1.f) * (1.f - AdsAlpha));
	const float Rate = GamepadLookRate * GamepadSensitivity * FMath::Lerp(1.f, 0.55f, AdsAlpha) * AssistFriction * Boost;
	AddLook(StickCurve(Value) * Rate * DeltaSeconds, 0.f);
}

void ADHCharacter::LookUpRate(float Value)
{
	const float Rate = GamepadLookRate * GamepadSensitivity * 0.75f * FMath::Lerp(1.f, 0.55f, AdsAlpha) * AssistFriction;
	AddLook(0.f, StickCurve(Value) * Rate * GetWorld()->GetDeltaSeconds() * (bInvertMouseY ? -1.f : 1.f));
}

void ADHCharacter::AddTouchLook(const FVector2D& Delta, float ViewHeight)
{
	// a swipe over the full screen height turns about 100 degrees at sensitivity 1, slower when aiming down sights
	const float Ads = FMath::Lerp(1.f, CurrentWeapon().AdsFov / HipFov, AdsAlpha);
	const float DegPerPixel = 100.f / FMath::Max(ViewHeight, 1.f) * TouchSensitivity * Ads * AssistFriction;
	AddLook(Delta.X * DegPerPixel, -Delta.Y * DegPerPixel * (bInvertMouseY ? -1.f : 1.f));
}

FVector ADHCharacter::AimAssistPoint(const ADHZombie* Z) const
{
	// heads when aiming down sights, the chest from the hip
	const FVector Head = Z->HeadMesh ? Z->HeadMesh->GetComponentLocation() : Z->GetActorLocation() + FVector(0.f, 0.f, 70.f);
	return bAiming ? Head : FMath::Lerp(Z->GetActorLocation(), Head, 0.55f);
}

void ADHCharacter::TickAimAssist(float DeltaSeconds)
{
	AssistFriction = 1.f;
	const bool bAssist = bTouchAimAssist || (bGamepadAimAssist && DHInput::IsUsingGamepad());
	if (!bAssist || IsPanelOpen() || bBuildMode || !Controller || CurrentWeapon().Id == EDHWeaponId::None)
	{
		AssistTarget = nullptr;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const FVector Eye = Camera->GetComponentLocation();
	const FVector Fwd = Controller->GetControlRotation().Vector();
	// ten times a second: the infected closest to the crosshair that you can see
	if (Now >= NextAssistScan)
	{
		NextAssistScan = Now + 0.1f;
		AssistTarget = nullptr;
		float Best = FMath::Cos(FMath::DegreesToRadians(12.f));
		FCollisionQueryParams Query(SCENE_QUERY_STAT(DHAimAssist), false, this);
		for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
		{
			ADHZombie* Z = *It;
			if (Z->bDead)
			{
				continue;
			}
			const FVector To = AimAssistPoint(Z) - Eye;
			const float Dist = To.Size();
			if (Dist < 50.f || Dist > 4500.f)
			{
				continue;
			}
			const float Dot = FVector::DotProduct(To / Dist, Fwd);
			if (Dot <= Best)
			{
				continue;
			}
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + To, ECC_Visibility, Query) && !Cast<ADHZombie>(Hit.GetActor()))
			{
				continue; // behind a wall
			}
			Best = Dot;
			AssistTarget = Z;
		}
	}
	const ADHZombie* Z = AssistTarget.Get();
	if (!Z || Z->bDead)
	{
		AssistTarget = nullptr;
		return;
	}
	const FVector To = (AimAssistPoint(Z) - Eye).GetSafeNormal();
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(To, Fwd), -1.f, 1.f)));
	if (Angle < 4.f)
	{
		AssistFriction = 0.55f; // the crosshair slows down over a target
	}
	// aiming down sights snaps onto the target, aiming or firing keeps gently tracking it
	const bool bSnapping = bAiming && AdsAlpha < 0.95f;
	const float Cone = bSnapping ? 10.f : (bAiming || bTriggerHeld ? 5.f : 0.f);
	if (Angle > 0.2f && Angle < Cone)
	{
		const FRotator Rot = Controller->GetControlRotation();
		const FRotator New = FMath::RInterpTo(Rot, To.Rotation(), DeltaSeconds, bSnapping ? 14.f : 5.f);
		AddLook(FRotator::NormalizeAxis(New.Yaw - Rot.Yaw), FRotator::NormalizeAxis(New.Pitch - Rot.Pitch));
	}
}

void ADHCharacter::AddLook(float YawDelta, float PitchDelta)
{
	if (!Controller || bDead || IsPanelOpen() || (YawDelta == 0.f && PitchDelta == 0.f))
	{
		return;
	}
	FRotator Rot = Controller->GetControlRotation();
	Rot.Yaw += YawDelta;
	Rot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rot.Pitch) + PitchDelta, -88.f, 88.f);
	Controller->SetControlRotation(Rot);
	LookDelta += FVector2D(YawDelta, PitchDelta);
}

void ADHCharacter::JumpPressed()
{
	if (Screen != EDHScreen::None)
	{
		ScreenUseSelected(); // gamepad A
		return;
	}
	if (!bDead && !bEditorOpen && !bDowned)
	{
		if (bIsCrouched) UnCrouch();
		Jump();
	}
}

void ADHCharacter::JumpReleased()
{
	StopJumping();
}

void ADHCharacter::SprintPressed()
{
	if (IsScoped())
	{
		bHoldBreath = true; // in the scope sprint holds your breath
		return;
	}
	if (bDead || bDowned || IsPanelOpen() || Survival->Stamina < 10.f)
	{
		return;
	}
	if (bIsCrouched) UnCrouch();
	bSprinting = true;
	bAimToggled = false;
	ReleaseTrigger();
	if (bAiming)
	{
		bAiming = false;
		ServerSetAim(false);
	}
	UpdateMoveSpeed();
	ServerSetSprint(true);
}

void ADHCharacter::SprintReleased()
{
	bHoldBreath = false;
	StopSprintInternal();
}

void ADHCharacter::StopSprintInternal()
{
	if (!bSprinting)
	{
		return;
	}
	bSprinting = false;
	SprintEndTime = GetWorld()->GetTimeSeconds();
	UpdateMoveSpeed();
	ServerSetSprint(false);
}

void ADHCharacter::CrouchPressed()
{
	if (bDead || bDowned)
	{
		return;
	}
	if (bEditorOpen)
	{
		CloseWeaponEditor(); // gamepad B backs out of the menu
		return;
	}
	if (Screen != EDHScreen::None)
	{
		CloseScreen();
		return;
	}
	if (bIsCrouched)
	{
		UnCrouch();
		return;
	}
	const bool bCanSlide = bSprinting && GetCharacterMovement()->IsMovingOnGround() && GetVelocity().Size2D() > WalkSpeed;
	StopSprintInternal();
	Crouch();
	if (bCanSlide)
	{
		// Slide: low friction + forward boost. Done locally and on the server to keep prediction close.
		bSliding = true;
		SlideEndTime = GetWorld()->GetTimeSeconds() + 0.8f;
		GetCharacterMovement()->GroundFriction = 0.6f;
		GetCharacterMovement()->BrakingDecelerationWalking = 250.f;
		LaunchCharacter(GetActorForwardVector() * 420.f, false, false);
		if (!HasAuthority())
		{
			ServerSlide();
		}
	}
}

void ADHCharacter::ServerSlide_Implementation()
{
	bSliding = true;
	SlideEndTime = GetWorld()->GetTimeSeconds() + 0.8f;
	GetCharacterMovement()->GroundFriction = 0.6f;
	GetCharacterMovement()->BrakingDecelerationWalking = 250.f;
	LaunchCharacter(GetActorForwardVector() * 420.f, false, false);
}

void ADHCharacter::TickSlide()
{
	if (bSliding && GetWorld()->GetTimeSeconds() > SlideEndTime)
	{
		bSliding = false;
		GetCharacterMovement()->GroundFriction = 8.f;
		GetCharacterMovement()->BrakingDecelerationWalking = 2400.f;
	}
}

void ADHCharacter::UpdateMoveSpeed()
{
	float Speed = WalkSpeed;
	if (bSprinting) Speed = SprintSpeed * (1.f + 0.12f * GetPerk(EDHPerk::Marathon));
	if (bAiming)    Speed = AimWalkSpeed;
	if (HasBoost(EDHBoost::Sprinter)) Speed *= 1.15f;
	// down on the ground: nowhere to go until someone helps you up
	GetCharacterMovement()->MaxWalkSpeed = bDowned ? 0.f : Speed;
	GetCharacterMovement()->MaxWalkSpeedCrouched = bDowned ? 0.f : 230.f;
}

void ADHCharacter::ServerSetSprint_Implementation(bool bNew)
{
	bSprinting = bNew && Survival->Stamina > 1.f;
	UpdateMoveSpeed();
}

void ADHCharacter::ServerSetAim_Implementation(bool bNew)
{
	bAiming = bNew;
	UpdateMoveSpeed();
}

void ADHCharacter::AimPressed()
{
	if (bDead || bBuildMode || IsPanelOpen())
	{
		return;
	}
	StopSprintInternal();
	if (!bAiming)
	{
		PlayLocal(UDHAssetSettings::Get()->AimInSound, 0.35f);
	}
	bAiming = true;
	UpdateMoveSpeed();
	ServerSetAim(true);
}

void ADHCharacter::AimReleased()
{
	if (bAimToggled)
	{
		return; // touch toggle keeps ADS
	}
	if (bAiming)
	{
		PlayLocal(UDHAssetSettings::Get()->AimOutSound, 0.3f);
	}
	bAiming = false;
	UpdateMoveSpeed();
	ServerSetAim(false);
}

void ADHCharacter::ToggleAim()
{
	if (bAiming)
	{
		bAimToggled = false;
		AimReleased();
	}
	else
	{
		AimPressed();
		bAimToggled = bAiming;
	}
}

// ============================================================================
// Tick
// ============================================================================

void ADHCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority())
	{
		Survival->bDrainStamina = bSprinting && GetVelocity().Size2D() > 100.f;
		if (bSprinting && Survival->Stamina <= 0.f)
		{
			bSprinting = false;
			UpdateMoveSpeed();
		}
		if (bDowned && !bDead)
		{
			TickDowned(DeltaSeconds);
		}
	}

	if (bDead)
	{
		return;
	}

	TickSlide();

	// footsteps (all machines but a dedicated server): one per stride, longer and louder when running, soft when crouched
	if (GetNetMode() != NM_DedicatedServer)
	{
		const float Speed = GetVelocity().Size2D();
		if (GetCharacterMovement()->IsMovingOnGround() && Speed > 60.f)
		{
			StrideLeft -= Speed * DeltaSeconds;
			if (StrideLeft <= 0.f)
			{
				StrideLeft = bSprinting ? 230.f : bIsCrouched ? 120.f : 175.f;
				const float Volume = bSprinting ? 0.75f : bIsCrouched ? 0.18f : 0.42f;
				DHFX::PlayRandom(this, UDHAssetSettings::Get()->FootstepSounds, GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()),
					bSprinting ? 1600.f : 900.f, Volume);
			}
		}
		else
		{
			StrideLeft = FMath::Min(StrideLeft, 40.f); // the first step comes right away
		}
	}

	// rifle body: gait and stance from the replicated movement, reload when it starts
	if (UDHNPCAnimInstance* Anim = bRifleBody ? RifleAnim() : nullptr)
	{
		// clothes colour by player id, so everyone sees the same colour on the same survivor
		const TArray<FLinearColor>& Tints = UDHAssetSettings::Get()->PlayerTints;
		const int32 TintId = GetPlayerState() ? GetPlayerState()->GetPlayerId() : (int32)(GetUniqueID() % 97u);
		if (Tints.Num() > 0 && TintId != BodyTintId)
		{
			BodyTintId = TintId;
			for (int32 Slot = 0; Slot < GetMesh()->GetNumMaterials(); ++Slot)
			{
				if (UMaterialInstanceDynamic* MID = GetMesh()->CreateDynamicMaterialInstance(Slot))
				{
					MID->SetVectorParameterValue(TEXT("Tint"), Tints[TintId % Tints.Num()]);
				}
			}
		}
		const FVector Vel = GetVelocity();
		Anim->Speed = Vel.Size2D();
		Anim->Direction = Anim->Speed > 10.f ? FRotator::NormalizeAxis(Vel.Rotation().Yaw - GetActorRotation().Yaw) : 0.f;
		Anim->bCombat = bAiming && !bSprinting;
		if (bReloading && !bBodyReloading && !IsLocallyControlled())
		{
			Anim->PlayAction(DHAssets::Load(UDHAssetSettings::Get()->Bandit.Reload), 1.f, 0.15f, 0.25f);
		}
		bBodyReloading = bReloading;
	}

	// muzzle flash decay (all machines)
	if (MuzzleFlashTimer > 0.f)
	{
		MuzzleFlashTimer -= DeltaSeconds;
		const bool bSuppressed = DHData::IsSuppressed(GetActiveWeaponId(), GetInstalledMods());
		MuzzleLight->SetIntensity(MuzzleFlashTimer > 0.f && !bSuppressed ? 6000.f : 0.f);
	}

	if (IsLocallyControlled())
	{
		// CoD-style: sprint ends when you stop pushing forward or run out of stamina
		if (bSprinting && (ForwardInput <= 0.1f || Survival->Stamina <= 1.f))
		{
			StopSprintInternal();
		}
		TickAim(DeltaSeconds);
		TickAimAssist(DeltaSeconds);
		TickCameraShake(DeltaSeconds);
		TickFire(DeltaSeconds);
		TickWeaponVisual(DeltaSeconds);
		TickBuildGhost();
		TickInteractTrace();
		TickBodySounds(GetWorld()->GetTimeSeconds());
		if (bEditorOpen && (GetActiveWeaponId() == EDHWeaponId::None || !ADHWorkbench::IsNearAny(GetWorld(), GetActorLocation())))
		{
			CloseWeaponEditor(); // walked away or lost the weapon
		}
		// gamepad VIEW held: ready up without opening the screen
		if (ViewPressTime >= 0.f && GetWorld()->GetRealTimeSeconds() - ViewPressTime >= 0.45f)
		{
			ViewPressTime = -1.f;
			ReadyPressed();
		}
	}
}

void ADHCharacter::TickBodySounds(float Now)
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	// the heart pounds when health runs low, faster and louder the closer you are to death
	const float Pct = Survival->Health / FMath::Max(1.f, Survival->MaxHealthRep);
	if (Pct < 0.3f && Now >= NextHeartbeatTime)
	{
		const float Danger = 1.f - Pct / 0.3f;
		NextHeartbeatTime = Now + FMath::Lerp(1.1f, 0.6f, Danger);
		DHAssets::PlaySound2D(this, DHAssets::Load(Art->HeartbeatSound), FMath::Lerp(0.45f, 0.9f, Danger), FMath::Lerp(1.f, 1.12f, Danger));
	}
	// panting when out of breath
	if (Survival->Stamina < 25.f && Now >= NextBreathTime && Art->BreathSounds.Num() > 0)
	{
		NextBreathTime = Now + FMath::FRandRange(1.5f, 1.9f);
		DHAssets::PlaySound2D(this, DHAssets::Load(Art->BreathSounds[BreathIndex++ % Art->BreathSounds.Num()]),
			FMath::GetMappedRangeValueClamped(FVector2D(25.f, 0.f), FVector2D(0.3f, 0.6f), Survival->Stamina), FMath::FRandRange(0.96f, 1.04f));
	}
}

void ADHCharacter::PlayLocal(const TSoftObjectPtr<USoundBase>& Sound, float Volume) const
{
	DHAssets::PlaySound2D(this, DHAssets::Load(Sound), Volume);
}

void ADHCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// feet hitting the ground after a jump or a fall, louder the harder you land
	const float Fall = -GetCharacterMovement()->Velocity.Z;
	if (GetNetMode() != NM_DedicatedServer && Fall > 300.f)
	{
		const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->LandSound), Feet, 1200.f,
			FMath::GetMappedRangeValueClamped(FVector2D(300.f, 1200.f), FVector2D(0.3f, 1.f), Fall));
	}
}

void ADHCharacter::TickAim(float DeltaSeconds)
{
	const FDHWeaponDef& W = CurrentWeapon();
	const float Target = (bAiming && !bReloading && W.Id != EDHWeaponId::None) ? 1.f : 0.f;
	const float Speed = 1.f / FMath::Max(0.05f, W.AdsTime);
	AdsAlpha = FMath::FInterpConstantTo(AdsAlpha, Target, DeltaSeconds, Speed);
	const float Eased = AdsAlpha * AdsAlpha * (3.f - 2.f * AdsAlpha);
	Camera->SetFieldOfView(FMath::Lerp(HipFov, W.AdsFov, Eased));
	TickScopeSway(DeltaSeconds);
}

void ADHCharacter::TickScopeSway(float DeltaSeconds)
{
	// Sniper scope: the aim drifts with your breathing; hold sprint to steady it for a few seconds
	const bool bScoped = IsScoped();
	const bool bSteady = bScoped && bHoldBreath && !bBreathExhausted;
	if (bSteady)
	{
		Breath = FMath::Max(0.f, Breath - DeltaSeconds / 4.f);
		bBreathExhausted = Breath <= 0.f;
	}
	else
	{
		Breath = FMath::Min(1.f, Breath + DeltaSeconds / 3.f);
		bBreathExhausted &= Breath < 1.f;
	}
	FVector2D Target = FVector2D::ZeroVector;
	if (bScoped)
	{
		ScopeSwayTime += DeltaSeconds;
		const float Amp = bSteady ? 0.03f : (bBreathExhausted ? 0.7f : 0.35f);
		Target = FVector2D(FMath::Sin(ScopeSwayTime * 0.9f) * Amp, FMath::Sin(ScopeSwayTime * 1.7f) * Amp * 0.6f);
	}
	const FVector2D Smoothed = FMath::Vector2DInterpTo(ScopeSwayPrev, Target, DeltaSeconds, 3.f);
	const FVector2D Delta = Smoothed - ScopeSwayPrev;
	ScopeSwayPrev = Smoothed;
	if (Controller && !Delta.IsNearlyZero(1e-5f))
	{
		FRotator Rot = Controller->GetControlRotation();
		Rot.Yaw += Delta.X;
		Rot.Pitch += Delta.Y;
		Controller->SetControlRotation(Rot);
	}
}

float ADHCharacter::CurrentSpread() const
{
	const FDHWeaponDef& W = CurrentWeapon();
	float Spread = FMath::Lerp(W.HipSpread, W.AdsSpread, AdsAlpha);
	const float Speed = GetVelocity().Size2D();
	Spread += FMath::GetMappedRangeValueClamped(FVector2D(0.f, SprintSpeed), FVector2D(0.f, 1.5f), Speed) * (1.f - AdsAlpha * 0.8f);
	if (!GetCharacterMovement()->IsMovingOnGround()) Spread += 3.f;
	if (bIsCrouched) Spread *= 0.75f;
	return Spread + Bloom * (1.f - AdsAlpha * 0.7f);
}

void ADHCharacter::TickFire(float DeltaSeconds)
{
	const FDHWeaponDef& W = CurrentWeapon();
	const float Now = GetWorld()->GetTimeSeconds();

	Bloom = FMath::FInterpTo(Bloom, 0.f, DeltaSeconds, 5.f);
	KickBack = FMath::FInterpTo(KickBack, 0.f, DeltaSeconds, 14.f);

	if (bMeleeSwinging && Now >= MeleeSwingEnd)
	{
		EndMeleeSwing();
	}
	TickAutoFire(Now);
	// a burst under way fires its other rounds on its own, then the trigger has to come back
	if (BurstLeft > 0)
	{
		if (W.Burst <= 1 || bReloading || bSprinting || bDead || bBuildMode || bMeleeSwinging || MagAmmo[ActiveSlot] <= 0)
		{
			BurstLeft = 0;
		}
		else if (Now - LastFireTime >= 60.f / W.RPM)
		{
			LastFireTime = Now;
			--BurstLeft;
			FireOnce();
		}
	}
	// a held trigger keeps firing; a tap fires once as soon as the gun is ready, even if the finger is already gone
	else if ((bTriggerHeld || Now < ShotPendingUntil) && !bBuildMode && !bMeleeSwinging)
	{
		const bool bSprintOut = (Now - SprintEndTime) < 0.12f;
		if (!bSprinting && !bSprintOut && !bReloading && W.Id != EDHWeaponId::None)
		{
			if (MagAmmo[ActiveSlot] <= 0)
			{
				ReleaseTrigger();
				PlayLocal(UDHAssetSettings::Get()->DryFireSound, 0.7f); // click
				ReloadPressed();
			}
			else if (Now - LastFireTime >= (W.Burst > 1 ? 4.f : 1.f) * 60.f / W.RPM)
			{
				LastFireTime = Now;
				ShotPendingUntil = 0.f;
				FireOnce();
				BurstLeft = FMath::Max(0, W.Burst - 1);
				if (!W.bAutomatic)
				{
					ReleaseTrigger();
				}
			}
		}
	}

	// Partial recoil recovery once the trigger is released
	if (!bTriggerHeld && RecoilDebt > 0.f)
	{
		const float Step = FMath::Min(RecoilDebt, 10.f * DeltaSeconds);
		RecoilDebt -= Step;
		AddLook(0.f, -Step);
	}
}

void ADHCharacter::FirePressed()
{
	if (Screen != EDHScreen::None)
	{
		// mouse click on the screen (the gamepad trigger does nothing here)
		float MX = 0.f, MY = 0.f;
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (PC && !DHInput::IsUsingGamepad() && PC->GetMousePosition(MX, MY))
		{
			ScreenClickAt(FVector2D(MX, MY));
		}
		return;
	}
	if (bDead)
	{
		return;
	}
	if (bEditorOpen)
	{
		// mouse click on the editor panel
		float MX = 0.f, MY = 0.f;
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (PC->GetMousePosition(MX, MY))
			{
				ClickEditorAt(FVector2D(MX, MY));
			}
		}
		return;
	}
	if (bBuildMode)
	{
		FVector Loc;
		float Yaw;
		if (bGhostValid && ComputeBuildTransform(Loc, Yaw))
		{
			ServerBuild(BuildPiece, Loc, Yaw);
		}
		return;
	}
	if (bSprinting)
	{
		StopSprintInternal();
	}
	bTriggerHeld = true;
	bAutoTrigger = false; // the finger has it now
	// out of a sprint the gun needs 0.12 s, and a phone may deliver press and release in one frame
	ShotPendingUntil = GetWorld()->GetTimeSeconds() + 0.35f;
}

void ADHCharacter::FireReleased()
{
	bTriggerHeld = false; // a quick tap keeps its pending shot
}

void ADHCharacter::TickAutoFire(float Now)
{
	const FDHWeaponDef& W = CurrentWeapon();
	const bool bAllowed = bTouchAutoFire && !bDead && !bBuildMode && !bSprinting && !bMeleeSwinging && !IsPanelOpen() && W.Id != EDHWeaponId::None;
	if (!bAllowed)
	{
		bAutoOnTarget = false;
	}
	else if (Now >= NextAutoScan)
	{
		// what the crosshair is on, as far as the gun reaches but at most 50 m (no shooting through walls at things
		// behind them, and no emptying a magazine at a speck down the street)
		NextAutoScan = Now + 0.1f;
		const FVector Start = Camera->GetComponentLocation();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHAutoFire), false, this);
		const ADHZombie* Z = GetWorld()->LineTraceSingleByChannel(Hit, Start, Start + Camera->GetForwardVector() * FMath::Min(W.Range, 5000.f), ECC_Visibility, Params)
			? Cast<ADHZombie>(Hit.GetActor()) : nullptr;
		bAutoOnTarget = Z && !Z->bDead;
	}
	if (bAutoOnTarget && !bTriggerHeld && MagAmmo[ActiveSlot] > 0 && !bReloading)
	{
		bTriggerHeld = true; // single shot guns let go after each shot and come back here
		bAutoTrigger = true;
	}
	else if (!bAutoOnTarget && bAutoTrigger)
	{
		bAutoTrigger = false;
		bTriggerHeld = false;
	}
}

void ADHCharacter::FireOnce()
{
	const FDHWeaponDef& W = CurrentWeapon();
	const FVector Start = Camera->GetComponentLocation();
	const FVector Dir = Camera->GetForwardVector();
	const float Spread = CurrentSpread();
	const int32 Seed = FMath::Rand();

	// Local feedback: recoil kick, bloom, muzzle flash, weapon kick-back
	const float RecoilScale = (bAiming ? 0.75f : 1.f) * (bIsCrouched ? 0.8f : 1.f);
	const float Pitch = W.RecoilPitch * RecoilScale * FMath::FRandRange(0.85f, 1.15f);
	const float Yaw = FMath::FRandRange(-W.RecoilYaw, W.RecoilYaw) * RecoilScale;
	AddLook(Yaw, Pitch);
	RecoilDebt = FMath::Min(RecoilDebt + Pitch * 0.5f, 12.f);
	Bloom = FMath::Min(Bloom + (bAiming ? 0.12f : 0.55f), 4.f);
	const bool bHeavy = W.Id == EDHWeaponId::Sniper || W.Id == EDHWeaponId::Shotgun || W.Id == EDHWeaponId::Slug || W.Id == EDHWeaponId::DMR || W.Id == EDHWeaponId::M1982
		|| W.Id == EDHWeaponId::CoachGun || W.Id == EDHWeaponId::HandCannon || W.Id == EDHWeaponId::Arc;
	KickBack = FMath::Min(KickBack + (bHeavy ? 9.f : 3.5f), 12.f);
	MuzzleFlashTimer = 0.04f;

	// Local tracer for instant feedback (first pellet)
	FRandomStream Rng(Seed);
	const FVector D = Rng.VRandCone(Dir, FMath::DegreesToRadians(FMath::Max(Spread, W.AdsSpread)));
	FVector End = Start + D * W.Range;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHLocalFire), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		End = Hit.ImpactPoint;
		const AActor* HitActor = Hit.GetActor();
		SpawnImpactFX(Hit.ImpactPoint, Hit.ImpactNormal, HitActor && (HitActor->IsA<ADHZombie>() || HitActor->IsA<ADHCharacter>() || HitActor->IsA<ADHNPC>()));
	}
	if (bArmsMode)
	{
		GetArmsAnim()->PlayShot(AdsAlpha > 0.5f);
	}
	SpawnFireFX(true);
	if (W.Id != EDHWeaponId::Arc)
	{
		SpawnTracer(GetMuzzleLocation(true), End);   // the Arc Caster's bolt comes from the server (MulticastArcFX)
	}
	PlayWeaponSound(false);
	Rumble(bHeavy ? 0.6f : 0.28f, bHeavy ? 0.12f : 0.06f, bHeavy);

	ServerFire(Start, Dir, Spread, Seed);
}

void ADHCharacter::ServerFire_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, float Spread, int32 Seed)
{
	const FDHWeaponDef& W = CurrentWeapon();
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || W.Id == EDHWeaponId::None || bReloading || MagAmmo[ActiveSlot] <= 0)
	{
		return;
	}
	if (Now - ServerLastFireTime < (60.f / W.RPM) * 0.75f)
	{
		return; // rate of fire guard
	}
	ServerLastFireTime = Now;
	MagAmmo[ActiveSlot]--;

	FVector Origin = Start;
	if (FVector::DistSquared(Origin, Camera->GetComponentLocation()) > FMath::Square(250.f))
	{
		Origin = Camera->GetComponentLocation();
	}
	Spread = FMath::Clamp(Spread, W.AdsSpread, 15.f);

	FRandomStream Rng(Seed);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHServerFire), false, this);
	bool bHitAny = false, bKill = false, bHead = false;
	float Dealt = 0.f;                       // damage the bodies took, all pellets together
	FVector BodyHit = FVector::ZeroVector;   // first body hit, for the damage number
	AActor* FirstBody = nullptr;             // the Arc Caster's bolt leaps on from it
	FVector FirstEnd = Origin + Dir * W.Range;

	for (int32 Pellet = 0; Pellet < FMath::Max(1, W.Pellets); ++Pellet)
	{
		const FVector D = Rng.VRandCone(Dir, FMath::DegreesToRadians(Spread));
		FVector End = Origin + D * W.Range;
		// slugs and rifle rounds go on through bodies: trace again past every one they hit
		FCollisionQueryParams PelletParams = Params;
		FVector From = Origin;
		float Carry = 1.f;
		for (int32 Pass = 0; Pass <= W.Penetration; ++Pass)
		{
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, From, Origin + D * W.Range, ECC_Visibility, PelletParams))
			{
				break;
			}
			End = Hit.ImpactPoint;
			AActor* Target = Hit.GetActor();
			const bool bBody = Target && (Target->IsA<ADHCharacter>() || Target->IsA<ADHZombie>() || Target->IsA<ADHNPC>());
			UE_LOG(LogTemp, Log, TEXT("DHTest shot: %s hit %s (%s) at %.0f cm"), W.Name, *GetNameSafe(Target), *GetNameSafe(Hit.GetComponent()), FVector::Dist(Origin, Hit.ImpactPoint));
			if (Target && Target != this && Target->CanBeDamaged() && !IsActorDead(Target))
			{
				const bool bIsHead = Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
				const float Dist = FVector::Dist(Origin, Hit.ImpactPoint);
				const float Falloff = Dist > W.Range * 0.5f ? 0.75f : 1.f;
				float Damage = W.Damage * (bIsHead ? W.HeadMultiplier : 1.f) * Falloff * Carry;
				if (Target->IsA<ADHBuildable>())
				{
					Damage *= 0.35f; // bullets are weak against walls
				}
				const float Took = UGameplayStatics::ApplyPointDamage(Target, Damage, D, Hit, GetController(), this, UDamageType::StaticClass());
				if (bBody)
				{
					Dealt += Took;
					if (BodyHit.IsZero())
					{
						BodyHit = Hit.ImpactPoint;
						FirstBody = Target;
					}
					bHitAny = true;
					bHead |= bIsHead;
					bKill |= IsActorDead(Target);
				}
			}
			if (!bBody)
			{
				break; // walls, cars and barricades stop it
			}
			PelletParams.AddIgnoredActor(Target);
			From = Hit.ImpactPoint + D * 5.f;
			Carry *= 0.7f;
		}
		if (Pellet == 0)
		{
			FirstEnd = End;
		}
	}

	if (W.Id == EDHWeaponId::Arc)
	{
		if (FirstBody)
		{
			bKill |= ArcLeap(FirstBody, BodyHit, W.Damage, Dir) > 0;
		}
		else
		{
			MulticastArcFX({ FVector_NetQuantize(GetMuzzleLocation(false)), FVector_NetQuantize(FirstEnd) });
		}
	}

	if (bHitAny)
	{
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
		{
			PC->ClientHitMarker(bKill, bHead, Dealt, BodyHit);
		}
	}

	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->ReportNoise(GetActorLocation(), W.NoiseRadius);
	}

	if (W.Id == EDHWeaponId::Arc)
	{
		return;   // the bolt is shown above
	}
	MulticastFireFX(GetMuzzleLocation(false), FirstEnd);
}

int32 ADHCharacter::ArcLeap(AActor* First, const FVector& FirstPoint, float Damage, const FVector& Dir)
{
	TArray<FVector_NetQuantize> Points;
	Points.Add(GetMuzzleLocation(false));
	Points.Add(FirstPoint);
	int32 Kills = IsActorDead(First) ? 1 : 0;
	TSet<AActor*> Struck;
	Struck.Add(First);
	AActor* From = First;
	FVector FromAt = FirstPoint;
	ADHHordeDirector* Director = ADHHordeDirector::Get(this);
	for (int32 Leap = 0; Leap < 6 && Director; ++Leap)
	{
		// the nearest one within 7 m it can reach (not through a wall)
		Damage *= 0.7f;
		ADHZombie* Next = nullptr;
		float Best = FMath::Square(700.f);
		Director->ForEachNearbyZombie(FromAt, 700.f, [&](ADHZombie* Z)
		{
			const float D = FVector::DistSquared(FromAt, Z->GetActorLocation());
			if (!Z->bDead && !Struck.Contains(Z) && D < Best)
			{
				FHitResult Wall;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(DHArcLeap), false, this);
				Params.AddIgnoredActor(From);
				Params.AddIgnoredActor(Z);
				if (!GetWorld()->LineTraceSingleByChannel(Wall, FromAt, Z->GetActorLocation() + FVector(0.f, 0.f, 30.f), ECC_WorldStatic, Params))
				{
					Best = D;
					Next = Z;
				}
			}
		});
		if (!Next)
		{
			break;
		}
		const FVector At = Next->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		UGameplayStatics::ApplyDamage(Next, Damage, GetController(), this, UDamageType::StaticClass());
		Kills += Next->bDead ? 1 : 0;
		Struck.Add(Next);
		Points.Add(At);
		From = Next;
		FromAt = At;
	}
	MulticastArcFX(Points);
	UE_LOG(LogTemp, Log, TEXT("DHTest arc: %d bodies, %d killed"), Points.Num() - 1, Kills);
	return Kills;
}

void ADHCharacter::MulticastArcFX_Implementation(const TArray<FVector_NetQuantize>& Points)
{
	if (GetNetMode() == NM_DedicatedServer || Points.Num() < 2)
	{
		return;
	}
	TArray<FVector> Bolt;
	for (const FVector_NetQuantize& P : Points)
	{
		Bolt.Add(P);
	}
	// the shooter's own bolt starts at the gun in their hands
	if (IsLocallyControlled())
	{
		Bolt[0] = GetMuzzleLocation(true);
	}
	else
	{
		MuzzleFlashTimer = 0.04f;
		SpawnFireFX(false);
		PlayWeaponSound(false);
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADHArcBolt* Arc = GetWorld()->SpawnActor<ADHArcBolt>(ADHArcBolt::StaticClass(), Bolt[0], FRotator::ZeroRotator, SP))
	{
		Arc->Init(Bolt);
	}
	// sparks on every body it struck
	if (UNiagaraSystem* Sparks = DHAssets::Load(UDHAssetSettings::Get()->ShockFX))
	{
		for (int32 i = 1; i < Bolt.Num(); ++i)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sparks, Bolt[i]);
		}
	}
}

void ADHCharacter::MulticastFireFX_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End)
{
	if (IsLocallyControlled())
	{
		return; // owner already did local FX
	}
	MuzzleFlashTimer = 0.04f;
	SpawnFireFX(false);
	SpawnTracer(Start, End);
	if (UDHNPCAnimInstance* Anim = bRifleBody ? RifleAnim() : nullptr)
	{
		Anim->PlayAction(DHAssets::Load(UDHAssetSettings::Get()->Bandit.Attack), 1.f, 0.03f, 0.08f);
	}
	if (FVector::Dist(Start, End) < CurrentWeapon().Range * 0.97f)
	{
		// the server sends only where the shot ended: look what is there, so others see blood on bodies too
		const FVector Dir = (End - Start).GetSafeNormal();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHRemoteImpact), false, this);
		const AActor* HitActor = GetWorld()->LineTraceSingleByChannel(Hit, End - Dir * 30.f, End + Dir * 30.f, ECC_Visibility, Params) ? Hit.GetActor() : nullptr;
		SpawnImpactFX(End, -Dir, HitActor && (HitActor->IsA<ADHZombie>() || HitActor->IsA<ADHCharacter>() || HitActor->IsA<ADHNPC>()));
	}
	PlayWeaponSound(false);
}

void ADHCharacter::SpawnFireFX(bool bFirstPerson) const
{
	const FDHWeaponVisual* V = GetNetMode() != NM_DedicatedServer ? UDHAssetSettings::Get()->FindWeapon(CurrentWeapon().Id) : nullptr;
	if (!V)
	{
		return;
	}
	USceneComponent* Gun = bFirstPerson
		? (FPWeaponSkeletal->IsVisible() ? (USceneComponent*)FPWeaponSkeletal : (USceneComponent*)FPWeaponStatic)
		: (TPWeaponSkeletal->IsVisible() ? (USceneComponent*)TPWeaponSkeletal : (USceneComponent*)TPWeaponStatic);
	if (!Gun->IsVisible() || (bFirstPerson && WeaponRoot->bHiddenInGame))
	{
		return;
	}
	const bool bSuppressed = DHData::IsSuppressed(GetActiveWeaponId(), GetInstalledMods());
	if (UNiagaraSystem* Flash = bSuppressed ? nullptr : DHAssets::Load(V->MuzzleFlashFX))
	{
		const FName Socket = Gun->DoesSocketExist(V->MuzzleFlashSocket) ? V->MuzzleFlashSocket : V->MuzzleSocket;
		UNiagaraFunctionLibrary::SpawnSystemAttached(Flash, Gun, Socket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
	}
	if (UNiagaraSystem* Shell = DHAssets::Load(V->ShellEjectFX))
	{
		if (Gun->DoesSocketExist(V->ShellSocket))
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(Shell, Gun, V->ShellSocket, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::SnapToTarget, true);
		}
	}
	// the gun's own moving parts: bolt, pump
	if (USkeletalMeshComponent* Skel = Cast<USkeletalMeshComponent>(Gun))
	{
		if (UAnimSequence* Cycle = DHAssets::Load(V->GunFireAnim))
		{
			Skel->PlayAnimation(Cycle, false);
		}
	}
}

void ADHCharacter::SpawnImpactFX(const FVector& Location, const FVector& Normal, bool bFlesh) const
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (bFlesh)
	{
		// blood sprays on along the shot, from the shooter through the body
		DHFX::BloodHit(this, Location, (Location - GetActorLocation()).GetSafeNormal());
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (UNiagaraSystem* FX = DHAssets::Load(Art->ImpactFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, Location, Normal.Rotation(), FVector(1.f), true);
	}
	DHFX::BulletHole(this, Location, Normal);
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ImpactSound), Location, 1500.f, 0.5f);
}

void ADHCharacter::SpawnTracer(const FVector& Start, const FVector& End) const
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ADHTracer* Tracer = GetWorld()->SpawnActor<ADHTracer>(ADHTracer::StaticClass(), Start, FRotator::ZeroRotator, P))
	{
		Tracer->Init(Start, End);
	}
}

void ADHCharacter::MeleePressed()
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FDHMeleeDef& Def = DHData::GetMelee(GetMeleeItem());
	if (bDead || IsPanelOpen() || bBuildMode || Now - LastMeleeTime < Def.Cooldown)
	{
		return;
	}
	LastMeleeTime = Now;
	ReleaseTrigger();
	if (Def.Item != EDHItem::None)
	{
		StartMeleeSwing(Def);
	}
	else
	{
		KickBack = -10.f; // jab forward with the rifle butt
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->MeleeSwingSound), GetActorLocation(), 1200.f, 0.8f);
	ServerMelee(Camera->GetComponentLocation(), Camera->GetForwardVector());
}

void ADHCharacter::DebugMeleeHold(float Seconds)
{
	StartMeleeSwing(DHData::GetMelee(GetMeleeItem()), Seconds);
}

void ADHCharacter::StartMeleeSwing(const FDHMeleeDef& Def, float HoldAt)
{
	if (!IsLocallyControlled())
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FDHMeleeVisual* Visual = Art->MeleeWeapons.Find(Def.Item);
	UStaticMesh* Model = Visual ? DHAssets::Load(Visual->Mesh) : nullptr;
	UAnimSequence* Swing = DHAssets::Load(Art->MeleeSwingAnim);
	UDHFPAnimInstance* Anim = GetArmsAnim();
	if (!bArmsMode || !Model || !Swing || !Anim)
	{
		KickBack = -14.f;
		return;
	}
	// the gun goes away, the melee weapon comes into the right hand for the swing
	FPMelee->SetStaticMesh(Model);
	FPMelee->AttachToComponent(FPArms, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->FirstPersonWeaponBone);
	FPMelee->SetRelativeTransform(FTransform(Visual->GripRotation, Visual->GripOffset, FVector(Visual->Scale)));
	FPMelee->SetVisibility(true);
	FPWeaponStatic->SetHiddenInGame(true, true);
	FPWeaponSkeletal->SetHiddenInGame(true, true);
	const float Duration = HoldAt >= 0.f ? 5.f : Def.Cooldown * 0.95f;
	UAnimSequence* Idle = DHAssets::Load(Art->MeleeIdleAnim);
	if (HoldAt >= 0.f)
	{
		Anim->PlayMelee(Idle, Swing, HoldAt, HoldAt + 0.06f, Duration);
	}
	else
	{
		Anim->PlayMelee(Idle, Swing, Art->MeleeSwingStart, Art->MeleeSwingEnd, Duration);
	}
	MeleeSwingEnd = GetWorld()->GetTimeSeconds() + Duration;
	bMeleeSwinging = true;
}

void ADHCharacter::EndMeleeSwing()
{
	if (!bMeleeSwinging)
	{
		return;
	}
	bMeleeSwinging = false;
	FPMelee->SetVisibility(false);
	FPWeaponStatic->SetHiddenInGame(false, true);
	FPWeaponSkeletal->SetHiddenInGame(false, true);
	if (UDHFPAnimInstance* Anim = GetArmsAnim())
	{
		Anim->StopMelee();
		if (bArmsMode)
		{
			Anim->PlayEquip();
		}
	}
}

EDHItem ADHCharacter::GetMeleeItem() const
{
	return MeleeItem != EDHItem::None && Inventory && Inventory->Has(MeleeItem, 1) ? MeleeItem : EDHItem::None;
}

void ADHCharacter::ServerMelee_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const FDHMeleeDef& Def = DHData::GetMelee(GetMeleeItem());
	if (bDead || Now - ServerLastMeleeTime < Def.Cooldown * 0.85f)
	{
		return;
	}
	ServerLastMeleeTime = Now;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHMelee), false, this);
	const FVector Origin = Camera->GetComponentLocation();
	// a narrow sweep first (heads), then a wider one so a swing that grazes a body still lands
	if (GetWorld()->SweepSingleByChannel(Hit, Origin, Origin + FVector(Dir) * Def.Range, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(25.f), Params)
		|| GetWorld()->SweepSingleByChannel(Hit, Origin, Origin + FVector(Dir) * Def.Range * 0.9f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(50.f), Params))
	{
		AActor* Target = Hit.GetActor();
		if (Target && Target->CanBeDamaged() && !IsActorDead(Target))
		{
			const bool bIsHead = Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("Head"));
			const float Fist = GetPerk(EDHPerk::IronFist) > 0 ? (Def.Item == EDHItem::None ? 2.5f : 1.5f) : 1.f;
			LastMeleeCut = Def.Cut;
			LastMeleeStagger = Def.Stagger;
			const float Took = UGameplayStatics::ApplyPointDamage(Target, Def.Damage * (bIsHead ? Def.HeadMultiplier : 1.f) * Fist, Dir, Hit, GetController(), this, UDHMeleeDamage::StaticClass());
			UE_LOG(LogTemp, Log, TEXT("DHTest melee: %s hit %s (%s) for %.0f%s"), Def.Name, *Target->GetName(), *GetNameSafe(Hit.GetComponent()), Def.Damage * (bIsHead ? Def.HeadMultiplier : 1.f) * Fist, IsActorDead(Target) ? TEXT(", killed") : TEXT(""));
			LastMeleeCut = 1.f;
			LastMeleeStagger = 0.25f;
			MulticastMeleeHit(Hit.ImpactPoint, Dir, Target->IsA<ADHCharacter>() || Target->IsA<ADHZombie>() || Target->IsA<ADHNPC>());
			if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
			{
				if (Target->IsA<ADHCharacter>() || Target->IsA<ADHZombie>() || Target->IsA<ADHNPC>())
				{
					PC->ClientHitMarker(IsActorDead(Target), bIsHead, Took, Hit.ImpactPoint);
				}
			}
		}
	}
}

void ADHCharacter::MulticastMeleeHit_Implementation(FVector_NetQuantize At, FVector_NetQuantizeNormal Dir, bool bFlesh)
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->MeleeHitSound), At, 1500.f, 1.f);
		if (bFlesh)
		{
			DHFX::BloodHit(this, At, Dir, 0.8f, false);
		}
	}
}

void ADHCharacter::TickWeaponVisual(float DeltaSeconds)
{
	// Sway from look input, bob from movement, kick-back from recoil, lowered while sprinting
	Sway = FMath::Vector2DInterpTo(Sway, LookDelta * -0.6f, DeltaSeconds, 10.f);
	Sway.X = FMath::Clamp(Sway.X, -4.f, 4.f);
	Sway.Y = FMath::Clamp(Sway.Y, -4.f, 4.f);
	LookDelta = FVector2D::ZeroVector;

	const FDHWeaponDef& W = CurrentWeapon();
	const float Speed = GetVelocity().Size2D();
	const bool bGrounded = GetCharacterMovement()->IsMovingOnGround();
	if (bGrounded && Speed > 10.f)
	{
		BobTime += DeltaSeconds * (bSprinting ? 15.f : 10.f);
	}
	const float BobAmount = FMath::Clamp(Speed / SprintSpeed, 0.f, 1.f) * (1.f - AdsAlpha * 0.9f);
	const FVector Bob(0.f, FMath::Sin(BobTime * 0.5f) * 1.2f, FMath::Abs(FMath::Sin(BobTime * 0.5f)) * -1.4f);
	const float Eased = AdsAlpha * AdsAlpha * (3.f - 2.f * AdsAlpha);
	SprintVis = FMath::FInterpTo(SprintVis, bSprinting && Speed > WalkSpeed * 0.8f ? 1.f : 0.f, DeltaSeconds, 9.f);

	// Base pose of the weapon (camera space): hip -> sights
	FTransform Base;
	if (bArmsMode)
	{
		UDHFPAnimInstance* Anim = GetArmsAnim();
		Anim->AdsAlpha = Eased;
		Anim->SprintAlpha = SprintVis;
		Anim->MoveAlpha = bGrounded ? FMath::Clamp(Speed / WalkSpeed, 0.f, 1.f) : 0.f;
		if (bReloading && !bWasReloading)
		{
			Anim->PlayReload(W.ReloadTime);
		}
		FTransform Hip, Ads;
		ComputeSightRoots(Hip, Ads);
		Base.SetLocation(FMath::Lerp(Hip.GetLocation(), Ads.GetLocation(), Eased));
		Base.SetRotation(FQuat::Slerp(Hip.GetRotation(), Ads.GetRotation(), Eased));
		// sprint, reload and equip animations place the gun themselves (template camera)
		const float Own = Anim->GetOwnPlacementAlpha();
		Base.SetLocation(FMath::Lerp(Base.GetLocation(), FVector::ZeroVector, Own));
		Base.SetRotation(FQuat::Slerp(Base.GetRotation(), FQuat::Identity, Own));
	}
	else
	{
		Base.SetLocation(FMath::Lerp(HipOffset, AdsOffset, Eased));
	}
	bWasReloading = bReloading;

	FVector Offset = Bob * BobAmount;
	Offset.X -= KickBack * (bArmsMode ? 0.4f : 1.f);
	Offset.Y += Sway.X * (1.f - AdsAlpha * 0.8f);
	Offset.Z += Sway.Y * (1.f - AdsAlpha * 0.8f);

	FRotator Rot(KickBack * (bArmsMode ? 0.25f : 0.6f), 0.f, 0.f);
	if (bArmsMode)
	{
		// the arms hold the still ironsight pose, so breathe a little at the hip
		const float Inhale = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.6f) * (1.f - AdsAlpha);
		Offset.Z += Inhale * 0.3f;
		Rot.Pitch += Inhale * 0.4f;
	}
	else
	{
		// procedural stand-ins for the arm animations
		Offset += FVector(-6.f, -4.f, -8.f) * SprintVis;
		Rot += FRotator(-15.f, 35.f, -10.f) * SprintVis;
		if (bReloading)
		{
			Offset += FVector(0.f, 0.f, -10.f);
			Rot += FRotator(-25.f, 0.f, 25.f);
		}
	}
	if (bBuildMode)
	{
		Offset += FVector(0.f, 0.f, -30.f);
	}
	// grenade throw: the gun dips out of the way for a moment
	ThrowAnim = FMath::FInterpTo(ThrowAnim, 0.f, DeltaSeconds, 5.f);
	if (ThrowAnim > 0.01f)
	{
		const float T = FMath::Sin(ThrowAnim * PI);
		Offset += FVector(-4.f, 2.f, -22.f) * T;
		Rot += FRotator(-28.f, 6.f, 14.f) * T;
	}

	FVector FinalLoc = Base.GetLocation() + Offset;
	FQuat FinalRot = Rot.Quaternion() * Base.GetRotation();

	// Workbench: hold the gun up sideways so the attachments are visible
	InspectAlpha = FMath::FInterpTo(InspectAlpha, bEditorOpen ? 1.f : 0.f, DeltaSeconds, 8.f);
	if (InspectAlpha > 0.001f)
	{
		const float A = InspectAlpha * InspectAlpha * (3.f - 2.f * InspectAlpha);
		const FVector InspectLoc(75.f, -14.f, -6.f);
		const FRotator InspectRot(4.f, -72.f, 0.f);
		FinalLoc = FMath::Lerp(FinalLoc, InspectLoc, A); // left of the editor panel, whole gun in view
		FinalRot = FQuat::Slerp(FinalRot, InspectRot.Quaternion(), A);
	}
	WeaponRoot->SetRelativeLocationAndRotation(FinalLoc, FinalRot);


	// Through a sniper scope the HUD shows the scope picture, the gun would only block it
	const bool bHide = IsScoped();
	if (WeaponRoot->bHiddenInGame != bHide)
	{
		WeaponRoot->SetHiddenInGame(bHide, true);
	}
}

UDHFPAnimInstance* ADHCharacter::GetArmsAnim() const
{
	return Cast<UDHFPAnimInstance>(FPArms->GetAnimInstance());
}

bool ADHCharacter::IsScoped() const
{
	return AdsAlpha > 0.9f && !bEditorOpen && GetInstalledMods().Optic == EDHMod::SniperScope && CurrentWeapon().Id != EDHWeaponId::None;
}

bool ADHCharacter::GetAimPoint(FTransform& OutWorld, bool bOptic) const
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	// optic first: its own sight line
	const EDHMod Optic = !bOptic ? EDHMod::None : bEditorOpen ? PreviewMods.Optic : GetInstalledMods().Optic;
	if (Optic != EDHMod::None && FPAttach[0]->IsVisible())
	{
		const FDHModVisual* ModArt = Art->ModVisuals.Find(Optic);
		const FName Socket = ModArt ? ModArt->AimSocket : FName(TEXT("aimSocket"));
		if (FPAttach[0]->DoesSocketExist(Socket))
		{
			OutWorld = FPAttach[0]->GetSocketTransform(Socket);
			return true;
		}
		// placeholder optic: look over its top
		OutWorld = FTransform(FPAttach[0]->GetComponentQuat() * FRotator(0.f, -90.f, 0.f).Quaternion(), FPAttach[0]->Bounds.Origin + FVector(0.f, 0.f, FPAttach[0]->Bounds.BoxExtent.Z * 0.5f));
		return true;
	}
	if (const FDHWeaponVisual* V = Art->FindWeapon(CurrentWeapon().Id))
	{
		const USceneComponent* Gun = FPWeaponSkeletal->IsVisible() ? (const USceneComponent*)FPWeaponSkeletal : (const USceneComponent*)FPWeaponStatic;
		if (Gun->DoesSocketExist(V->AimSocket))
		{
			OutWorld = Gun->GetSocketTransform(V->AimSocket);
			return true;
		}
	}
	return false;
}

void ADHCharacter::ComputeSightRoots(FTransform& OutHip, FTransform& OutAds)
{
	// The arms hold the gun in the ironsight pose; the WeaponRoot places it by its sight line:
	// aiming puts rear sight -> front sight -> crosshair on the camera axis (Kimme und Korn, like in CoD),
	// the hip rests it low on the right with the barrel turned in, like in most shooters.
	OutHip = FTransform::Identity;
	OutAds = FTransform(AdsOffset);
	UDHFPAnimInstance* Anim = GetArmsAnim();
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FDHWeaponVisual* V = Art->FindWeapon(CurrentWeapon().Id);
	FTransform OpticWorld, IronWorld;
	if (!Anim || !V || !GetAimPoint(OpticWorld) || !GetAimPoint(IronWorld, false))
	{
		return;
	}
	FTransform Optic = OpticWorld.GetRelativeTransform(FPArms->GetComponentTransform());
	FTransform Iron = IronWorld.GetRelativeTransform(FPArms->GetComponentTransform());
	// the shot animations must still move the gun, so place it by the settled pose
	if (Anim->IsPureIronsight())
	{
		AimCache[0] = Iron;
		AimCache[1] = Optic;
		bAimCached = true;
	}
	else if (bAimCached)
	{
		Iron = AimCache[0];
		Optic = AimCache[1];
	}
	const FTransform ArmsInRoot = FPArms->GetRelativeTransform();

	float Eye = V->AimEyeDistance;
	const EDHMod Mod = GetInstalledMods().Optic;
	if (Mod == EDHMod::RedDot || Mod == EDHMod::PrismScope) Eye += 4.f + V->OpticEyeOffset;
	if (Mod == EDHMod::SniperScope) Eye += 2.f + V->OpticEyeOffset;
	// sight point on the camera axis, barrel along the view, sights upright (no cant)
	OutAds = (Optic * ArmsInRoot).Inverse() * FTransform(FVector(Eye, 0.f, 0.f));

	// hip: by the iron sight, so an optic does not change where the gun rests
	const FVector Rest = FVector(V->AimEyeDistance, 0.f, 0.f) + Art->FirstPersonHipOffset + V->FPHipOffset;
	OutHip = (Iron * ArmsInRoot).Inverse() * FTransform(Art->FirstPersonHipRotation + V->FPHipRotation, Rest);
}

void ADHCharacter::ApplyCharacterArt()
{
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (USkeletalMesh* Arms = DHAssets::Load(Art->FirstPersonArms))
	{
		FPArms->SetSkeletalMeshAsset(Arms);
		FPArms->SetAnimInstanceClass(UDHFPAnimInstance::StaticClass());
		FPArms->SetRelativeTransform(Art->FirstPersonArmsTransform);
		for (const FName& Bone : Art->FirstPersonHiddenBones)
		{
			FPArms->HideBoneByName(Bone, EPhysBodyOp::PBO_None);
		}
	}
	USkeletalMesh* Body = DHAssets::Load(Art->PlayerMesh);
	bHasCustomBody = Body != nullptr;
	if (!bHasCustomBody)
	{
		return;
	}
	GetMesh()->SetSkeletalMeshAsset(Body);
	GetMesh()->SetRelativeTransform(Art->PlayerMeshTransform);
	bRifleBody = Art->bPlayerRifleAnims && !Art->Bandit.Run.IsNull() && !Art->Bandit.Idle.IsNull();
	if (bRifleBody)
	{
		// what others see: a survivor carrying the gun like the bandits do
		GetMesh()->SetAnimInstanceClass(UDHNPCAnimInstance::StaticClass());
		if (UDHNPCAnimInstance* Anim = RifleAnim())
		{
			Anim->SetAnims(Art->Bandit);
		}
	}
	else if (UClass* Anim = DHAssets::LoadClass(Art->PlayerAnimClass))
	{
		GetMesh()->SetAnimInstanceClass(Anim);
	}
	// bones must update on the server too, the head hitbox follows them
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// keep the primitive hitboxes for hit detection, just hide them
	BodyMesh->SetHiddenInGame(true);
	HeadMesh->SetHiddenInGame(true);
	ThirdPersonGun->SetHiddenInGame(true);
	if (GetMesh()->DoesSocketExist(Art->HeadBone))
	{
		HeadMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->HeadBone);
		HeadMesh->SetRelativeLocation(FVector(8.f, 0.f, 0.f));
	}
	if (GetMesh()->DoesSocketExist(Art->HandSocket))
	{
		TPWeaponStatic->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->HandSocket);
		TPWeaponSkeletal->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Art->HandSocket);
	}
}

FVector ADHCharacter::GetMuzzleLocation(bool bFirstPerson) const
{
	if (bHasCustomWeapon)
	{
		if (const FDHWeaponVisual* V = UDHAssetSettings::Get()->FindWeapon(CurrentWeapon().Id))
		{
			const UPrimitiveComponent* Comp = nullptr;
			if (bFirstPerson) Comp = FPWeaponSkeletal->IsVisible() ? (const UPrimitiveComponent*)FPWeaponSkeletal : (const UPrimitiveComponent*)FPWeaponStatic;
			else              Comp = TPWeaponSkeletal->IsVisible() ? (const UPrimitiveComponent*)TPWeaponSkeletal : (const UPrimitiveComponent*)TPWeaponStatic;
			if (Comp && Comp->DoesSocketExist(V->MuzzleSocket))
			{
				return Comp->GetSocketLocation(V->MuzzleSocket);
			}
		}
	}
	return bFirstPerson ? MuzzleLight->GetComponentLocation() : ThirdPersonGun->GetComponentLocation() + GetActorForwardVector() * 40.f;
}

void ADHCharacter::PlayWeaponSound(bool bReload) const
{
	if (const FDHWeaponVisual* V = UDHAssetSettings::Get()->FindWeapon(CurrentWeapon().Id))
	{
		USoundBase* Sound = DHAssets::Load(bReload ? V->ReloadSound : V->FireSound);
		const bool bSuppressed = !bReload && DHData::IsSuppressed(GetActiveWeaponId(), GetInstalledMods());
		DHAssets::PlaySound3D(this, Sound, GetActorLocation(), bReload ? 1500.f : CurrentWeapon().NoiseRadius, bSuppressed ? 0.45f : 1.f);
	}
	// the spent case lands a moment later (a shotgun's shell when it is pumped out)
	const EDHWeaponId Id = CurrentWeapon().Id;
	const bool bShell = Id == EDHWeaponId::Shotgun || Id == EDHWeaponId::Slug || Id == EDHWeaponId::M1982 || Id == EDHWeaponId::CoachGun;
	if (!bReload && GetNetMode() != NM_DedicatedServer)
	{
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		if (USoundBase* Case = DHAssets::Load(bShell && !Art->ShotgunShellSound.IsNull() ? Art->ShotgunShellSound : Art->ShellSound))
		{
			TWeakObjectPtr<const ADHCharacter> Weak(this);
			FTimerHandle Handle;
			GetWorld()->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak, Case]()
			{
				if (const ADHCharacter* Self = Weak.Get())
				{
					DHAssets::PlaySound3D(Self, Case, Self->GetActorLocation() - FVector(0.f, 0.f, 80.f), 900.f, 0.35f);
				}
			}), bShell ? 0.7f : FMath::FRandRange(0.35f, 0.5f), false);
		}
	}
}

namespace
{
	/** Proportions of the placeholder gun built from engine shapes. */
	void PrimitiveGunDims(EDHWeaponId Id, float& BodyLen, float& BarrelLen, float& MagH)
	{
		BodyLen = 0.45f; BarrelLen = 0.35f; MagH = 0.14f;
		switch (Id)
		{
		case EDHWeaponId::Pistol:  BodyLen = 0.20f; BarrelLen = 0.08f; MagH = 0.10f; break;
		case EDHWeaponId::SMG:     BodyLen = 0.32f; BarrelLen = 0.15f; MagH = 0.18f; break;
		case EDHWeaponId::Shotgun: BodyLen = 0.50f; BarrelLen = 0.45f; MagH = 0.04f; break;
		case EDHWeaponId::Sniper:  BodyLen = 0.60f; BarrelLen = 0.55f; MagH = 0.08f; break;
		default: break;
		}
	}

	/** Placeholder shape of an attachment, in "X = forward" space with the origin at its mount point. */
	void PlaceholderAttachment(EDHMod Mod, EDHShape& Shape, FTransform& Xform, FLinearColor& Color)
	{
		Shape = EDHShape::Cube;
		Color = FLinearColor(0.03f, 0.03f, 0.035f);
		switch (Mod)
		{
		case EDHMod::RedDot:      Xform = FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 2.5f), FVector(0.06f, 0.04f, 0.05f)); break;
		case EDHMod::PrismScope:  Xform = FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 3.5f), FVector(0.10f, 0.05f, 0.07f)); break;
		case EDHMod::SniperScope: Shape = EDHShape::Cylinder; Xform = FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.f, 0.f, 4.5f), FVector(0.05f, 0.05f, 0.26f)); break;
		case EDHMod::Suppressor:  Shape = EDHShape::Cylinder; Xform = FTransform(FRotator(90.f, 0.f, 0.f), FVector(9.f, 0.f, 0.f), FVector(0.045f, 0.045f, 0.18f)); break;
		case EDHMod::Laser:       Xform = FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -2.f), FVector(0.08f, 0.03f, 0.03f)); Color = FLinearColor(0.6f, 0.05f, 0.05f); break;
		default:                  Xform = FTransform::Identity; break;
		}
	}

	FName DefaultSocket(int32 AttachIndex)
	{
		static const FName Names[3] = { TEXT("optic"), TEXT("muzzle"), TEXT("accessory") };
		return Names[FMath::Clamp(AttachIndex, 0, 2)];
	}
}

UDHNPCAnimInstance* ADHCharacter::RifleAnim() const
{
	return Cast<UDHNPCAnimInstance>(GetMesh()->GetAnimInstance());
}

namespace
{
	/** Where the muzzle of a gun model sits in its own space (socket, or the far end of its longest side). */
	FVector MuzzleOf(const UStaticMesh* SM, const USkeletalMesh* SK, FName Socket)
	{
		if (SK)
		{
			if (const USkeletalMeshSocket* S = SK->FindSocket(Socket))
			{
				const int32 Bone = SK->GetRefSkeleton().FindBoneIndex(S->BoneName);
				if (Bone != INDEX_NONE)
				{
					return (S->GetSocketLocalTransform() * FAnimationRuntime::GetComponentSpaceTransformRefPose(SK->GetRefSkeleton(), Bone)).GetLocation();
				}
			}
		}
		if (SM)
		{
			if (const UStaticMeshSocket* S = SM->FindSocket(Socket))
			{
				return S->RelativeLocation;
			}
		}
		const FBox B = SK ? SK->GetBounds().GetBox() : SM ? SM->GetBoundingBox() : FBox(FVector(-1.f), FVector(1.f));
		const FVector Size = B.GetSize();
		const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
		FVector Out = FVector::ZeroVector;
		// the barrel is the longer part ahead of the grip (the origin)
		Out[Axis] = FMath::Abs(B.Max[Axis]) >= FMath::Abs(B.Min[Axis]) ? B.Max[Axis] : B.Min[Axis];
		return Out;
	}

	/** The axis (+-X, +-Y, +-Z) a direction mostly runs along. */
	FVector MainAxis(const FVector& V)
	{
		const FVector A = V.GetAbs();
		const int32 Axis = A.X >= A.Y && A.X >= A.Z ? 0 : (A.Y >= A.Z ? 1 : 2);
		FVector Out = FVector::ZeroVector;
		Out[Axis] = V[Axis] >= 0.f ? 1.f : -1.f;
		return Out;
	}
}

FTransform ADHCharacter::RifleGrip(const UStaticMesh* SM, const USkeletalMesh* SK, FName MuzzleSocket) const
{
	// the hand socket was fitted to the bandit's rifle: turn this gun's barrel to run where that one's does
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const USkeletalMesh* Ref = DHAssets::Load(Art->Bandit.Gun);
	const FVector Target = Ref ? MainAxis(MuzzleOf(nullptr, Ref, TEXT("muzzle"))) : FVector(0.f, 1.f, 0.f);
	const FVector Barrel = MainAxis(MuzzleOf(SM, SK, MuzzleSocket));
	FQuat Turn = FQuat::FindBetweenNormals(Barrel, Target);
	if ((Barrel + Target).IsNearlyZero())
	{
		Turn = FQuat(FVector::UpVector, PI); // straight back: turn round the vertical, keep it upright
	}
	return FTransform(Turn);
}

void ADHCharacter::ApplyWeaponVisuals()
{
	const FDHWeaponDef& W = CurrentWeapon();
	const bool bHasWeapon = W.Id != EDHWeaponId::None && !bDead;

	// Custom weapon model?
	const FDHWeaponVisual* Visual = bHasWeapon ? UDHAssetSettings::Get()->FindWeapon(W.Id) : nullptr;
	UStaticMesh* SM = Visual ? DHAssets::Load(Visual->StaticMesh) : nullptr;
	USkeletalMesh* SK = (Visual && !SM) ? DHAssets::Load(Visual->SkeletalMesh) : nullptr;
	bHasCustomWeapon = SM || SK;
	FPWeaponStatic->SetStaticMesh(SM);
	TPWeaponStatic->SetStaticMesh(SM);
	FPWeaponSkeletal->SetSkeletalMeshAsset(SK);
	TPWeaponSkeletal->SetSkeletalMeshAsset(SK);
	FPWeaponStatic->SetVisibility(SM != nullptr);
	TPWeaponStatic->SetVisibility(SM != nullptr && bHasCustomBody);
	FPWeaponSkeletal->SetVisibility(SK != nullptr);
	TPWeaponSkeletal->SetVisibility(SK != nullptr && bHasCustomBody);
	// First person arms hold template weapons; everything else floats in front of the camera
	UDHFPAnimInstance* ArmsAnim = GetArmsAnim();
	if (ArmsAnim && Visual && bHasCustomWeapon)
	{
		ArmsAnim->SetAnimSet(Visual->FPAnimPrefix);
	}
	const FName HandBone = UDHAssetSettings::Get()->FirstPersonWeaponBone;
	const bool bWasArms = bArmsMode;
	bArmsMode = ArmsAnim && ArmsAnim->HasAnims() && Visual && bHasCustomWeapon && !Visual->FPAnimPrefix.IsEmpty()
		&& FPArms->DoesSocketExist(HandBone)
		&& !bEditorOpen; // the workbench shows the bare gun turned sideways
	FPArms->SetVisibility(bArmsMode);
	USceneComponent* FPGun[2] = { FPWeaponStatic, FPWeaponSkeletal };
	for (USceneComponent* G : FPGun)
	{
		if (bArmsMode)
		{
			G->AttachToComponent(FPArms, FAttachmentTransformRules::SnapToTargetNotIncludingScale, HandBone);
		}
		else if (G->GetAttachParent() != WeaponRoot)
		{
			G->AttachToComponent(WeaponRoot, FAttachmentTransformRules::KeepRelativeTransform);
		}
	}
	if (bArmsMode != bWasArms || W.Id != LastVisualWeapon)
	{
		bAimCached = false;
		if (bArmsMode && !bWasArms && IsLocallyControlled() || bArmsMode && W.Id != LastVisualWeapon && IsLocallyControlled())
		{
			ArmsAnim->PlayEquip();
		}
	}
	LastVisualWeapon = W.Id;
	if (Visual)
	{
		const FTransform FPXform = bArmsMode ? FTransform(Visual->FPGripRotation, Visual->FPGripOffset) : Visual->FirstPersonTransform;
		FPWeaponStatic->SetRelativeTransform(FPXform);
		FPWeaponSkeletal->SetRelativeTransform(FPXform);
		const FTransform TPXform = bRifleBody ? RifleGrip(SM, SK, Visual->MuzzleSocket) : Visual->ThirdPersonTransform;
		TPWeaponStatic->SetRelativeTransform(TPXform);
		TPWeaponSkeletal->SetRelativeTransform(TPXform);
	}

	const bool bPrimitiveGun = bHasWeapon && !bHasCustomWeapon;
	GunBody->SetVisibility(bPrimitiveGun);
	GunBarrel->SetVisibility(bPrimitiveGun);
	GunMag->SetVisibility(bPrimitiveGun);
	GunSight->SetVisibility(bPrimitiveGun);
	ThirdPersonGun->SetVisibility(bHasWeapon && !(bHasCustomWeapon && bHasCustomBody));

	float BodyLen, BarrelLen, MagH;
	PrimitiveGunDims(W.Id, BodyLen, BarrelLen, MagH);
	if (bPrimitiveGun)
	{
		GunBody->SetRelativeScale3D(FVector(BodyLen, 0.06f, 0.09f));
		GunBody->SetRelativeLocation(FVector(BodyLen * 50.f - 10.f, 0.f, 0.f));
		GunBarrel->SetRelativeScale3D(FVector(0.03f, 0.03f, BarrelLen));
		GunBarrel->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		GunBarrel->SetRelativeLocation(FVector(BodyLen * 100.f - 10.f + BarrelLen * 50.f, 0.f, 2.f));
		// extended mag hangs lower
		const float Mag = MagH * (W.MagSize > DHData::GetWeapon(W.Id).MagSize ? 1.6f : 1.f);
		GunMag->SetRelativeScale3D(FVector(0.05f, 0.04f, Mag));
		GunMag->SetRelativeLocation(FVector(BodyLen * 30.f, 0.f, -Mag * 50.f - 3.f));
		GunSight->SetRelativeScale3D(W.Id == EDHWeaponId::Sniper ? FVector(0.22f, 0.04f, 0.04f) : FVector(0.04f, 0.02f, 0.03f));
		GunSight->SetRelativeLocation(FVector(W.Id == EDHWeaponId::Sniper ? 15.f : 0.f, 0.f, 6.5f));
		MuzzleLight->SetRelativeLocation(FVector(BodyLen * 100.f + BarrelLen * 100.f, 0.f, 2.f));
		ThirdPersonGun->SetRelativeScale3D(FVector(BodyLen + BarrelLen, 0.06f, 0.1f));
	}
	ApplyAttachmentVisuals(bHasWeapon, bPrimitiveGun, BodyLen, BarrelLen);
}

void ADHCharacter::ApplyAttachmentVisuals(bool bHasWeapon, bool bPrimitiveGun, float BodyLen, float BarrelLen)
{
	// The owner sees the workbench preview while the editor is open, everyone else the installed parts
	const FDHWeaponMods& FPMods = bEditorOpen ? PreviewMods : GetInstalledMods();
	const FDHWeaponMods& TPMods = GetInstalledMods();
	const EDHMod FPParts[3] = { FPMods.Optic, FPMods.Muzzle, FPMods.Underbarrel };
	if (FPMods.Optic != LastVisualOptic)
	{
		LastVisualOptic = FPMods.Optic;
		bAimCached = false;
	}
	const EDHMod TPParts[3] = { TPMods.Optic, TPMods.Muzzle, TPMods.Underbarrel };
	for (int32 i = 0; i < 3; ++i)
	{
		UpdateAttachment(FPAttach[i], bHasWeapon ? FPParts[i] : EDHMod::None, true, bPrimitiveGun, BodyLen, BarrelLen);
		UpdateAttachment(TPAttach[i], bHasWeapon ? TPParts[i] : EDHMod::None, false, bPrimitiveGun, BodyLen, BarrelLen);
	}
	// the built-in iron sight makes room for an optic
	if (bPrimitiveGun && FPMods.Optic != EDHMod::None)
	{
		GunSight->SetVisibility(false);
	}
	ApplySkin(bHasWeapon ? FPMods.Skin : 0);
}

void ADHCharacter::UpdateAttachment(UStaticMeshComponent* Comp, EDHMod Mod, bool bFirstPerson, bool bPrimitiveGun, float BodyLen, float BarrelLen)
{
	if (Mod == EDHMod::None)
	{
		Comp->SetVisibility(false);
		return;
	}
	const int32 Index = (int32)DHData::GetMod(Mod).Slot; // Optic 0, Muzzle 1, Underbarrel 2
	USceneComponent* Gun = nullptr;
	if (bFirstPerson)
	{
		Gun = FPWeaponSkeletal->IsVisible() ? (USceneComponent*)FPWeaponSkeletal : (FPWeaponStatic->IsVisible() ? (USceneComponent*)FPWeaponStatic : nullptr);
	}
	else
	{
		Gun = TPWeaponSkeletal->IsVisible() ? (USceneComponent*)TPWeaponSkeletal : (TPWeaponStatic->IsVisible() ? (USceneComponent*)TPWeaponStatic : nullptr);
		if (!Gun)
		{
			Comp->SetVisibility(false); // other players only see a box gun, skip tiny parts
			return;
		}
	}

	const FDHModVisual* Art = UDHAssetSettings::Get()->ModVisuals.Find(Mod);
	UStaticMesh* Model = Art ? DHAssets::Load(Art->Mesh) : nullptr;
	const FName Socket = (Art && Art->Socket != NAME_None) ? Art->Socket : DefaultSocket(Index);

	if (Gun && Gun->DoesSocketExist(Socket))
	{
		Comp->AttachToComponent(Gun, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
		if (Model)
		{
			Comp->SetStaticMesh(Model);
			Comp->EmptyOverrideMaterials();
			Comp->SetRelativeTransform(Art->Offset);
		}
		else
		{
			// weapon sockets follow the weapon's axes: FPS template guns point along +Y
			EDHShape Shape; FTransform Xform; FLinearColor Color;
			PlaceholderAttachment(Mod, Shape, Xform, Color);
			DHAssets::Setup(Comp, Shape, Color);
			Comp->SetRelativeTransform(Xform * FTransform(FRotator(0.f, 90.f, 0.f)));
		}
		Comp->SetVisibility(true);
		return;
	}
	if (bFirstPerson && bPrimitiveGun)
	{
		// mount points on the placeholder gun (WeaponRoot space, X forward)
		FVector Mount;
		switch (Index)
		{
		case 0:  Mount = FVector(BodyLen * 30.f, 0.f, 4.5f); break;
		case 1:  Mount = FVector(BodyLen * 100.f - 10.f + BarrelLen * 100.f, 0.f, 2.f); break;
		default: Mount = FVector(BodyLen * 60.f, 0.f, -4.5f); break;
		}
		EDHShape Shape; FTransform Xform; FLinearColor Color;
		PlaceholderAttachment(Mod, Shape, Xform, Color);
		Comp->AttachToComponent(WeaponRoot, FAttachmentTransformRules::KeepRelativeTransform);
		if (Model)
		{
			Comp->SetStaticMesh(Model);
			Comp->EmptyOverrideMaterials();
			Comp->SetRelativeTransform(Art->Offset * FTransform(FRotator(0.f, -90.f, 0.f), Mount)); // Y-forward model on an X-forward gun
		}
		else
		{
			DHAssets::Setup(Comp, Shape, Color);
			Comp->SetRelativeTransform(Xform * FTransform(Mount));
		}
		Comp->SetVisibility(true);
		return;
	}
	Comp->SetVisibility(false);
}

void ADHCharacter::ApplySkin(uint8 Skin)
{
	const FDHWeaponDef& W = CurrentWeapon();
	if (!bHasCustomWeapon)
	{
		DHAssets::Tint(GunBody, DHData::SkinColor(Skin, W.Color));
		return;
	}
	const TArray<TSoftObjectPtr<UMaterialInterface>>& Skins = UDHAssetSettings::Get()->WeaponSkins;
	UMaterialInterface* SkinMat = Skins.IsValidIndex(Skin - 1) ? DHAssets::Load(Skins[Skin - 1]) : nullptr;
	UMeshComponent* Comps[4] = { FPWeaponSkeletal, TPWeaponSkeletal, FPWeaponStatic, TPWeaponStatic };
	for (UMeshComponent* C : Comps)
	{
		C->EmptyOverrideMaterials();
		if (Skin == 0 || C->GetNumMaterials() == 0)
		{
			continue;
		}
		if (SkinMat)
		{
			C->SetMaterial(0, SkinMat);
		}
		else if (UMaterialInterface* Base = C->GetMaterial(0))
		{
			// no skin material set: tint the existing paint (FPS template: "Base Color")
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, C);
			const FLinearColor Color = DHData::SkinColor(Skin, W.Color);
			MID->SetVectorParameterValue(TEXT("Base Color"), Color);
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, MID);
		}
	}
}

void ADHCharacter::OnRep_Weapons()
{
	ApplyWeaponVisuals();
}

// ============================================================================
// Weapons: reload / slots
// ============================================================================

const FDHWeaponDef& ADHCharacter::CurrentWeapon() const
{
	const uint8 S = ActiveSlot < 2 ? ActiveSlot : 0;
	CachedWeapon = DHData::ApplyMods(DHData::GetWeapon(Slots[S]), Mods[S]);
	if (const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>())
	{
		FDHWeaponDef& W = CachedWeapon;
		W.Damage *= 1.f + 0.12f * PS->GetPerk(EDHPerk::HollowPoints);
		W.HeadMultiplier *= 1.f + 0.25f * PS->GetPerk(EDHPerk::Deadeye);
		W.ReloadTime *= 1.f - 0.2f * PS->GetPerk(EDHPerk::QuickHands);
		if (HasBoost(EDHBoost::QuickHands)) W.ReloadTime *= 0.5f;
		const float Steady = 1.f - 0.2f * PS->GetPerk(EDHPerk::SteadyAim);
		W.RecoilPitch *= Steady;
		W.RecoilYaw *= Steady;
		W.HipSpread *= Steady;
		W.AdsSpread *= Steady;
	}
	return CachedWeapon;
}

int32 ADHCharacter::ReserveAmmo() const
{
	const FDHWeaponDef& W = CurrentWeapon();
	return W.AmmoItem != EDHItem::None ? Inventory->GetCount(W.AmmoItem) : 0;
}

float ADHCharacter::GetReloadProgress() const
{
	if (!bReloading)
	{
		return 0.f;
	}
	const float T = CurrentWeapon().ReloadTime;
	return FMath::Clamp((GetWorld()->GetTimeSeconds() - ReloadStartTime) / FMath::Max(0.1f, T), 0.f, 1.f);
}

void ADHCharacter::ReloadPressed()
{
	if (Screen != EDHScreen::None)
	{
		ScreenDropSelected(); // R / gamepad X
		return;
	}
	const FDHWeaponDef& W = CurrentWeapon();
	if (bDead || bEditorOpen || bReloading || W.Id == EDHWeaponId::None || MagAmmo[ActiveSlot] >= W.MagSize || ReserveAmmo() <= 0)
	{
		return;
	}
	ReloadStartTime = GetWorld()->GetTimeSeconds();
	ReleaseTrigger();
	PlayWeaponSound(true);
	ServerReload();
}

void ADHCharacter::ServerReload_Implementation()
{
	const FDHWeaponDef& W = CurrentWeapon();
	if (bDead || bReloading || W.Id == EDHWeaponId::None || MagAmmo[ActiveSlot] >= W.MagSize || ReserveAmmo() <= 0)
	{
		return;
	}
	bReloading = true;
	ReloadStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(ReloadTimer, this, &ADHCharacter::FinishReload, W.ReloadTime, false);
}

void ADHCharacter::FinishReload()
{
	const FDHWeaponDef& W = CurrentWeapon();
	bReloading = false;
	if (W.Id == EDHWeaponId::None)
	{
		return;
	}
	const int32 Need = W.MagSize - MagAmmo[ActiveSlot];
	MagAmmo[ActiveSlot] += Inventory->Remove(W.AmmoItem, Need);
}

void ADHCharacter::SelectSlot(uint8 Slot)
{
	if (bDead || Slot > 1 || Slot == ActiveSlot || Slots[Slot] == EDHWeaponId::None)
	{
		return;
	}
	ActiveSlot = Slot; // predicted
	PreviewMods = Mods[Slot];
	LastFireTime = GetWorld()->GetTimeSeconds() - 60.f / CurrentWeapon().RPM + 0.35f; // swap delay
	ApplyWeaponVisuals();
	PlayLocal(UDHAssetSettings::Get()->EquipSound, 0.6f);
	ServerSelectSlot(Slot);
}

void ADHCharacter::ServerSelectSlot_Implementation(uint8 Slot)
{
	if (Slot > 1 || Slots[Slot] == EDHWeaponId::None)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	bReloading = false;
	ActiveSlot = Slot;
	ApplyWeaponVisuals();
}

void ADHCharacter::CycleSpareWeapon()
{
	if (!bDead && Screen == EDHScreen::None)
	{
		ServerCycleSpare();
	}
}

void ADHCharacter::ServerCycleSpare_Implementation()
{
	const EDHItem Spare = Inventory->FirstSpareWeapon();
	if (Spare == EDHItem::None || bDead)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	bReloading = false;

	// put the current weapon (and its loaded rounds) back into the bag
	const FDHWeaponDef& Old = CurrentWeapon();
	if (Old.Id != EDHWeaponId::None)
	{
		Inventory->Add(DHData::ItemFromWeapon(Old.Id), 1);
		Inventory->Add(Old.AmmoItem, MagAmmo[ActiveSlot]);
	}
	Inventory->Remove(Spare, 1);
	Slots[ActiveSlot] = DHData::WeaponFromItem(Spare);
	MagAmmo[ActiveSlot] = 0;
	Mods[ActiveSlot] = FactoryMods(Slots[ActiveSlot]); // the stored weapon is just an item, its attachments are lost
	ApplyWeaponVisuals();
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->ClientNotify(FString::Printf(TEXT("Equipped %s"), CurrentWeapon().Name), FLinearColor::White);
	}
}

void ADHCharacter::ReceiveWeapon(EDHWeaponId Id)
{
	const FDHWeaponDef& W = DHData::GetWeapon(Id);
	for (int32 i = 0; i < 2; ++i)
	{
		if (Slots[i] == Id)
		{
			Inventory->Add(W.AmmoItem, W.MagSize); // duplicate -> take its ammo
			return;
		}
	}
	for (int32 i = 0; i < 2; ++i)
	{
		if (Slots[i] == EDHWeaponId::None)
		{
			Slots[i] = Id;
			MagAmmo[i] = W.MagSize / 2;
			Mods[i] = FactoryMods(Id);
			ApplyWeaponVisuals();
			return;
		}
	}
	Inventory->Add(DHData::ItemFromWeapon(Id), 1); // both slots full -> spare (press T to swap)
}

void ADHCharacter::ArenaGiveWeapon(EDHWeaponId Id)
{
	const FDHWeaponDef& W = DHData::GetWeapon(Id);
	if (Id == EDHWeaponId::None || Slots[0] == Id || Slots[1] == Id)
	{
		return;
	}
	// a free slot, else the gun in your hands makes room
	int32 Slot = Slots[0] == EDHWeaponId::None ? 0 : Slots[1] == EDHWeaponId::None ? 1 : (ActiveSlot < 2 ? ActiveSlot : 0);
	Slots[Slot] = Id;
	Mods[Slot] = FactoryMods(Id);
	MagAmmo[Slot] = DHData::ApplyMods(W, Mods[Slot]).MagSize;
	ActiveSlot = Slot;
	bReloading = false;
	ArenaRefillAmmo(Id);
	ApplyWeaponVisuals();
	ForceNetUpdate();
}

bool ADHCharacter::ArenaRefillAmmo(EDHWeaponId Id)
{
	const FDHWeaponDef& W = DHData::GetWeapon(Id);
	if (W.AmmoItem == EDHItem::None)
	{
		return false;
	}
	// six magazines spare (guns of the same calibre share them)
	const int32 Want = FMath::Min(W.MagSize * 6, 400);
	const int32 Have = Inventory->GetCount(W.AmmoItem);
	if (Have >= Want)
	{
		return false;
	}
	Inventory->Add(W.AmmoItem, Want - Have);
	return true;
}

void ADHCharacter::ArenaFillUp()
{
	for (int32 i = 0; i < 2; ++i)
	{
		if (Slots[i] != EDHWeaponId::None)
		{
			ArenaRefillAmmo(Slots[i]);
		}
	}
	const int32 Nades = Inventory->GetCount(EDHItem::Grenade);
	if (Nades < 4)
	{
		Inventory->Add(EDHItem::Grenade, 4 - Nades);
	}
}

bool ADHCharacter::ArenaForge()
{
	const uint8 Slot = ActiveSlot < 2 ? ActiveSlot : 0;
	if (Slots[Slot] == EDHWeaponId::None || Mods[Slot].Tier >= 3)
	{
		return false;
	}
	Mods[Slot].Tier = 3;
	MagAmmo[Slot] = DHData::ApplyMods(DHData::GetWeapon(Slots[Slot]), Mods[Slot]).MagSize;
	ArenaRefillAmmo(Slots[Slot]);
	ApplyWeaponVisuals();
	ForceNetUpdate();
	return true;
}

void ADHCharacter::GiveBoost(EDHBoost Boost)
{
	Boosts |= 1 << (uint8)Boost;
	UpdateMoveSpeed();
	ForceNetUpdate();
}

void ADHCharacter::GiveStarterKit(uint8 Kit)
{
	// keep in step with the kit table in DHStats.cpp (the menu lists what is handed out here)
	Survival->ResetVitals();
	Inventory->Items.Reset();
	MeleeItem = EDHItem::None;
	SelectedThrowable = EDHItem::Grenade;
	// the hunter and the soldier carry a long gun first, everyone has the pistol
	const EDHWeaponId Long = Kit == DHKit::Hunter ? EDHWeaponId::Sniper : Kit == DHKit::Soldier ? EDHWeaponId::M4A4 : EDHWeaponId::None;
	Slots[0] = Long != EDHWeaponId::None ? Long : EDHWeaponId::Pistol;
	Slots[1] = Long != EDHWeaponId::None ? EDHWeaponId::Pistol : EDHWeaponId::None;
	for (int32 i = 0; i < 2; ++i)
	{
		MagAmmo[i] = Slots[i] != EDHWeaponId::None ? DHData::GetWeapon(Slots[i]).MagSize : 0;
		Mods[i] = Slots[i] != EDHWeaponId::None ? FactoryMods(Slots[i]) : FDHWeaponMods();
	}
	ActiveSlot = 0;
	Inventory->Add(EDHItem::AmmoPistol, 16);
	Inventory->Add(EDHItem::Food, 1);
	Inventory->Add(EDHItem::Water, 1);
	Inventory->Add(EDHItem::Bandage, 1);
	switch (Kit)
	{
	case DHKit::Medic:
		Inventory->Add(EDHItem::Medkit, 1);
		Inventory->Add(EDHItem::Bandage, 2);
		Inventory->Add(EDHItem::Antibiotics, 1);
		Inventory->Add(EDHItem::Food, 1);
		Inventory->Add(EDHItem::Water, 1);
		break;
	case DHKit::Builder:
		Inventory->Add(EDHItem::Wood, 14);
		Inventory->Add(EDHItem::Scrap, 8);
		Inventory->Add(EDHItem::Electronics, 2);
		Inventory->Add(EDHItem::Claymore, 1);
		break;
	case DHKit::Brawler:
		Inventory->Add(EDHItem::FireAxe, 1);
		MeleeItem = EDHItem::FireAxe;
		Inventory->Add(EDHItem::Bandage, 1);
		Survival->Armor = 50.f;
		break;
	case DHKit::Hunter:
		Mods[0].Optic = EDHMod::SniperScope;
		Inventory->Add(EDHItem::AmmoSniper, 10);
		Inventory->Add(EDHItem::Knife, 1);
		MeleeItem = EDHItem::Knife;
		break;
	case DHKit::Demolition:
		Inventory->Add(EDHItem::Grenade, 3);
		Inventory->Add(EDHItem::Molotov, 2);
		Inventory->Add(EDHItem::Claymore, 2);
		break;
	case DHKit::Soldier:
		Inventory->Add(DHData::GetWeapon(EDHWeaponId::M4A4).AmmoItem, 60);
		Inventory->Add(EDHItem::Grenade, 1);
		Survival->Armor = 50.f;
		break;
	default:
		Inventory->Add(EDHItem::Grenade, 1);
		Inventory->Add(EDHItem::Wood, 4);
		Inventory->Add(EDHItem::Scrap, 2);
		break;
	}
	if (ADHPlayerState* KitPS = GetPlayerState<ADHPlayerState>())
	{
		KitPS->StarterKit = Kit;
	}
	UE_LOG(LogTemp, Log, TEXT("Starter kit %d: %s %d, %s %d, armor %.0f"), Kit, CurrentWeapon().Name, MagAmmo[0],
		DHData::GetWeapon(Slots[1]).Name, MagAmmo[1], Survival->Armor);
	ApplyPerks();
	Survival->Heal(1000.f);
	ApplyWeaponVisuals();
}

void ADHCharacter::ArenaStartKit()
{
	Survival->ResetVitals();
	Inventory->Items.Reset();
	Inventory->Add(EDHItem::Knife, 1);
	MeleeItem = EDHItem::Knife;
	SelectedThrowable = EDHItem::Grenade;
	Slots[0] = EDHWeaponId::Pistol;
	Slots[1] = EDHWeaponId::None;
	Mods[0] = FactoryMods(EDHWeaponId::Pistol);
	Mods[1] = FDHWeaponMods();
	MagAmmo[0] = DHData::GetWeapon(EDHWeaponId::Pistol).MagSize;
	MagAmmo[1] = 0;
	ActiveSlot = 0;
	Inventory->Add(EDHItem::AmmoPistol, 40);
	Inventory->Add(EDHItem::Grenade, 2);
	Boosts = 0;
	ApplyPerks();
	Survival->Heal(1000.f);
	UpdateMoveSpeed();
	ApplyWeaponVisuals();
}

// ============================================================================
// Items / interaction
// ============================================================================

void ADHCharacter::RequestUseItem(EDHItem Item)
{
	if (!bDead && Inventory->Has(Item, 1))
	{
		ServerUseItem(Item);
	}
}

void ADHCharacter::UseBestHeal()
{
	// the most urgent thing first; nothing is used up when it would not help
	const bool bHurt = Survival->Health < Survival->MaxHealthRep - 5.f;
	if (Survival->bBleeding && Inventory->Has(EDHItem::Bandage, 1)) { UseBandage(); return; }
	if (Survival->bBleeding && Inventory->Has(EDHItem::Medkit, 1)) { UseMedkit(); return; }
	if (Survival->bInfected && Inventory->Has(EDHItem::Antibiotics, 1)) { UseAntibiotics(); return; }
	if (bHurt && Survival->Health < Survival->MaxHealthRep * 0.6f && Inventory->Has(EDHItem::Medkit, 1)) { UseMedkit(); return; }
	if (bHurt && Inventory->Has(EDHItem::Bandage, 1)) { UseBandage(); return; }
	if (bHurt && Inventory->Has(EDHItem::Medkit, 1)) { UseMedkit(); return; }
	const bool bThirsty = Survival->Thirst < 85.f && Inventory->Has(EDHItem::Water, 1);
	const bool bHungry = Survival->Hunger < 85.f && Inventory->Has(EDHItem::Food, 1);
	if (bThirsty && (!bHungry || Survival->Thirst <= Survival->Hunger)) { UseWater(); return; }
	if (bHungry) { UseFood(); return; }
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->PushMessage(TEXT("Nothing to use right now"), FLinearColor(0.8f, 0.8f, 0.8f));
	}
}

void ADHCharacter::UseSuppliesPad()
{
	if (!bDead && !IsPanelOpen() && !bBuildMode)
	{
		UseBestHeal();
	}
}

void ADHCharacter::Rumble(float Intensity, float Duration, bool bPhone) const
{
	if (!IsLocallyControlled())
	{
		return;
	}
	if (!DHInput::IsUsingGamepad())
	{
		// phones buzz only for hits, blasts and heavy guns (a buzz on every shot gets old), and gentler
		if (!bPhone || !FDHUserSettings::Get().bVibration || !FDHUserSettings::IsTouchDevice())
		{
			return;
		}
		Intensity *= 0.75f;
		Duration = FMath::Min(Duration, 0.3f);
	}
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->PlayDynamicForceFeedback(FMath::Clamp(Intensity, 0.f, 1.f), Duration, true, true, true, true);
	}
}

void ADHCharacter::ServerUseItem_Implementation(EDHItem Item)
{
	if (bDead || Inventory->Remove(Item, 1) == 0)
	{
		return;
	}
	const bool bCampaignGame = ADHGameState::IsCampaign(this);
	if (bDowned)
	{
		// on the ground only a medkit helps, and it takes a while to patch yourself up
		if (Item != EDHItem::Medkit || Reviver)
		{
			Inventory->Add(Item, 1);
			return;
		}
		const AGameStateBase* ReviveGS = GetWorld()->GetGameState();
		Reviver = this;
		ReviveStart = ReviveGS ? ReviveGS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
		ForceNetUpdate();
		MulticastFoley(DHFoley::Medical);
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
		{
			PC->ClientNotify(TEXT("Du verbindest dich selbst..."), FLinearColor(0.6f, 1.f, 0.6f));
		}
		return;
	}
	FString Msg;
	switch (Item)
	{
	case EDHItem::Food:        Survival->Eat(45.f);   Msg = TEXT("Ate canned food"); break;
	case EDHItem::Water:       Survival->Drink(50.f); Msg = TEXT("Drank water"); break;
	case EDHItem::Bandage:     Survival->StopBleeding(); Survival->Heal(15.f); Msg = TEXT("Bandaged - bleeding stopped"); break;
	case EDHItem::Medkit:
		Survival->StopBleeding();
		// a campaign's medkit patches up most of what is missing, and the next time down is not the last
		Survival->Heal(bCampaignGame ? FMath::Max(60.f, 0.8f * (Survival->MaxHealth - Survival->Health)) : 60.f);
		if (bCampaignGame)
		{
			DownCount = 0;
		}
		Msg = TEXT("Used medkit");
		break;
	case EDHItem::Antibiotics: Survival->Cure(); Msg = TEXT("Infection cured"); break;
	case EDHItem::RawMeat:
		Survival->Eat(15.f);
		if (FMath::FRand() < 0.35f)
		{
			Survival->bInfected = true;
			Msg = TEXT("Ate raw meat - you feel sick (infected)");
		}
		else
		{
			Msg = TEXT("Ate raw meat - cook it next time");
		}
		break;
	default:
		Inventory->Add(Item, 1); // not usable, give it back
		return;
	}
	MulticastFoley(Item == EDHItem::Water ? DHFoley::Drink : Item == EDHItem::Food || Item == EDHItem::RawMeat ? DHFoley::Eat : DHFoley::Medical);
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->ClientNotify(Msg, FLinearColor(0.6f, 1.f, 0.6f));
	}
}

void ADHCharacter::TickInteractTrace()
{
	FocusedLoot = nullptr;
	FocusedBench = nullptr;
	FocusedTrader = nullptr;
	FocusedPiece = nullptr;
	FocusedStation = nullptr;
	// a campaign: a downed teammate close by is helped up first
	FocusedDowned = nullptr;
	if (!bDowned && ADHGameState::IsCampaign(this))
	{
		float BestDown = FMath::Square(200.f);
		for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
			if (*It != this && It->bDowned && !It->bDead && !It->Reviver && D < BestDown)
			{
				BestDown = D;
				FocusedDowned = *It;
			}
		}
	}
	// the chest screen closes when you walk away from the chest
	if (Screen == EDHScreen::Chest && (!OpenChest.IsValid() || FVector::Dist(OpenChest->GetActorLocation(), GetActorLocation()) > 450.f))
	{
		OpenChest = nullptr;
		CloseScreen();
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHInteract), false, this);
	const FVector Start = Camera->GetComponentLocation();
	if (GetWorld()->SweepSingleByChannel(Hit, Start, Start + Camera->GetForwardVector() * 260.f, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(12.f), Params))
	{
		ADHLootContainer* Loot = Cast<ADHLootContainer>(Hit.GetActor());
		if (Loot && !Loot->bEmpty)
		{
			FocusedLoot = Loot;
		}
		FocusedBench = Cast<ADHWorkbench>(Hit.GetActor());
		FocusedTrader = Cast<ADHTrader>(Hit.GetActor());
		ADHBuildable* Piece = Cast<ADHBuildable>(Hit.GetActor());
		FocusedPiece = Piece && Piece->HasUse() ? Piece : nullptr;
		ADHArenaStation* Station = Cast<ADHArenaStation>(Hit.GetActor());
		FocusedStation = Station && !Station->GetPrompt(this).IsEmpty() ? Station : nullptr;
	}
	// Last Stand: a breach with boards off, close by (the boards let bullets through, so no trace finds them)
	FocusedBreach = nullptr;
	if (!FocusedStation && ADHGameState::IsWaves(this))
	{
		float Best = FMath::Square(190.f);
		for (TActorIterator<ADHArenaBreach> It(GetWorld()); It; ++It)
		{
			const float D = FVector::DistSquared2D(It->GetActorLocation(), GetActorLocation());
			if (It->CanRepair() && D < Best)
			{
				Best = D;
				FocusedBreach = *It;
			}
		}
	}
}

void ADHCharacter::InteractPressed()
{
	if (bDead || bDowned)
	{
		return;
	}
	if (FocusedDowned && !bEditorOpen && Screen == EDHScreen::None)
	{
		ServerRevive(FocusedDowned);
		return;
	}
	if (bEditorOpen)
	{
		EditorInstall();
		return;
	}
	if (Screen != EDHScreen::None)
	{
		ScreenUseSelected();
		return;
	}
	if (FocusedStation)
	{
		ServerUseStation(FocusedStation);
		return;
	}
	if (FocusedBreach)
	{
		ServerRepairBreach(FocusedBreach);
		return;
	}
	if (FocusedBench)
	{
		OpenWeaponEditor();
		return;
	}
	if (FocusedTrader)
	{
		OpenShop();
		return;
	}
	if (FocusedPiece)
	{
		if (FocusedPiece->IsChest())
		{
			OpenChestScreen(FocusedPiece);
		}
		else
		{
			ServerUsePiece(FocusedPiece);
		}
		return;
	}
	if (FocusedLoot)
	{
		ServerInteract(FocusedLoot);
		return;
	}
	// gamepad: Y with nothing in front of you opens a waiting level up (the keyboard has U)
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (DHInput::IsUsingGamepad() && PS && PS->PerkPoints > 0)
	{
		PerksPressed();
	}
}

void ADHCharacter::ServerUseStation_Implementation(ADHArenaStation* Target)
{
	if (!Target || bDead || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > 450.f)
	{
		return;
	}
	Target->Use(this);
}

void ADHCharacter::ServerRepairBreach_Implementation(ADHArenaBreach* Target)
{
	if (!Target || bDead || FVector::Dist2D(Target->GetActorLocation(), GetActorLocation()) > 260.f || !Target->Repair(this))
	{
		return;
	}
	// a few points a board (only ever for boards the infected tore off)
	ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	const ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>();
	if (PS && GM)
	{
		const int32 Points = GM->ArenaPoints(10);
		PS->AddCash(Points);
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
		{
			PC->ClientReward(Points, 0, false);
		}
	}
}

void ADHCharacter::ServerUsePiece_Implementation(ADHBuildable* Target)
{
	if (!Target || bDead || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > 450.f)
	{
		return;
	}
	Target->Use(this);
}

void ADHCharacter::ServerStashMove_Implementation(ADHBuildable* Chest, EDHItem Item, bool bStore)
{
	if (!Chest || !Chest->IsChest() || bDead || Item == EDHItem::None || Item == EDHItem::Cash
		|| FVector::Dist(Chest->GetActorLocation(), GetActorLocation()) > 500.f)
	{
		return;
	}
	if (bStore)
	{
		const int32 Count = Inventory->GetCount(Item);
		if (Count <= 0)
		{
			return;
		}
		if (Chest->StashCount(Item) == 0 && Chest->Stash.Num() >= ADHBuildable::StashKinds)
		{
			if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
			{
				PC->ClientNotify(TEXT("The chest is full"), FLinearColor(1.f, 0.5f, 0.35f));
			}
			return;
		}
		Inventory->Remove(Item, Count);
		Chest->StashAdd(Item, Count);
	}
	else
	{
		const int32 Count = Chest->StashRemove(Item, Chest->StashCount(Item));
		if (Count > 0)
		{
			Inventory->Add(Item, Count);
		}
	}
}

bool ADHCharacter::CanCraft(int32 Recipe, FString* OutWhy) const
{
	if (Recipe < 0 || Recipe >= DHData::NumRecipes())
	{
		return false;
	}
	const FDHRecipeDef& R = DHData::GetRecipe(Recipe);
	TArray<FString> Missing;
	for (int32 i = 0; i < 3; ++i)
	{
		if (R.In[i] != EDHItem::None && !Inventory->Has(R.In[i], R.InCount[i]))
		{
			Missing.Add(FString::Printf(TEXT("%d %s"), R.InCount[i] - Inventory->GetCount(R.In[i]), *DHData::ItemName(R.In[i])));
		}
	}
	const bool bBenchOk = !R.bBench || ADHWorkbench::IsNearAny(GetWorld(), GetActorLocation());
	if (OutWhy)
	{
		*OutWhy = Missing.Num() > 0 ? TEXT("Missing ") + FString::Join(Missing, TEXT(", ")) : (!bBenchOk ? FString(TEXT("Needs a workbench close by")) : FString());
	}
	return Missing.Num() == 0 && bBenchOk;
}

void ADHCharacter::ServerCraft_Implementation(int32 Recipe)
{
	FString Why;
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	if (bDead || Recipe < 0 || Recipe >= DHData::NumRecipes())
	{
		return;
	}
	if (!CanCraft(Recipe, &Why))
	{
		if (PC) PC->ClientNotify(Why, FLinearColor(1.f, 0.5f, 0.35f));
		return;
	}
	const FDHRecipeDef& R = DHData::GetRecipe(Recipe);
	for (int32 i = 0; i < 3; ++i)
	{
		if (R.In[i] != EDHItem::None)
		{
			Inventory->Remove(R.In[i], R.InCount[i]);
		}
	}
	Inventory->Add(R.Out, R.OutCount);
	MulticastCraftFX();
	if (PC) PC->ClientNotify(FString::Printf(TEXT("Crafted %s"), R.Name), FLinearColor(0.7f, 1.f, 0.7f));
	if (PC) PC->ClientStat(DHStat::Crafted, 1);
}

void ADHCharacter::MulticastDeployFX_Implementation(FVector_NetQuantize Location)
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->DeploySound), Location, 1500.f);
	}
}

void ADHCharacter::ServerInteract_Implementation(ADHLootContainer* Container)
{
	if (!Container || bDead || FVector::Dist(Container->GetActorLocation(), GetActorLocation()) > 400.f)
	{
		return;
	}
	Container->LootBy(this);
}

// ============================================================================
// Weapon editor (workbench)
// ============================================================================

void ADHCharacter::OpenWeaponEditor()
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	if (bDead || bEditorOpen || !PC)
	{
		return;
	}
	if (GetActiveWeaponId() == EDHWeaponId::None)
	{
		PC->PushMessage(TEXT("Equip a weapon to modify it"), FLinearColor(1.f, 0.6f, 0.4f));
		return;
	}
	CloseScreen();
	if (bBuildMode)
	{
		ToggleBuildMode();
	}
	if (bAiming)
	{
		bAimToggled = false;
		AimReleased();
	}
	StopSprintInternal();
	ReleaseTrigger();
	bEditorOpen = true;
	bNavHeldX = bNavHeldY = true; // ignore the stick until it is released once
	PreviewMods = GetInstalledMods();

	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	ApplyWeaponVisuals();
}

void ADHCharacter::CloseWeaponEditor()
{
	if (!bEditorOpen)
	{
		return;
	}
	bEditorOpen = false;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
	ApplyWeaponVisuals(); // back to the installed parts
}

void ADHCharacter::EditorStepSlot(int32 Dir)
{
	const int32 Num = (int32)EDHModSlot::MAX;
	EditorSlot = (EDHModSlot)(((int32)EditorSlot + Dir + Num) % Num);
}

void ADHCharacter::EditorStepChoice(int32 Dir)
{
	const TArray<uint8> Choices = DHData::ModChoices(GetActiveWeaponId(), EditorSlot);
	if (Choices.Num() == 0)
	{
		return;
	}
	const int32 Current = FMath::Max(0, Choices.IndexOfByKey(PreviewMods.Get(EditorSlot)));
	PreviewMods.Set(EditorSlot, Choices[(Current + Dir + Choices.Num()) % Choices.Num()]);
	ApplyWeaponVisuals();
}

void ADHCharacter::EditorInstall()
{
	const uint8 Value = PreviewMods.Get(EditorSlot);
	if (bEditorOpen && Value != GetInstalledMods().Get(EditorSlot))
	{
		ServerInstallMod(ActiveSlot, EditorSlot, Value);
	}
}

void ADHCharacter::HandleEditorButton(FName Action)
{
	if (!bEditorOpen)
	{
		return;
	}
	const FString A = Action.ToString();
	auto RowOf = [&A](const TCHAR* Prefix) { return FCString::Atoi(*A.RightChop(FCString::Strlen(Prefix))); };
	if (A == TEXT("EdInstall"))            { EditorInstall(); }
	else if (A == TEXT("EdClose"))         { CloseWeaponEditor(); }
	else if (A == TEXT("EdUp"))            { EditorStepSlot(-1); }
	else if (A == TEXT("EdDown"))          { EditorStepSlot(1); }
	else if (A.StartsWith(TEXT("EdSlot"))) { EditorSlot = (EDHModSlot)FMath::Clamp(RowOf(TEXT("EdSlot")), 0, (int32)EDHModSlot::MAX - 1); }
	else if (A.StartsWith(TEXT("EdPrev"))) { EditorSlot = (EDHModSlot)FMath::Clamp(RowOf(TEXT("EdPrev")), 0, (int32)EDHModSlot::MAX - 1); EditorStepChoice(-1); }
	else if (A.StartsWith(TEXT("EdNext"))) { EditorSlot = (EDHModSlot)FMath::Clamp(RowOf(TEXT("EdNext")), 0, (int32)EDHModSlot::MAX - 1); EditorStepChoice(1); }
}

void ADHCharacter::ClickEditorAt(const FVector2D& ScreenPos)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	ADHHUD* HUD = PC ? Cast<ADHHUD>(PC->GetHUD()) : nullptr;
	if (HUD)
	{
		const FName Action = HUD->HitTestTouchButton(ScreenPos);
		if (Action != NAME_None)
		{
			HandleEditorButton(Action);
		}
	}
}

// ============================================================================
// Inventory and map screen (local, drawn by the HUD)
// ============================================================================

void ADHCharacter::OpenScreen(EDHScreen Page)
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	if (bDead || !PC || !IsLocallyControlled() || Page == EDHScreen::None)
	{
		return;
	}
	CloseWeaponEditor();
	if (bBuildMode)
	{
		ToggleBuildMode();
	}
	if (bAiming)
	{
		bAimToggled = false;
		AimReleased();
	}
	StopSprintInternal();
	ReleaseTrigger();
	const bool bWasOpen = Screen != EDHScreen::None;
	Screen = Page;
	LastScreen = Page;
	if (bWasOpen)
	{
		return; // only the tab changed
	}
	bNavHeldX = bNavHeldY = true; // ignore the stick until it is released once
	InvCursor = FMath::Clamp(InvCursor, 0, FMath::Max(0, GetInventoryList().Num() - 1));
	if (Page == EDHScreen::Chest)
	{
		bChestSide = false;
		ChestCursor = 0;
	}
	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
}

void ADHCharacter::CloseScreen()
{
	if (Screen == EDHScreen::None)
	{
		return;
	}
	Screen = EDHScreen::None;
	ViewPressTime = -1.f;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetShowMouseCursor(false);
		PC->SetInputMode(FInputModeGameOnly());
	}
}

void ADHCharacter::ToggleInventory()
{
	if (Screen == EDHScreen::Inventory) CloseScreen();
	else OpenScreen(EDHScreen::Inventory);
}

void ADHCharacter::ToggleMap()
{
	if (Screen == EDHScreen::Map) CloseScreen();
	else OpenScreen(EDHScreen::Map);
}

void ADHCharacter::OpenChestScreen(ADHBuildable* Chest)
{
	if (Chest && Chest->IsChest())
	{
		OpenChest = Chest;
		OpenScreen(EDHScreen::Chest);
	}
}

void ADHCharacter::ToggleCraft()
{
	if (Screen == EDHScreen::Craft) CloseScreen();
	else OpenScreen(EDHScreen::Craft);
}

TArray<FDHItemStack> ADHCharacter::GetStashList() const
{
	TArray<FDHItemStack> List;
	if (const ADHBuildable* Chest = OpenChest.Get())
	{
		for (const FDHItemStack& S : Chest->Stash)
		{
			if (S.Count > 0 && S.Item != EDHItem::None)
			{
				List.Add(S);
			}
		}
	}
	List.StableSort([](const FDHItemStack& A, const FDHItemStack& B)
	{
		const int32 CA = DHData::ItemCategory(A.Item), CB = DHData::ItemCategory(B.Item);
		return CA != CB ? CA < CB : (uint8)A.Item < (uint8)B.Item;
	});
	return List;
}

void ADHCharacter::CloseMenuPressed()
{
	if (bEditorOpen) CloseWeaponEditor();
	else if (Screen != EDHScreen::None) CloseScreen();
	else OpenScreen(EDHScreen::Inventory);
}

void ADHCharacter::ViewPressed()
{
	if (Screen != EDHScreen::None)
	{
		CloseScreen();
		return;
	}
	ViewPressTime = bDead ? -1.f : GetWorld()->GetRealTimeSeconds();
}

void ADHCharacter::ViewReleased()
{
	// a tap opens the screen; a long press was "ready" and has already happened in Tick
	if (ViewPressTime >= 0.f)
	{
		ViewPressTime = -1.f;
		OpenScreen(LastScreen);
	}
}

void ADHCharacter::SwapWeapon()
{
	if (Screen != EDHScreen::None)
	{
		if (DHInput::IsUsingGamepad()) ScreenNextTab(); // RB
		return;
	}
	if (bBuildMode)
	{
		// RB pages through the build menu; the mouse wheel picks pieces (MouseWheelUp / Down)
		if (DHInput::IsUsingGamepad()) NextBuildCategory();
		return;
	}
	SelectSlot(ActiveSlot == 0 ? 1 : 0);
}

TArray<FDHItemStack> ADHCharacter::GetInventoryList() const
{
	TArray<FDHItemStack> List;
	if (!Inventory)
	{
		return List;
	}
	for (const FDHItemStack& S : Inventory->Items)
	{
		if (S.Count > 0 && S.Item != EDHItem::None && S.Item != EDHItem::Cash)
		{
			List.Add(S);
		}
	}
	List.StableSort([](const FDHItemStack& A, const FDHItemStack& B)
	{
		const int32 CA = DHData::ItemCategory(A.Item), CB = DHData::ItemCategory(B.Item);
		return CA != CB ? CA < CB : (uint8)A.Item < (uint8)B.Item;
	});
	return List;
}

void ADHCharacter::ScreenStep(int32 DX, int32 DY)
{
	if (Screen == EDHScreen::Craft)
	{
		const int32 Num = DHData::NumRecipes();
		CraftCursor = (CraftCursor + DY + DX + Num) % Num;
		return;
	}
	if (Screen == EDHScreen::Chest)
	{
		if (DX != 0)
		{
			bChestSide = !bChestSide;
		}
		const int32 Num = bChestSide ? GetStashList().Num() : GetInventoryList().Num();
		ChestCursor = Num > 0 ? FMath::Clamp(ChestCursor + DY, 0, Num - 1) : 0;
		return;
	}
	if (Screen != EDHScreen::Inventory)
	{
		return;
	}
	const int32 Num = GetInventoryList().Num();
	if (Num == 0)
	{
		InvCursor = 0;
		return;
	}
	const int32 Cols = InventoryColumns;
	InvCursor = FMath::Clamp(InvCursor, 0, Num - 1);
	if (DX != 0)
	{
		InvCursor = (InvCursor + DX + Num) % Num;
		return;
	}
	const int32 Next = InvCursor + DY * Cols;
	if (Next >= 0 && Next < Num)
	{
		InvCursor = Next;
	}
	else if (DY > 0 && InvCursor / Cols < (Num - 1) / Cols)
	{
		InvCursor = Num - 1; // the row below is shorter
	}
}

void ADHCharacter::ScreenUseSelected()
{
	if (bDead)
	{
		return;
	}
	if (Screen == EDHScreen::Craft)
	{
		FString Why;
		if (!CanCraft(CraftCursor, &Why))
		{
			if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
			{
				PC->PushMessage(Why, FLinearColor(1.f, 0.5f, 0.35f));
			}
			return;
		}
		ServerCraft(CraftCursor);
		return;
	}
	if (Screen == EDHScreen::Chest)
	{
		const TArray<FDHItemStack> List = bChestSide ? GetStashList() : GetInventoryList();
		if (OpenChest.IsValid() && List.IsValidIndex(ChestCursor))
		{
			ServerStashMove(OpenChest.Get(), List[ChestCursor].Item, !bChestSide);
		}
		return;
	}
	if (Screen != EDHScreen::Inventory)
	{
		return;
	}
	const TArray<FDHItemStack> List = GetInventoryList();
	if (!List.IsValidIndex(InvCursor))
	{
		return;
	}
	const EDHItem Item = List[InvCursor].Item;
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	switch (DHData::ItemCategory(Item))
	{
	case 0:
		ServerEquipItem(Item);
		return;
	case 2:
	case 3:
		RequestUseItem(Item);
		return;
	default:
		break;
	}
	if (DHData::IsThrowable(Item))
	{
		SelectThrowable(Item);
		return;
	}
	if (Item == EDHItem::Claymore || Item == EDHItem::Turret)
	{
		// straight into build mode with it in your hands
		CloseScreen();
		BuildPiece = Item == EDHItem::Claymore ? EDHBuildPiece::Claymore : EDHBuildPiece::Turret;
		if (!bBuildMode)
		{
			ToggleBuildMode();
		}
		return;
	}
	if (PC)
	{
		PC->PushMessage(DHData::ItemInfo(Item), FLinearColor(0.85f, 0.85f, 0.85f));
	}
}

void ADHCharacter::ScreenDropSelected()
{
	if (Screen != EDHScreen::Inventory || bDead)
	{
		return;
	}
	const TArray<FDHItemStack> List = GetInventoryList();
	if (List.IsValidIndex(InvCursor))
	{
		ServerDropItem(List[InvCursor].Item);
	}
}

void ADHCharacter::ScreenNextTab()
{
	// chest (when one is open), inventory, craft, map
	TArray<EDHScreen> Tabs;
	if (OpenChest.IsValid())
	{
		Tabs.Add(EDHScreen::Chest);
	}
	Tabs.Add(EDHScreen::Inventory);
	Tabs.Add(EDHScreen::Craft);
	Tabs.Add(EDHScreen::Map);
	const int32 At = Tabs.Find(Screen);
	OpenScreen(Tabs[(At + 1) % Tabs.Num()]);
}

void ADHCharacter::ScreenClickAt(const FVector2D& ScreenPos)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	const ADHHUD* HUD = PC ? Cast<ADHHUD>(PC->GetHUD()) : nullptr;
	const FName Action = HUD ? HUD->HitTestTouchButton(ScreenPos) : NAME_None;
	if (Action.ToString().StartsWith(TEXT("Scr")))
	{
		HandleScreenButton(Action);
	}
}

void ADHCharacter::HandleScreenButton(FName Action)
{
	if (Screen == EDHScreen::None)
	{
		return;
	}
	const FString A = Action.ToString();
	if (A.StartsWith(TEXT("ScrItem")))
	{
		const int32 Index = FCString::Atoi(*A.RightChop(7));
		if (Index == InvCursor)
		{
			ScreenUseSelected(); // a second tap on the selected item uses it
		}
		InvCursor = Index;
	}
	else if (A.StartsWith(TEXT("ScrRecipe")))
	{
		const int32 Index = FCString::Atoi(*A.RightChop(9));
		if (Index == CraftCursor)
		{
			ScreenUseSelected();
		}
		CraftCursor = Index;
	}
	else if (A.StartsWith(TEXT("ScrBag")) || A.StartsWith(TEXT("ScrBox")))
	{
		const bool bBox = A.StartsWith(TEXT("ScrBox"));
		const int32 Index = FCString::Atoi(*A.RightChop(6));
		if (Index == ChestCursor && bBox == bChestSide)
		{
			ScreenUseSelected();
		}
		bChestSide = bBox;
		ChestCursor = Index;
	}
	else if (A == TEXT("ScrTabCraft")) { OpenScreen(EDHScreen::Craft); }
	else if (A == TEXT("ScrTabChest")) { if (OpenChest.IsValid()) OpenScreen(EDHScreen::Chest); }
	else if (A == TEXT("ScrUse"))    { ScreenUseSelected(); }
	else if (A == TEXT("ScrDrop"))   { ScreenDropSelected(); }
	else if (A == TEXT("ScrClose"))  { CloseScreen(); }
	else if (A == TEXT("ScrTabInv")) { OpenScreen(EDHScreen::Inventory); }
	else if (A == TEXT("ScrTabMap")) { OpenScreen(EDHScreen::Map); }
}

void ADHCharacter::ServerEquipItem_Implementation(EDHItem Item)
{
	if (DHData::IsMelee(Item))
	{
		if (bDead || !Inventory->Has(Item, 1))
		{
			return;
		}
		// melee weapons stay in the bag: equipping one only says which the melee key swings
		MeleeItem = MeleeItem == Item ? EDHItem::None : Item;
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
		{
			PC->ClientNotify(MeleeItem == EDHItem::None ? FString::Printf(TEXT("Put the %s away - melee is the rifle butt again"), *DHData::ItemName(Item))
				: FString::Printf(TEXT("%s ready - swing it with the melee key"), *DHData::ItemName(Item)), FLinearColor::White);
		}
		return;
	}
	const EDHWeaponId New = DHData::WeaponFromItem(Item);
	if (bDead || New == EDHWeaponId::None || !Inventory->Has(Item, 1))
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	bReloading = false;
	// an empty slot takes it, otherwise it replaces the weapon in your hands
	const uint8 Slot = Slots[0] == EDHWeaponId::None ? 0 : (Slots[1] == EDHWeaponId::None ? 1 : ActiveSlot);
	const FDHWeaponDef& Old = DHData::GetWeapon(Slots[Slot]);
	if (Old.Id != EDHWeaponId::None)
	{
		Inventory->Add(DHData::ItemFromWeapon(Old.Id), 1);
		Inventory->Add(Old.AmmoItem, MagAmmo[Slot]);
	}
	Inventory->Remove(Item, 1);
	Slots[Slot] = New;
	MagAmmo[Slot] = 0;
	Mods[Slot] = FactoryMods(New); // a stored weapon is just an item, its attachments are lost
	ActiveSlot = Slot;
	ApplyWeaponVisuals();
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->ClientNotify(FString::Printf(TEXT("Equipped %s"), DHData::GetWeapon(New).Name), FLinearColor::White);
	}
}

void ADHCharacter::ServerDropItem_Implementation(EDHItem Item)
{
	const int32 Count = Inventory->GetCount(Item);
	if (bDead || Item == EDHItem::None || Item == EDHItem::Cash || Count <= 0)
	{
		return;
	}
	Inventory->Remove(Item, Count);
	const FVector At = GetActorLocation() + GetActorForwardVector() * 80.f - FVector(0.f, 0.f, 70.f);
	// drops on the same spot go into one backpack
	ADHLootContainer* Bag = nullptr;
	for (TActorIterator<ADHLootContainer> It(GetWorld()); It; ++It)
	{
		if (It->Kind == EDHContainer::Bag && !It->bEmpty && FVector::Dist(It->GetActorLocation(), At) < 200.f)
		{
			Bag = *It;
			break;
		}
	}
	if (Bag)
	{
		FDHItemStack* Stack = Bag->Contents.FindByPredicate([Item](const FDHItemStack& S) { return S.Item == Item; });
		if (Stack) Stack->Count += Count;
		else       Bag->Contents.Add(FDHItemStack(Item, Count));
		Bag->SetLifeSpan(900.f);
	}
	else
	{
		ADHLootContainer::SpawnBag(GetWorld(), At, { FDHItemStack(Item, Count) });
	}
	MulticastFoley(DHFoley::Drop);
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->ClientNotify(FString::Printf(TEXT("Dropped %dx %s - it lies in a backpack at your feet"), Count, *DHData::ItemName(Item)), FLinearColor(0.85f, 0.85f, 0.85f));
	}
}

void ADHCharacter::ServerInstallMod_Implementation(uint8 WeaponSlot, EDHModSlot Slot, uint8 Value)
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	auto Notify = [PC](const FString& Msg, const FLinearColor& Color) { if (PC) PC->ClientNotify(Msg, Color); };
	if (bDead || WeaponSlot > 1 || Slot >= EDHModSlot::MAX)
	{
		return;
	}
	const EDHWeaponId Weapon = Slots[WeaponSlot];
	if (!ADHWorkbench::IsNearAny(GetWorld(), GetActorLocation()))
	{
		Notify(TEXT("You need to stand at a workbench"), FLinearColor(1.f, 0.5f, 0.4f));
		return;
	}
	if (!DHData::CanMount(Weapon, Slot, Value) || Mods[WeaponSlot].Get(Slot) == Value)
	{
		return;
	}
	if (Slot == EDHModSlot::Tier && Value < Mods[WeaponSlot].Tier)
	{
		Notify(TEXT("Upgrades can't be undone"), FLinearColor(1.f, 0.5f, 0.4f));
		return;
	}
	int32 Scrap = 0, Wood = 0;
	DHData::ModCostFrom(Slot, Mods[WeaponSlot].Get(Slot), Value, Scrap, Wood);
	if (!Inventory->Has(EDHItem::Scrap, Scrap) || !Inventory->Has(EDHItem::Wood, Wood))
	{
		Notify(FString::Printf(TEXT("Not enough materials: needs %d scrap, %d wood"), Scrap, Wood), FLinearColor(1.f, 0.5f, 0.4f));
		return;
	}
	Inventory->Remove(EDHItem::Scrap, Scrap);
	Inventory->Remove(EDHItem::Wood, Wood);

	const uint8 Old = Mods[WeaponSlot].Get(Slot);
	Mods[WeaponSlot].Set(Slot, Value);

	// a smaller magazine gives the extra rounds back
	const FDHWeaponDef Modded = DHData::ApplyMods(DHData::GetWeapon(Weapon), Mods[WeaponSlot]);
	if (MagAmmo[WeaponSlot] > Modded.MagSize)
	{
		Inventory->Add(Modded.AmmoItem, MagAmmo[WeaponSlot] - Modded.MagSize);
		MagAmmo[WeaponSlot] = Modded.MagSize;
	}
	ApplyWeaponVisuals();
	if (Slot == EDHModSlot::Tier || Slot == EDHModSlot::Skin)
	{
		MulticastCraftFX();
	}
	else
	{
		MulticastFoley(Value == 0 ? DHFoley::Detach : DHFoley::Attach);
	}

	const FString Weap = DHData::GetWeapon(Weapon).Name;
	if (Slot == EDHModSlot::Tier)
	{
		Notify(FString::Printf(TEXT("%s upgraded to %s"), *Weap, *DHData::TierName(Value)), FLinearColor(1.f, 0.85f, 0.3f));
	}
	else if (Value == 0)
	{
		Notify(FString::Printf(TEXT("Removed %s from %s"), *DHData::ModChoiceName(Slot, Old), *Weap), FLinearColor::White);
	}
	else
	{
		Notify(FString::Printf(TEXT("%s: %s installed"), *Weap, *DHData::ModChoiceName(Slot, Value)), FLinearColor(0.6f, 1.f, 0.6f));
	}
}

void ADHCharacter::MulticastCraftFX_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->CraftSound), GetActorLocation(), 1500.f);
	}
	if (IsLocallyControlled())
	{
		KickBack = 4.f; // small jolt of the held gun
	}
}

void ADHCharacter::MulticastFoley_Implementation(uint8 Kind)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const TSoftObjectPtr<USoundBase>* Sound = nullptr;
	switch (Kind)
	{
	case DHFoley::Eat:     Sound = &Art->EatSound; break;
	case DHFoley::Drink:   Sound = &Art->DrinkSound; break;
	case DHFoley::Medical: Sound = &Art->MedicalSound; break;
	case DHFoley::Drop:    Sound = &Art->DropSound; break;
	case DHFoley::Attach:  Sound = Art->AttachSound.IsNull() ? &Art->CraftSound : &Art->AttachSound; break;
	case DHFoley::Detach:  Sound = Art->DetachSound.IsNull() ? &Art->CraftSound : &Art->DetachSound; break;
	default: return;
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(*Sound), GetActorLocation(), 1200.f, 0.8f);
	if ((Kind == DHFoley::Attach || Kind == DHFoley::Detach) && IsLocallyControlled())
	{
		KickBack = 4.f; // small jolt of the held gun
	}
}

void ADHCharacter::ToggleFlashlight()
{
	if (Screen != EDHScreen::None)
	{
		return; // d-pad down walks the inventory grid
	}
	bFlashlightOn = !bFlashlightOn;
	OnRep_Flashlight();
	ServerSetFlashlight(bFlashlightOn);
}

void ADHCharacter::ServerSetFlashlight_Implementation(bool bOn)
{
	bFlashlightOn = bOn;
	OnRep_Flashlight();
}

void ADHCharacter::OnRep_Flashlight()
{
	Flashlight->SetIntensity(bFlashlightOn && !bDead ? 9000.f : 0.f);
}

// ============================================================================
// Building
// ============================================================================

void ADHCharacter::ToggleBuildMode()
{
	if (bDead || IsPanelOpen() || ADHGameState::IsWaves(this))
	{
		return; // Last Stand: the boards on the breaches are the only building
	}
	bBuildMode = !bBuildMode;
	ReleaseTrigger();
	BuildGhost->SetHiddenInGame(!bBuildMode);
	if (bBuildMode && bAiming)
	{
		bAimToggled = false;
		AimReleased();
	}
}

TArray<EDHBuildPiece> ADHCharacter::PiecesIn(EDHBuildCategory Category)
{
	// menu order: the way you build up a base
	static const EDHBuildPiece Order[] =
	{
		EDHBuildPiece::WoodWall, EDHBuildPiece::StoneWall, EDHBuildPiece::MetalWall, EDHBuildPiece::Door, EDHBuildPiece::WindowWall, EDHBuildPiece::Floor, EDHBuildPiece::Stairs,
		EDHBuildPiece::Sandbags, EDHBuildPiece::Spikes, EDHBuildPiece::Claymore, EDHBuildPiece::Turret, EDHBuildPiece::ShockFence, EDHBuildPiece::Flamethrower,
		EDHBuildPiece::Campfire, EDHBuildPiece::Chest, EDHBuildPiece::Bed, EDHBuildPiece::WaterBarrel, EDHBuildPiece::Workbench,
		EDHBuildPiece::Generator, EDHBuildPiece::SolarPanel, EDHBuildPiece::WindTurbine, EDHBuildPiece::Battery, EDHBuildPiece::Lamp,
		EDHBuildPiece::Planter, EDHBuildPiece::BigPlanter, EDHBuildPiece::Sprinkler,
	};
	static_assert(UE_ARRAY_COUNT(Order) == (int32)EDHBuildPiece::MAX, "Build menu misses a piece");
	TArray<EDHBuildPiece> Out;
	for (EDHBuildPiece P : Order)
	{
		if (DHData::GetBuild(P).Category == Category)
		{
			Out.Add(P);
		}
	}
	return Out;
}

void ADHCharacter::NextBuildPiece()
{
	// through the page, then on to the next page
	const TArray<EDHBuildPiece> Page = PiecesIn(GetBuildCategory());
	const int32 At = Page.Find(BuildPiece);
	if (At == INDEX_NONE || At + 1 >= Page.Num())
	{
		NextBuildCategory();
		return;
	}
	BuildPiece = Page[At + 1];
}

void ADHCharacter::PrevBuildPiece()
{
	const TArray<EDHBuildPiece> Page = PiecesIn(GetBuildCategory());
	const int32 At = Page.Find(BuildPiece);
	if (At > 0)
	{
		BuildPiece = Page[At - 1];
		return;
	}
	// last piece of the page before
	const int32 Cat = ((int32)GetBuildCategory() + (int32)EDHBuildCategory::MAX - 1) % (int32)EDHBuildCategory::MAX;
	const TArray<EDHBuildPiece> Prev = PiecesIn((EDHBuildCategory)Cat);
	if (Prev.Num() > 0)
	{
		BuildPiece = Prev.Last();
	}
}

void ADHCharacter::NextBuildCategory()
{
	const int32 Cat = ((int32)GetBuildCategory() + 1) % (int32)EDHBuildCategory::MAX;
	const TArray<EDHBuildPiece> Page = PiecesIn((EDHBuildCategory)Cat);
	if (Page.Num() > 0)
	{
		BuildPiece = Page[0];
	}
}

void ADHCharacter::RotateBuildPiece()
{
	BuildYawOffset = FMath::Fmod(BuildYawOffset + (DHData::GetBuild(BuildPiece).bGrid ? 90.f : 45.f), 360.f);
}

bool ADHCharacter::CanAffordPiece(EDHBuildPiece Piece) const
{
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	if (Def.CostItem != EDHItem::None)
	{
		return Inventory->Has(Def.CostItem, 1);
	}
	return Inventory->Has(EDHItem::Wood, Def.Wood) && Inventory->Has(EDHItem::Scrap, Def.Scrap) && Inventory->Has(EDHItem::Electronics, Def.Electronics);
}

bool ADHCharacter::ComputeBuildTransform(FVector& OutLocation, float& OutYaw) const
{
	const FDHBuildDef& Def = DHData::GetBuild(BuildPiece);
	const FVector Start = Camera->GetComponentLocation();
	const FVector Fwd = Camera->GetForwardVector();
	FVector Aim = Start + Fwd * 450.f;

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHBuildAim), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, Aim, ECC_Visibility, Params))
	{
		Aim = Hit.ImpactPoint;
	}
	// find the ground below the aim point
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Aim + FVector(0, 0, 150.f), Aim - FVector(0, 0, 600.f), ECC_Visibility, Params))
	{
		return false;
	}
	FVector Loc = Hit.ImpactPoint;
	if (Def.bGrid)
	{
		// walls, doors, floors and stairs line up on half the 350 cm module, turned in 90 degree steps
		Loc.X = FMath::GridSnap(Loc.X, 175.f);
		Loc.Y = FMath::GridSnap(Loc.Y, 175.f);
		OutYaw = FMath::GridSnap(GetControlRotation().Yaw + BuildYawOffset, 90.f);
	}
	else
	{
		Loc.X = FMath::GridSnap(Loc.X, 25.f);
		Loc.Y = FMath::GridSnap(Loc.Y, 25.f);
		OutYaw = FMath::GridSnap(GetControlRotation().Yaw, 15.f) + BuildYawOffset;
	}
	Loc.Z += Def.Size.Z * 0.5f;
	OutLocation = Loc;
	return true;
}

void ADHCharacter::TickBuildGhost()
{
	if (!bBuildMode)
	{
		return;
	}
	const FDHBuildDef& Def = DHData::GetBuild(BuildPiece);
	FVector Loc;
	float Yaw = 0.f;
	const bool bHasSpot = ComputeBuildTransform(Loc, Yaw);
	BuildGhost->SetHiddenInGame(!bHasSpot);
	if (!bHasSpot)
	{
		bGhostValid = false;
		return;
	}
	BuildGhost->SetWorldLocationAndRotation(Loc, FRotator(0.f, Yaw, 0.f));
	BuildGhost->SetWorldScale3D(Def.Size / 100.f);

	const bool bValid = CanAffordPiece(BuildPiece);
	if (bValid != bGhostValid || !BuildGhost->GetMaterial(0))
	{
		DHAssets::Tint(BuildGhost, bValid ? FLinearColor(0.1f, 0.9f, 0.2f) : FLinearColor(0.9f, 0.1f, 0.1f));
	}
	bGhostValid = bValid;
}

void ADHCharacter::ServerBuild_Implementation(EDHBuildPiece Piece, FVector_NetQuantize Location, float Yaw)
{
	if (bDead || Piece >= EDHBuildPiece::MAX || ADHGameState::IsWaves(this))
	{
		return;
	}
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	if (FVector::Dist(Location, GetActorLocation()) > 800.f)
	{
		return;
	}
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	if (!CanAffordPiece(Piece))
	{
		if (PC)
		{
			PC->ClientNotify(Def.CostItem != EDHItem::None
				? FString::Printf(TEXT("No %s left - buy one at the trader"), *DHData::ItemName(Def.CostItem))
				: Def.Electronics > 0
				? FString::Printf(TEXT("Need %d wood, %d scrap and %d electronics"), Def.Wood, Def.Scrap, Def.Electronics)
				: FString::Printf(TEXT("Need %d wood + %d scrap"), Def.Wood, Def.Scrap), FLinearColor(1.f, 0.4f, 0.3f));
		}
		return;
	}

	// don't build inside players, zombies or other pieces
	const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_Pawn);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (GetWorld()->OverlapAnyTestByObjectType(Location, Rot, Obj, FCollisionShape::MakeBox(Def.Size * 0.5f * 0.9f)))
	{
		if (PC) PC->ClientNotify(TEXT("Blocked"), FLinearColor(1.f, 0.4f, 0.3f));
		return;
	}

	if (Def.CostItem != EDHItem::None)
	{
		Inventory->Remove(Def.CostItem, 1);
		MulticastDeployFX(Location);
	}
	else
	{
		Inventory->Remove(EDHItem::Wood, Def.Wood);
		Inventory->Remove(EDHItem::Scrap, Def.Scrap);
		Inventory->Remove(EDHItem::Electronics, Def.Electronics);
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->BuildSound), Location, 1500.f, 0.8f);
	}
	if (Piece == EDHBuildPiece::Workbench)
	{
		// a weapon workbench of your own (the same as the ones in town)
		if (ADHWorkbench* Bench = ADHWorkbench::Spawn(GetWorld(), FTransform(Rot, Location - FVector(0.f, 0.f, Def.Size.Z * 0.5f))))
		{
			Bench->bPlayerBuilt = true;
			if (ADHPlayerController* StatPC = Cast<ADHPlayerController>(GetController()))
			{
				StatPC->ClientStat(DHStat::Built, 1);
			}
		}
		return;
	}

	const FTransform Xform(Rot, Location);
	ADHBuildable* Piece_ = GetWorld()->SpawnActorDeferred<ADHBuildable>(ADHBuildable::StaticClass(), Xform, this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Piece_)
	{
		Piece_->Piece = Piece;
		Piece_->HealthScale = GetPerk(EDHPerk::Engineer) > 0 ? 1.6f : 1.f;
		Piece_->FinishSpawning(Xform);
		if (ADHPlayerController* StatPC = Cast<ADHPlayerController>(GetController()))
		{
			StatPC->ClientStat(DHStat::Built, 1);
		}
	}
}

// ============================================================================
// Damage / death
// ============================================================================

float ADHCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bDead || !HasAuthority() || !CanBeDamaged()) // (tests: "god")
	{
		return 0.f;
	}
	// a campaign is played together: no friendly fire
	if (ADHGameState::IsCampaign(this))
	{
		const APawn* FromPawn = DamageCauser ? (Cast<APawn>(DamageCauser) ? Cast<APawn>(DamageCauser) : DamageCauser->GetInstigator()) : nullptr;
		const APawn* ByOther = EventInstigator && EventInstigator != GetController() ? EventInstigator->GetPawn() : nullptr;
		if ((FromPawn && FromPawn != this && FromPawn->IsA<ADHCharacter>()) || (ByOther && ByOther->IsA<ADHCharacter>()))
		{
			return 0.f;
		}
	}
	float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();

	// Thick Skin (and Last Stand's Tough boost), then the vest soaks most of what is left until it is used up
	Applied *= 1.f - 0.1f * GetPerk(EDHPerk::ThickSkin);
	if (HasBoost(EDHBoost::Tough)) Applied *= 0.6f;
	if (Survival->Armor > 0.f)
	{
		const float Soak = FMath::Min(Survival->Armor, Applied * 0.6f);
		Survival->Armor -= Soak;
		Applied -= Soak;
	}
	// Second Wind: once per night a deadly hit leaves you standing
	if (!bDowned && PS && Applied >= Survival->Health && GetPerk(EDHPerk::SecondWind) > 0 && !PS->bSecondWindUsed)
	{
		PS->bSecondWindUsed = true;
		Applied = FMath::Max(0.f, Survival->Health - 40.f);
		Survival->Heal(FMath::Max(0.f, 40.f - Survival->Health));
		Survival->StopBleeding();
		if (PC) PC->ClientNotify(TEXT("SECOND WIND!"), FLinearColor(0.4f, 1.f, 0.6f));
	}
	// Last Stand's Second Chance: a deadly hit uses it up and leaves you on your feet with full health
	if (!bDowned && Applied >= Survival->Health && HasBoost(EDHBoost::SecondChance))
	{
		Boosts &= ~(1 << (uint8)EDHBoost::SecondChance);
		Applied = 0.f;
		Survival->Heal(Survival->MaxHealth);
		if (PC) PC->ClientNotify(TEXT("SECOND CHANCE!"), FLinearColor(0.3f, 0.6f, 1.f));
	}
	if (PC)
	{
		PC->ClientDamaged(Applied, DamageCauser && DamageCauser != this ? DamageCauser->GetActorLocation() : FVector::ZeroVector);
	}
	// who did it, for the cause of death
	if (Applied > 0.f)
	{
		const APawn* ByPawn = DamageCauser ? (Cast<APawn>(DamageCauser) ? Cast<APawn>(DamageCauser) : DamageCauser->GetInstigator()) : nullptr;
		const bool bBlast = DamageEvent.DamageTypeClass && DamageEvent.DamageTypeClass->IsChildOf(UDHBlastDamage::StaticClass());
		LastHitTime = GetWorld()->GetTimeSeconds();
		LastHitName.Reset();
		if (const ADHZombie* Z = Cast<ADHZombie>(ByPawn))
		{
			LastHitCause = (uint8)EDHDeathCause::Infected;
			LastHitName = DHData::GetZombie(Z->Type).Name;
		}
		else if (const ADHNPC* N = Cast<ADHNPC>(ByPawn))
		{
			LastHitCause = (uint8)EDHDeathCause::Npc;
			LastHitName = ADHNPC::KindName(N->Kind);
		}
		else if (EventInstigator && EventInstigator->IsPlayerController() && EventInstigator != GetController())
		{
			LastHitCause = (uint8)EDHDeathCause::Player;
			LastHitName = EventInstigator->PlayerState ? EventInstigator->PlayerState->GetPlayerName() : TEXT("Survivor");
		}
		else if (bBlast)
		{
			LastHitCause = (uint8)(EventInstigator && EventInstigator == GetController() ? EDHDeathCause::OwnExplosion : EDHDeathCause::Explosion);
		}
		else if (DamageCauser && DamageCauser->IsA<ADHFireArea>())
		{
			LastHitCause = (uint8)EDHDeathCause::Fire;
		}
		else
		{
			LastHitCause = (uint8)EDHDeathCause::Unknown;
		}
	}
	// down already: what hits them now takes the last of them
	if (bDowned)
	{
		DownHealth = FMath::Max(0.f, DownHealth - Applied);
		if (DownHealth <= 0.f)
		{
			Survival->Health = 0.f;
			Die(EventInstigator);
		}
		return Applied;
	}
	Survival->ApplyDamage(Applied, EventInstigator);
	return Applied;
}

void ADHCharacter::Die(AController* Killer)
{
	if (bDead || !HasAuthority())
	{
		return;
	}
	bDead = true;
	bDowned = false;
	Reviver = nullptr;
	bSprinting = false;
	bAiming = false;
	bReloading = false;
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	// a hit in the last 4 s killed them; otherwise what wore them down (bleeding from an old wound counts as bleeding)
	if (GetWorld()->GetTimeSeconds() - LastHitTime < 4.f)
	{
		DeathCause = LastHitCause;
		DeathCauseName = LastHitName;
	}
	else
	{
		DeathCause = (uint8)(Survival->bBleeding ? EDHDeathCause::Bleeding : Survival->Thirst <= 0.f ? EDHDeathCause::Thirst
			: Survival->Hunger <= 0.f ? EDHDeathCause::Hunger : Survival->bInfected ? EDHDeathCause::Infection : (EDHDeathCause)LastHitCause);
		DeathCauseName = LastHitName;
	}

	// DayZ style: everything you carried drops in a bag
	TArray<FDHItemStack> Drop = Inventory->Items;
	for (int32 i = 0; i < 2; ++i)
	{
		const FDHWeaponDef& W = DHData::GetWeapon(Slots[i]);
		if (W.Id != EDHWeaponId::None)
		{
			Drop.Add(FDHItemStack(DHData::ItemFromWeapon(W.Id), 1));
			if (MagAmmo[i] > 0)
			{
				Drop.Add(FDHItemStack(W.AmmoItem, MagAmmo[i]));
			}
		}
	}
	if (Drop.Num() > 0 && !ADHGameState::IsArcade(this)) // Last Stand and the campaign: nothing to pick up from the fallen
	{
		ADHLootContainer::SpawnBag(GetWorld(), GetActorLocation() - FVector(0.f, 0.f, 70.f), Drop);
	}
	Inventory->Items.Reset();
	Slots[0] = Slots[1] = EDHWeaponId::None;
	Mods[0] = Mods[1] = FDHWeaponMods();

	AController* MyController = GetController();
	if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
	{
		GM->OnPlayerKilled(MyController, Killer, this);
	}

	OnRep_Dead();
	SetLifeSpan(15.f);
	DetachFromControllerPendingDestroy();
}

// ---------------- Campaign ----------------

void ADHCharacter::CampaignStartKit()
{
	Survival->ResetVitals();
	Inventory->Items.Reset();
	Inventory->Add(EDHItem::Knife, 1);
	MeleeItem = EDHItem::Knife;
	SelectedThrowable = EDHItem::Grenade;
	Slots[0] = EDHWeaponId::Pistol;
	Slots[1] = EDHWeaponId::None;
	Mods[0] = FactoryMods(EDHWeaponId::Pistol);
	Mods[1] = FDHWeaponMods();
	MagAmmo[0] = DHData::GetWeapon(EDHWeaponId::Pistol).MagSize;
	MagAmmo[1] = 0;
	ActiveSlot = 0;
	Inventory->Add(EDHItem::AmmoPistol, 60);
	Boosts = 0;
	bDowned = false;
	DownCount = 0;
	DownHealth = 0.f;
	Reviver = nullptr;
	ApplyPerks();
	Survival->Heal(1000.f);
	UpdateMoveSpeed();
	ApplyWeaponVisuals();
}

void ADHCharacter::CampaignGiveWeapon(EDHWeaponId Id)
{
	if (Id == EDHWeaponId::None)
	{
		return;
	}
	if (Slots[0] == Id || Slots[1] == Id)
	{
		ArenaRefillAmmo(Id);
		return;
	}
	// a sidearm in the first slot, a long gun in the second (the one there is left on the table)
	const int32 Slot = ADHArenaStation::IsSidearm(Id) ? 0 : 1;
	Slots[Slot] = Id;
	Mods[Slot] = FactoryMods(Id);
	MagAmmo[Slot] = DHData::ApplyMods(DHData::GetWeapon(Id), Mods[Slot]).MagSize;
	ActiveSlot = Slot;
	bReloading = false;
	GetWorldTimerManager().ClearTimer(ReloadTimer);
	ArenaRefillAmmo(Id);
	ApplyWeaponVisuals();
	ForceNetUpdate();
}

bool ADHCharacter::CampaignRefill()
{
	bool bAny = false;
	for (int32 i = 0; i < 2; ++i)
	{
		if (Slots[i] != EDHWeaponId::None)
		{
			bAny |= ArenaRefillAmmo(Slots[i]);
		}
	}
	return bAny;
}

bool ADHCharacter::GoDown()
{
	if (!HasAuthority() || bDead || bDowned || !ADHGameState::IsCampaign(this) || DownCount >= 2)
	{
		return false;
	}
	bDowned = true;
	++DownCount;
	DownHealth = DownMax;
	Reviver = nullptr;
	bSprinting = false;
	bAiming = false;
	Survival->Health = 1.f;
	Survival->StopBleeding();
	// the sidearm in hand
	for (uint8 i = 0; i < 2; ++i)
	{
		if (ADHArenaStation::IsSidearm(Slots[i]) && ActiveSlot != i)
		{
			ActiveSlot = i;
			bReloading = false;
			GetWorldTimerManager().ClearTimer(ReloadTimer);
			ApplyWeaponVisuals();
			break;
		}
	}
	OnRep_Downed();
	ForceNetUpdate();
	if (ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>())
	{
		const FString Who = GetPlayerState() ? GetPlayerState()->GetPlayerName() : TEXT("Ein Ueberlebender");
		GS->MulticastAnnounce(DownCount >= 2 ? FString::Printf(TEXT("%s ist am Boden - noch einmal und es ist vorbei!"), *Who) : FString::Printf(TEXT("%s ist am Boden - helft ihm auf!"), *Who), FLinearColor(1.f, 0.35f, 0.25f));
	}
	UE_LOG(LogTemp, Log, TEXT("Campaign: %s down (%d)"), GetPlayerState() ? *GetPlayerState()->GetPlayerName() : TEXT("?"), DownCount);
	return true;
}

void ADHCharacter::GetUp(float NewHealth)
{
	if (!bDowned || bDead)
	{
		return;
	}
	bDowned = false;
	DownHealth = 0.f;
	Reviver = nullptr;
	Survival->Health = FMath::Clamp(NewHealth, 1.f, Survival->MaxHealth);
	OnRep_Downed();
	ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Campaign: %s back up"), GetPlayerState() ? *GetPlayerState()->GetPlayerName() : TEXT("?"));
}

float ADHCharacter::GetReviveAlpha() const
{
	if (!bDowned || !Reviver)
	{
		return 0.f;
	}
	const AGameStateBase* GS = GetWorld()->GetGameState();
	const float Now = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Clamp((Now - ReviveStart) / (Reviver == this ? SelfReviveTime : ReviveTime), 0.f, 1.f);
}

void ADHCharacter::OnRep_Downed()
{
	UpdateMoveSpeed();
	if (IsLocallyControlled())
	{
		if (bDowned)
		{
			StopSprintInternal();
			bAimToggled = false;
			Crouch();
		}
		else
		{
			UnCrouch();
		}
	}
}

void ADHCharacter::TickDowned(float DeltaSeconds)
{
	if (ADHCharacter* By = Reviver.Get())
	{
		const bool bSelf = By == this;
		if (!bSelf && (By->bDead || By->bDowned || FVector::Dist(By->GetActorLocation(), GetActorLocation()) > 230.f))
		{
			Reviver = nullptr;   // walked away or went down themselves
		}
		else if (GetReviveAlpha() >= 1.f)
		{
			if (bSelf)
			{
				DownCount = 0;   // the medkit
			}
			GetUp(bSelf ? 40.f : 30.f);
			if (!bSelf)
			{
				if (ADHPlayerController* ByPC = Cast<ADHPlayerController>(By->GetController()))
				{
					ByPC->ClientNotify(FString::Printf(TEXT("Du hast %s aufgeholfen"), GetPlayerState() ? *GetPlayerState()->GetPlayerName() : TEXT("ihm")), FLinearColor(0.6f, 1.f, 0.6f));
				}
			}
			return;
		}
	}
	if (!Reviver)
	{
		// bleeding out: about 100 s on your own
		DownHealth = FMath::Max(0.f, DownHealth - 3.f * DeltaSeconds);
		if (DownHealth <= 0.f)
		{
			Survival->bBleeding = true;
			LastHitTime = -100.f;
			Survival->Health = 0.f;
			Die(nullptr);
		}
	}
}

void ADHCharacter::ServerRevive_Implementation(ADHCharacter* Target)
{
	BeginRevive(Target);
}

void ADHCharacter::BeginRevive(ADHCharacter* Target)
{
	if (!Target || Target == this || bDead || bDowned || !Target->bDowned || Target->bDead || Target->Reviver || FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > 230.f)
	{
		return;
	}
	const AGameStateBase* GS = GetWorld()->GetGameState();
	Target->Reviver = this;
	Target->ReviveStart = GS ? GS->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	Target->ForceNetUpdate();
	MulticastFoley(DHFoley::Medical);
}

void ADHCharacter::OnRep_Dead()
{
	if (!bDead)
	{
		return;
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->DisableMovement();
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (bHasCustomBody && GetMesh()->GetPhysicsAsset())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}
	BodyMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -75.f), FRotator(90.f, 0.f, 0.f));
	HeadMesh->SetRelativeLocation(FVector(95.f, 0.f, -75.f));
	BuildGhost->SetHiddenInGame(true);
	Flashlight->SetIntensity(0.f);
	MuzzleLight->SetIntensity(0.f);
	CloseWeaponEditor();
	CloseScreen();
	ApplyWeaponVisuals();
	if (bHasCustomBody)
	{
		HeadMesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
	}
}

// ============================================================================
// Progression / grenades / feedback
// ============================================================================

int32 ADHCharacter::GetPerk(EDHPerk Perk) const
{
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	return PS ? PS->GetPerk(Perk) : 0;
}

void ADHCharacter::ApplyPerks()
{
	Survival->SetMaxHealth(100.f + 25.f * GetPerk(EDHPerk::Juggernaut));
	Survival->StaminaDrainScale = 1.f - 0.35f * GetPerk(EDHPerk::Marathon);
	UpdateMoveSpeed();
}

int32 ADHCharacter::GrenadeCount() const
{
	return Inventory ? Inventory->GetCount(GetThrowable()) : 0;
}

namespace
{
	const EDHItem GThrowables[] = { EDHItem::Grenade, EDHItem::Molotov, EDHItem::Flashbang, EDHItem::SmokeGrenade };

	int32 ThrowableIndex(EDHItem Item)
	{
		for (int32 i = 0; i < UE_ARRAY_COUNT(GThrowables); ++i)
		{
			if (GThrowables[i] == Item)
			{
				return i;
			}
		}
		return 0;
	}
}

EDHItem ADHCharacter::GetThrowable() const
{
	if (!Inventory || Inventory->Has(SelectedThrowable, 1))
	{
		return SelectedThrowable;
	}
	// out of the picked one: the next kind you still carry
	const int32 Start = ThrowableIndex(SelectedThrowable);
	for (int32 i = 1; i < UE_ARRAY_COUNT(GThrowables); ++i)
	{
		const EDHItem Next = GThrowables[(Start + i) % UE_ARRAY_COUNT(GThrowables)];
		if (Inventory->Has(Next, 1))
		{
			return Next;
		}
	}
	return SelectedThrowable;
}

void ADHCharacter::CycleThrowable()
{
	if (bDead || Screen != EDHScreen::None)
	{
		return;
	}
	const EDHItem Current = GetThrowable();
	const int32 Start = ThrowableIndex(Current);
	for (int32 i = 1; i <= UE_ARRAY_COUNT(GThrowables); ++i)
	{
		const EDHItem Next = GThrowables[(Start + i) % UE_ARRAY_COUNT(GThrowables)];
		if (Inventory->Has(Next, 1) || i == UE_ARRAY_COUNT(GThrowables))
		{
			SelectThrowable(Next);
			return;
		}
	}
}

void ADHCharacter::SelectThrowable(EDHItem Item)
{
	if (!DHData::IsThrowable(Item))
	{
		return;
	}
	SelectedThrowable = Item;
	if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
	{
		PC->PushMessage(FString::Printf(TEXT("%s ready (%d) - throw with the grenade key"), *DHData::ItemName(Item), Inventory->GetCount(Item)), FLinearColor(0.8f, 0.95f, 0.7f));
	}
}

void ADHCharacter::Blind(float Seconds)
{
	if (Seconds <= 0.f)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now + Seconds > BlindUntil)
	{
		BlindUntil = Now + Seconds;
		BlindLength = Seconds;
	}
}

float ADHCharacter::GetBlindAlpha() const
{
	const float Left = BlindUntil - GetWorld()->GetTimeSeconds();
	if (Left <= 0.f)
	{
		return 0.f;
	}
	// white for most of it, fading out over the last 1.5 s (short flashes start weaker)
	return FMath::Clamp(Left / 1.5f, 0.f, 1.f) * FMath::Clamp(BlindLength / 1.2f, 0.4f, 1.f);
}

FVector ADHCharacter::GetCameraLocation() const
{
	return Camera->GetComponentLocation();
}

FVector ADHCharacter::GetCameraForward() const
{
	return Camera->GetForwardVector();
}

void ADHCharacter::AddCameraShake(float Strength)
{
	if (IsLocallyControlled() && !bDead)
	{
		ShakeAmount = FMath::Min(ShakeAmount + Strength, 1.5f);
		Rumble(Strength, 0.15f + Strength * 0.3f, true); // blasts, hits and the launcher
	}
}

void ADHCharacter::TickCameraShake(float DeltaSeconds)
{
	// zero-mean jitter of the view: when it has died down the aim is back where it was
	FVector2D Target = FVector2D::ZeroVector;
	if (ShakeAmount > 0.001f)
	{
		ShakeTime += DeltaSeconds * 15.f;
		const float Amp = ShakeAmount * ShakeAmount * 1.3f;
		Target = FVector2D(FMath::PerlinNoise1D(ShakeTime), FMath::PerlinNoise1D(ShakeTime + 37.f)) * Amp;
		ShakeAmount = FMath::FInterpConstantTo(ShakeAmount, 0.f, DeltaSeconds, 1.6f);
	}
	const FVector2D Delta = Target - ShakePrev;
	ShakePrev = Target;
	if (Controller && !Delta.IsNearlyZero(1e-5f))
	{
		FRotator Rot = Controller->GetControlRotation();
		Rot.Yaw += Delta.X;
		Rot.Pitch += Delta.Y;
		Controller->SetControlRotation(Rot);
	}
}

bool ADHCharacter::HasLauncherReady() const
{
	return CurrentWeapon().Id == EDHWeaponId::GL && LauncherAmmo() > 0;
}

int32 ADHCharacter::LauncherAmmo() const
{
	return Inventory ? Inventory->GetCount(EDHItem::Ammo40mm) : 0;
}

void ADHCharacter::ThrowGrenade()
{
	if (Screen != EDHScreen::None)
	{
		if (DHInput::IsUsingGamepad()) ScreenNextTab(); // LB
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || bEditorOpen || bBuildMode || Now - LastGrenadeTime < 1.f)
	{
		return;
	}
	if (HasLauncherReady())
	{
		// single shot launcher under the KA-5C: kick, thump, reload pause
		if (bReloading)
		{
			return;
		}
		LastGrenadeTime = Now + 0.4f;
		ReleaseTrigger();
		StopSprintInternal();
		AddLook(FMath::FRandRange(-0.4f, 0.4f), 2.6f);
		KickBack = 12.f;
		AddCameraShake(0.35f);
		if (bArmsMode)
		{
			GetArmsAnim()->PlayShot(AdsAlpha > 0.5f);
		}
		ServerFireLauncher(Camera->GetComponentLocation(), Camera->GetForwardVector());
		return;
	}
	const EDHItem Throwable = GetThrowable();
	if (!Inventory->Has(Throwable, 1))
	{
		if (ADHPlayerController* PC = Cast<ADHPlayerController>(GetController()))
		{
			PC->PushMessage(TEXT("Nothing to throw - buy grenades at the trader or craft molotovs"), FLinearColor(1.f, 0.6f, 0.4f));
		}
		return;
	}
	LastGrenadeTime = Now;
	ThrowAnim = 1.f;
	ReleaseTrigger();
	StopSprintInternal();
	ServerThrowGrenade(Camera->GetComponentLocation(), Camera->GetForwardVector(), Throwable);
}

void ADHCharacter::ServerThrowGrenade_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, EDHItem Item)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || !DHData::IsThrowable(Item) || Now - ServerLastGrenadeTime < 0.8f || Inventory->Remove(Item, 1) == 0)
	{
		return;
	}
	ServerLastGrenadeTime = Now;
	const FVector Eye = Camera->GetComponentLocation();
	const FVector D = FVector(Dir).GetSafeNormal();
	FVector From = Eye + D * 45.f + FVector(0.f, 0.f, -8.f);
	// standing right at a wall: let go of it on this side
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHGrenade), false, this);
	if (GetWorld()->SweepSingleByChannel(Hit, Eye, From, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(8.f), Params))
	{
		From = Hit.Location - D * 5.f;
	}
	const FVector Velocity = D * 1500.f + FVector(0.f, 0.f, 300.f) + GetVelocity() * 0.5f;
	const EDHProjectile Kind = Item == EDHItem::Molotov ? EDHProjectile::Molotov : Item == EDHItem::Flashbang ? EDHProjectile::Flash
		: Item == EDHItem::SmokeGrenade ? EDHProjectile::Smoke : EDHProjectile::Grenade;
	ADHProjectile::Launch(GetWorld(), Kind, From, Velocity, this, GetController());
	MulticastThrowFX();
}

void ADHCharacter::ServerFireLauncher_Implementation(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (bDead || CurrentWeapon().Id != EDHWeaponId::GL || Now - ServerLastGrenadeTime < 1.1f || Inventory->Remove(EDHItem::Ammo40mm, 1) == 0)
	{
		return;
	}
	ServerLastGrenadeTime = Now;
	const FVector Eye = Camera->GetComponentLocation();
	const FVector D = FVector(Dir).GetSafeNormal();
	// leave from under the barrel, aimed at where the crosshair points
	FVector From = Eye + D * 60.f + FVector(0.f, 0.f, -14.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DHLauncher), false, this);
	if (GetWorld()->SweepSingleByChannel(Hit, Eye, From, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(6.f), Params))
	{
		From = Hit.Location - D * 5.f;
	}
	ADHProjectile::Launch(GetWorld(), EDHProjectile::Launcher, From, D * 4200.f + FVector(0.f, 0.f, 120.f), this, GetController());
	if (ADHHordeDirector* Director = ADHHordeDirector::Get(this))
	{
		Director->ReportNoise(GetActorLocation(), 5000.f);
	}
	MulticastLauncherFX(From);
}

void ADHCharacter::MulticastLauncherFX_Implementation(FVector_NetQuantize Muzzle)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// a deep thump: the shotgun report played low
	if (const FDHWeaponVisual* Vis = UDHAssetSettings::Get()->FindWeapon(EDHWeaponId::Shotgun))
	{
		if (USoundBase* Snd = DHAssets::Load(Vis->FireSound))
		{
			UGameplayStatics::PlaySoundAtLocation(this, Snd, Muzzle, 0.8f, 0.55f);
		}
	}
	MuzzleFlashTimer = 0.05f;
}

void ADHCharacter::MulticastThrowFX_Implementation()
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->GrenadeThrowSound), GetActorLocation(), 1500.f);
	}
}

void ADHCharacter::ReadyPressed()
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (PC && PS && !bDead)
	{
		PC->ServerSetReady(!PS->bReady);
	}
}

void ADHCharacter::PerksPressed()
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	const ADHPlayerState* PS = GetPlayerState<ADHPlayerState>();
	if (!PC || !PS || bDead)
	{
		return;
	}
	if (PS->PerkPoints > 0 && PS->PerkOffer.Num() > 0)
	{
		CloseWeaponEditor();
		CloseScreen();
		ReleaseTrigger();
		PC->OpenMenu(EDHMenuPage::Perks);
	}
	else
	{
		PC->PushMessage(TEXT("No level up waiting - kill infected to earn XP"), FLinearColor(0.8f, 0.8f, 0.8f));
	}
}

void ADHCharacter::OpenShop()
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetController());
	if (!PC || bDead)
	{
		return;
	}
	CloseWeaponEditor();
	CloseScreen();
	if (bBuildMode)
	{
		ToggleBuildMode();
	}
	if (bAiming)
	{
		bAimToggled = false;
		AimReleased();
	}
	StopSprintInternal();
	ReleaseTrigger();
	PC->OpenMenu(EDHMenuPage::Shop);
}
