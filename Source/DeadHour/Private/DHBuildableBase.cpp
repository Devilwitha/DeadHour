// Base pieces of ADHBuildable: structure parts, campfire, chest, bed, rain barrel, power grid and farming.

#include "DHBuildable.h"

#include "DHAssetSettings.h"
#include "DHCharacter.h"
#include "DHFire.h"
#include "DHGameState.h"
#include "DHHordeDirector.h"
#include "DHInventoryComponent.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHZombie.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace
{
	const FLinearColor GBaseOk(0.7f, 1.f, 0.7f);
	const FLinearColor GBaseInfo(0.85f, 0.85f, 0.85f);
	const FLinearColor GBaseWarn(1.f, 0.5f, 0.35f);

	void BaseTell(ADHCharacter* C, const FString& Text, const FLinearColor& Color = GBaseOk)
	{
		if (ADHPlayerController* PC = C ? Cast<ADHPlayerController>(C->GetController()) : nullptr)
		{
			PC->ClientNotify(Text, Color);
		}
	}

	const EDHItem GSeeds[] = { EDHItem::SeedCorn, EDHItem::SeedTomato, EDHItem::SeedPotato, EDHItem::SeedBerry };

	/** Planter slot centers (cm from the planter's ground center). */
	FVector CropSlotLocation(EDHBuildPiece Piece, int32 Index)
	{
		if (Piece == EDHBuildPiece::BigPlanter)
		{
			return FVector((Index % 2) ? 62.f : -62.f, (Index / 2) ? 62.f : -62.f, 47.f);
		}
		return FVector(0.f, 0.f, 47.f);
	}

	UAudioComponent* MakeLoop(AActor* Owner, USceneComponent* Parent, USoundBase* Sound, float Falloff)
	{
		if (!Sound || Owner->GetNetMode() == NM_DedicatedServer)
		{
			return nullptr;
		}
		UAudioComponent* A = NewObject<UAudioComponent>(Owner);
		A->SetupAttachment(Parent);
		A->bAutoActivate = false;
		A->SetSound(Sound);
		if (!Sound->AttenuationSettings)
		{
			A->bOverrideAttenuation = true;
			A->AttenuationOverrides.bAttenuate = true;
			A->AttenuationOverrides.bSpatialize = true;
			A->AttenuationOverrides.FalloffDistance = Falloff;
		}
		A->RegisterComponent();
		return A;
	}
}

float DHBase::SunFactor(float TimeOfDay, float Rain)
{
	const float Day = FMath::Sin(PI * (TimeOfDay - 6.f) / 12.f);
	return FMath::Clamp(Day, 0.f, 1.f) * (1.f - 0.7f * FMath::Clamp(Rain, 0.f, 1.f));
}

// ============================================================================
// Parts
// ============================================================================

FTransform ADHBuildable::PieceFit(const UStaticMesh* Model) const
{
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	if (!Model)
	{
		return FTransform::Identity;
	}
	switch (Piece)
	{
	case EDHBuildPiece::WindTurbine:
		// the mast as modelled, the rotor sits on top
		return FTransform::Identity;
	case EDHBuildPiece::Sprinkler:
		return FTransform(FQuat::Identity, FVector::ZeroVector, FVector(2.f));
	case EDHBuildPiece::Stairs:
	{
		// stretched into the slot without turning: the flight climbs along X
		const FBox B = Model->GetBoundingBox();
		const FVector Ext = B.GetSize().ComponentMax(FVector(1.f));
		const FVector Scale = Def.Size / Ext;
		const FVector C = B.GetCenter();
		return FTransform(FQuat::Identity, FVector(-C.X * Scale.X, -C.Y * Scale.Y, -B.Min.Z * Scale.Z), Scale);
	}
	default:
		return DHAssets::FitMesh(Model, Def.Size, false);
	}
}

UStaticMeshComponent* ADHBuildable::AddPart(UStaticMesh* Model, const FTransform& Local, USceneComponent* Parent)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Parent ? Parent : PartRoot);
	C->SetStaticMesh(Model);
	DHAssets::MakeVisualOnly(C);
	C->RegisterComponent();
	C->SetRelativeTransform(Local);
	return C;
}

UBoxComponent* ADHBuildable::AddBox(const FVector& Center, const FVector& HalfSize, const FRotator& Rotation, USceneComponent* Parent)
{
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(Parent ? Parent : PartRoot);
	B->SetBoxExtent(HalfSize, false);
	B->SetCollisionProfileName(TEXT("BlockAll"));
	B->SetCollisionObjectType(ECC_WorldDynamic);
	B->RegisterComponent();
	B->SetRelativeLocationAndRotation(Center, Rotation);
	return B;
}

void ADHBuildable::BuildBaseParts()
{
	if (bBasePartsBuilt)
	{
		return;
	}
	bBasePartsBuilt = true;
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const FDHBuildDef& Def = DHData::GetBuild(Piece);
	const FVector Ground = GetActorLocation() - FVector(0.f, 0.f, Def.Size.Z * 0.5f);

	// parts hang off a ground-center root that ignores the collision box scale
	PartRoot = NewObject<USceneComponent>(this);
	PartRoot->SetupAttachment(Mesh);
	PartRoot->SetUsingAbsoluteScale(true);
	PartRoot->RegisterComponent();
	PartRoot->SetWorldLocationAndRotation(Ground, GetActorRotation());

	const float HalfW = Def.Size.X * 0.5f, HalfD = Def.Size.Y * 0.5f, Height = Def.Size.Z;
	switch (Piece)
	{
	case EDHBuildPiece::Door:
	{
		// the frame (Visual) fills the wall slot; the opening is 125 wide and 215 high in its middle
		constexpr float OpenHalf = 62.5f, OpenTop = 215.f;
		const FVector Post(0.5f * (HalfW - OpenHalf), HalfD, Height * 0.5f);
		AddBox(FVector(-0.5f * (HalfW + OpenHalf), 0.f, Height * 0.5f), Post);
		AddBox(FVector(0.5f * (HalfW + OpenHalf), 0.f, Height * 0.5f), Post);
		AddBox(FVector(0.f, 0.f, 0.5f * (OpenTop + Height)), FVector(OpenHalf, HalfD, 0.5f * (Height - OpenTop)));
		// the leaf swings on a hinge at the +X side of the opening
		Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(PartRoot);
		Pivot->RegisterComponent();
		Pivot->SetRelativeLocation(FVector(OpenHalf, 0.f, 0.f));
		if (UStaticMesh* Leaf = DHAssets::Load(Art->DoorLeafMesh))
		{
			// modelled along +Y from its hinge: turned to run along -X
			const FBox B = Leaf->GetBoundingBox();
			UStaticMeshComponent* C = AddPart(Leaf, FTransform(FRotator(0.f, 90.f, 0.f), FVector(0.f, 0.f, -B.Min.Z + 2.f)), Pivot);
			C->SetCastShadow(true);
		}
		else
		{
			UStaticMeshComponent* C = AddPart(nullptr, FTransform(FQuat::Identity, FVector(-OpenHalf, 0.f, OpenTop * 0.5f), FVector(OpenHalf * 2.f / 100.f, 0.06f, OpenTop / 100.f)), Pivot);
			DHAssets::Setup(C, EDHShape::Cube, Def.Color * 0.8f);
		}
		AddBox(FVector(-OpenHalf, 0.f, OpenTop * 0.5f), FVector(OpenHalf - 2.f, 6.f, OpenTop * 0.5f - 2.f), FRotator::ZeroRotator, Pivot);
		break;
	}
	case EDHBuildPiece::WindowWall:
	{
		// the window is 160 wide, from 112 to 206 cm: bullets fly through it, bodies do not fit
		constexpr float WinHalf = 80.f, WinBottom = 112.f, WinTop = 206.f;
		AddBox(FVector(0.f, 0.f, WinBottom * 0.5f), FVector(HalfW, HalfD, WinBottom * 0.5f));
		AddBox(FVector(0.f, 0.f, 0.5f * (WinTop + Height)), FVector(HalfW, HalfD, 0.5f * (Height - WinTop)));
		const FVector Side(0.5f * (HalfW - WinHalf), HalfD, 0.5f * (WinTop - WinBottom));
		AddBox(FVector(-0.5f * (HalfW + WinHalf), 0.f, 0.5f * (WinTop + WinBottom)), Side);
		AddBox(FVector(0.5f * (HalfW + WinHalf), 0.f, 0.5f * (WinTop + WinBottom)), Side);
		break;
	}
	case EDHBuildPiece::Stairs:
	{
		// one ramp under the steps, climbing toward +X
		const float Run = Def.Size.X, Rise = Def.Size.Z;
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(Rise, Run));
		const float Len = FMath::Sqrt(Run * Run + Rise * Rise);
		constexpr float Thick = 20.f;
		const FRotator Rot(Pitch, 0.f, 0.f);
		const FVector Up = Rot.RotateVector(FVector::UpVector);
		AddBox(FVector(0.f, 0.f, Rise * 0.5f) - Up * Thick * 0.5f, FVector(Len * 0.5f, HalfD, Thick * 0.5f), Rot);
		break;
	}
	case EDHBuildPiece::Campfire:
		Fire = NewObject<UDHFireComponent>(this);
		Fire->SetupAttachment(PartRoot);
		Fire->RegisterComponent();
		Fire->SetRelativeLocation(FVector(0.f, 0.f, 6.f));
		Fire->Setup(75.f, false, 5000.f, 1400.f);
		Loop = MakeLoop(this, PartRoot, DHAssets::Load(Art->FireSound), 1500.f);
		break;
	case EDHBuildPiece::Flamethrower:
		Fire = NewObject<UDHFireComponent>(this);
		Fire->SetupAttachment(PartRoot);
		Fire->RegisterComponent();
		Fire->SetRelativeLocation(FVector(30.f, 0.f, 52.f));
		Fire->Setup(420.f, true, 7000.f, 1200.f);
		Loop = MakeLoop(this, PartRoot, DHAssets::Load(Art->FireSound), 1800.f);
		break;
	case EDHBuildPiece::Generator:
		Loop = MakeLoop(this, PartRoot, DHAssets::Load(Art->GeneratorSound), 2500.f);
		break;
	case EDHBuildPiece::WindTurbine:
		if (UStaticMesh* Blades = DHAssets::Load(Art->TurbineBladesMesh))
		{
			Pivot = NewObject<USceneComponent>(this);
			Pivot->SetupAttachment(PartRoot);
			Pivot->RegisterComponent();
			Pivot->SetRelativeLocation(FVector(17.f, 0.f, 181.f));
			AddPart(Blades, FTransform::Identity, Pivot)->SetCastShadow(true);
		}
		break;
	case EDHBuildPiece::Sprinkler:
		if (UStaticMesh* Head = DHAssets::Load(Art->SprinklerHeadMesh))
		{
			Pivot = NewObject<USceneComponent>(this);
			Pivot->SetupAttachment(PartRoot);
			Pivot->RegisterComponent();
			AddPart(Head, FTransform(FQuat::Identity, FVector::ZeroVector, FVector(2.f)), Pivot);
		}
		break;
	case EDHBuildPiece::Lamp:
	{
		// a dark post with a lantern on an arm
		UStaticMeshComponent* Post = AddPart(nullptr, FTransform(FQuat::Identity, FVector(0.f, 0.f, 120.f), FVector(0.1f, 0.1f, 2.4f)));
		DHAssets::Setup(Post, EDHShape::Cylinder, FLinearColor(0.05f, 0.05f, 0.055f));
		Post->SetCastShadow(true);
		UStaticMeshComponent* Foot = AddPart(nullptr, FTransform(FQuat::Identity, FVector(0.f, 0.f, 4.f), FVector(0.34f, 0.34f, 0.08f)));
		DHAssets::Setup(Foot, EDHShape::Cube, FLinearColor(0.08f, 0.08f, 0.085f));
		FVector LightAt(0.f, 0.f, 236.f);
		if (UStaticMesh* Head = DHAssets::Load(Art->LampHeadMesh))
		{
			LampHead = AddPart(Head, FTransform(FQuat::Identity, FVector(0.f, 5.f, 236.f)));
			const FBox B = Head->GetBoundingBox();
			LightAt = FVector(0.f, 5.f + B.Max.Y * 0.85f, 236.f + B.Min.Z * 0.6f);
		}
		else
		{
			LampHead = AddPart(nullptr, FTransform(FQuat::Identity, LightAt, FVector(0.22f)));
			DHAssets::Setup(LampHead, EDHShape::Sphere, FLinearColor(1.f, 0.9f, 0.6f));
		}
		if (GetNetMode() != NM_DedicatedServer)
		{
			Light = NewObject<UPointLightComponent>(this);
			Light->SetupAttachment(PartRoot);
			Light->RegisterComponent();
			Light->SetRelativeLocation(LightAt);
			Light->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));
			Light->SetAttenuationRadius(1700.f);
			Light->SetCastShadows(false);
			Light->SetIntensity(0.f);
			LightBase = 6000.f;
		}
		break;
	}
	case EDHBuildPiece::ShockFence:
	{
		// posts and wires; the wires glow blue while the fence is live
		for (int32 i = -1; i <= 1; ++i)
		{
			UStaticMeshComponent* Post = AddPart(nullptr, FTransform(FQuat::Identity, FVector(i * (HalfW - 8.f), 0.f, Height * 0.5f), FVector(0.09f, 0.09f, Height / 100.f)));
			DHAssets::Setup(Post, EDHShape::Cylinder, FLinearColor(0.12f, 0.12f, 0.13f));
			Post->SetCastShadow(true);
		}
		for (int32 k = 0; k < 5; ++k)
		{
			UStaticMeshComponent* W = AddPart(nullptr, FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.f, 0.f, 30.f + k * 40.f), FVector(0.02f, 0.02f, (HalfW * 2.f - 16.f) / 100.f)));
			DHAssets::Setup(W, EDHShape::Cylinder, FLinearColor(0.45f, 0.45f, 0.48f));
			Wires.Add(W);
		}
		break;
	}
	default:
		break;
	}
	if (IsPlanter())
	{
		UpdateCropVisuals();
	}
	UpdateStateVisuals();
}

// ============================================================================
// State visuals
// ============================================================================

void ADHBuildable::OnRep_State()
{
	UpdateStateVisuals();
}

void ADHBuildable::OnRep_Crops()
{
	UpdateCropVisuals();
}

void ADHBuildable::UpdateStateVisuals()
{
	if (!bBasePartsBuilt || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	auto SetLoop = [this](bool bPlay)
	{
		if (Loop)
		{
			if (bPlay && !Loop->IsPlaying()) Loop->Play();
			else if (!bPlay && Loop->IsPlaying()) Loop->Stop();
		}
	};
	switch (Piece)
	{
	case EDHBuildPiece::Campfire:
		if (Fire) Fire->SetBurning(bOn);
		SetLoop(bOn);
		break;
	case EDHBuildPiece::Flamethrower:
		if (Fire) Fire->SetBurning(bActive);
		SetLoop(bActive);
		break;
	case EDHBuildPiece::Generator:
		SetLoop(bOn);
		break;
	case EDHBuildPiece::Lamp:
		if (Light) Light->SetIntensity(bOn && bPowered ? LightBase : 0.f);
		break;
	case EDHBuildPiece::ShockFence:
	{
		const bool bLive = bOn && bPowered;
		for (UStaticMeshComponent* W : Wires)
		{
			DHAssets::Tint(W, bActive ? FLinearColor(0.9f, 0.95f, 1.f) : bLive ? FLinearColor(0.25f, 0.6f, 1.f) : FLinearColor(0.45f, 0.45f, 0.48f));
		}
		break;
	}
	default:
		break;
	}
}

void ADHBuildable::UpdateCropVisuals()
{
	if (!PartRoot || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	while (CropComps.Num() < Crops.Num())
	{
		CropComps.Add(AddPart(nullptr, FTransform(CropSlotLocation(Piece, CropComps.Num()))));
	}
	for (int32 i = 0; i < Crops.Num(); ++i)
	{
		const FDHCropSlot& S = Crops[i];
		UStaticMeshComponent* C = CropComps[i];
		UStaticMesh* Model = nullptr;
		if (S.Crop != EDHCrop::None)
		{
			const FDHCropMeshes* Set = Art->CropMeshes.Find(S.Crop);
			if (Set && Set->Stages.Num() > 0)
			{
				Model = DHAssets::Load(Set->Stages[FMath::Min<int32>(S.Stage, Set->Stages.Num() - 1)]);
			}
		}
		if (Model)
		{
			C->SetStaticMesh(Model);
			C->SetRelativeScale3D(FVector(Piece == EDHBuildPiece::BigPlanter ? 0.8f : 0.7f));
		}
		else if (S.Crop != EDHCrop::None)
		{
			// no models set: a green ball that grows
			DHAssets::Setup(C, EDHShape::Sphere, S.Stage >= 3 ? FLinearColor(0.85f, 0.35f, 0.1f) : FLinearColor(0.15f, 0.5f, 0.12f));
			C->SetRelativeScale3D(FVector(0.15f + 0.15f * S.Stage));
		}
		C->SetVisibility(S.Crop != EDHCrop::None);
	}
}

void ADHBuildable::TickBaseVisuals(float DeltaSeconds)
{
	switch (Piece)
	{
	case EDHBuildPiece::Door:
		DoorAngle = FMath::FInterpConstantTo(DoorAngle, bOn ? 100.f : 0.f, DeltaSeconds, 320.f);
		if (Pivot) Pivot->SetRelativeRotation(FRotator(0.f, DoorAngle, 0.f));
		break;
	case EDHBuildPiece::WindTurbine:
	{
		const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
		const float Wind = GS ? GS->Wind : 0.5f;
		SpinAngle = FMath::Fmod(SpinAngle + DeltaSeconds * (40.f + 260.f * Wind), 360.f);
		if (Pivot) Pivot->SetRelativeRotation(FRotator(0.f, 0.f, SpinAngle));
		break;
	}
	case EDHBuildPiece::Sprinkler:
		if (bOn && bPowered && Pivot)
		{
			SpinAngle = FMath::Fmod(SpinAngle + DeltaSeconds * 220.f, 360.f);
			Pivot->SetRelativeRotation(FRotator(0.f, SpinAngle, 0.f));
		}
		break;
	case EDHBuildPiece::Generator:
		if (bOn && PartRoot)
		{
			// rattles while it runs
			FlickerTime += DeltaSeconds;
			const FVector Jitter(FMath::Sin(FlickerTime * 71.f) * 0.5f, FMath::Sin(FlickerTime * 53.f) * 0.5f, FMath::Abs(FMath::Sin(FlickerTime * 37.f)) * 0.6f);
			Visual->SetWorldTransform(PieceFit(Visual->GetStaticMesh()) * FTransform(PartRoot->GetComponentRotation(), PartRoot->GetComponentLocation() + Jitter));
		}
		if (Loop && bOn && !Loop->IsPlaying()) Loop->Play();
		break;
	case EDHBuildPiece::Campfire:
	case EDHBuildPiece::Flamethrower:
		if (Loop && (Piece == EDHBuildPiece::Campfire ? bOn : bActive) && !Loop->IsPlaying()) Loop->Play();
		break;
	default:
		break;
	}
}

// ============================================================================
// Traps
// ============================================================================

void ADHBuildable::TickTrap()
{
	ADHHordeDirector* Director = ADHHordeDirector::Get(this);
	const bool bLive = bOn && bPowered;
	bool bHit = false;
	if (bLive && Director)
	{
		const FVector Loc = GetActorLocation();
		const float Now = GetWorld()->GetTimeSeconds();
		if (Piece == EDHBuildPiece::Flamethrower)
		{
			const FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
			Director->ForEachNearbyZombie(Loc, 470.f, [&](ADHZombie* Z)
			{
				if (FVector::DotProduct((Z->GetActorLocation() - Loc).GetSafeNormal2D(), Fwd) > 0.8f)
				{
					UGameplayStatics::ApplyDamage(Z, 20.f, GetInstigatorController(), this, UDamageType::StaticClass());
					Z->Ignite(4.f, 15.f, GetInstigatorController());
					bHit = true;
				}
			});
		}
		else
		{
			const FTransform T = GetActorTransform();
			const float HalfW = DHData::GetBuild(Piece).Size.X * 0.5f;
			Director->ForEachNearbyZombie(Loc, HalfW + 150.f, [&](ADHZombie* Z)
			{
				const FVector L = T.InverseTransformPositionNoScale(Z->GetActorLocation());
				if (FMath::Abs(L.X) < HalfW + 30.f && FMath::Abs(L.Y) < 105.f)
				{
					UGameplayStatics::ApplyDamage(Z, 12.f, GetInstigatorController(), this, UDamageType::StaticClass());
					bHit = true;
					if (Now >= NextZapFX)
					{
						NextZapFX = Now + 0.5f;
						const FVector At = T.TransformPositionNoScale(FVector(FMath::Clamp(L.X, -HalfW, HalfW), 0.f, 0.f)) + FVector(0.f, 0.f, 60.f);
						MulticastZap(At);
					}
				}
			});
		}
	}
	if (bHit != bActive)
	{
		bActive = bHit;
		OnRep_State();
	}
}

void ADHBuildable::MulticastZap_Implementation(FVector_NetQuantize At)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	if (UNiagaraSystem* FX = DHAssets::Load(Art->ShockFX))
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, FX, At, FRotator::ZeroRotator, FVector(1.f), true);
	}
	DHAssets::PlaySound3D(this, DHAssets::Load(Art->ImpactSound), At, 1500.f, 0.5f);
}

// ============================================================================
// Use ([F])
// ============================================================================

bool ADHBuildable::HasUse() const
{
	switch (Piece)
	{
	case EDHBuildPiece::Turret: case EDHBuildPiece::Door: case EDHBuildPiece::Campfire: case EDHBuildPiece::Chest: case EDHBuildPiece::Bed:
	case EDHBuildPiece::WaterBarrel: case EDHBuildPiece::Generator: case EDHBuildPiece::SolarPanel: case EDHBuildPiece::WindTurbine:
	case EDHBuildPiece::Battery: case EDHBuildPiece::Lamp: case EDHBuildPiece::Flamethrower: case EDHBuildPiece::ShockFence:
	case EDHBuildPiece::Planter: case EDHBuildPiece::BigPlanter: case EDHBuildPiece::Sprinkler:
		return true;
	default:
		return false;
	}
}

float ADHBuildable::MaxStore() const
{
	switch (Piece)
	{
	case EDHBuildPiece::Generator:   return FuelPerCan * 10.f;
	case EDHBuildPiece::Battery:     return BatteryCapacity;
	case EDHBuildPiece::WaterBarrel: return 8.f;
	case EDHBuildPiece::Campfire:    return 960.f;
	default:                         return 0.f;
	}
}

void ADHBuildable::Use(ADHCharacter* User)
{
	if (!HasAuthority() || !User || User->bDead)
	{
		return;
	}
	UDHInventoryComponent* Inv = User->Inventory;
	const FString Name = DHData::GetBuild(Piece).Name;
	switch (Piece)
	{
	case EDHBuildPiece::Turret:
	{
		if (Ammo >= MaxAmmo)
		{
			BaseTell(User, TEXT("The turret is fully loaded"), GBaseInfo);
			return;
		}
		const int32 Used = Refill(Inv->GetCount(EDHItem::AmmoRifle));
		if (Used <= 0)
		{
			BaseTell(User, TEXT("You need 5.56 ammo to reload the turret"), GBaseWarn);
			return;
		}
		Inv->Remove(EDHItem::AmmoRifle, Used);
		BaseTell(User, FString::Printf(TEXT("Turret reloaded with %d rounds (%d/%d)"), Used, Ammo, MaxAmmo));
		return;
	}
	case EDHBuildPiece::Door:
		bOn = !bOn;
		OnRep_State();
		return;
	case EDHBuildPiece::Campfire:
	{
		if (!bOn)
		{
			if (!Inv->Has(EDHItem::Wood, 1))
			{
				BaseTell(User, TEXT("You need 1 wood to light the fire"), GBaseWarn);
				return;
			}
			Inv->Remove(EDHItem::Wood, 1);
			Store = FMath::Max(Store, 240.f);
			bOn = true;
			OnRep_State();
			BaseTell(User, TEXT("Campfire lit - cook raw meat on it"));
			return;
		}
		const int32 Meat = FMath::Min(Inv->GetCount(EDHItem::RawMeat), 5);
		if (Meat > 0)
		{
			Inv->Remove(EDHItem::RawMeat, Meat);
			Inv->Add(EDHItem::Food, Meat);
			BaseTell(User, FString::Printf(TEXT("Cooked %d raw meat"), Meat));
			return;
		}
		if (Inv->Has(EDHItem::Wood, 1) && Store <= MaxStore() - 240.f)
		{
			Inv->Remove(EDHItem::Wood, 1);
			Store += 240.f;
			BaseTell(User, FString::Printf(TEXT("Added wood - it burns %d more minutes"), FMath::CeilToInt(Store / 60.f)));
			return;
		}
		BaseTell(User, GetInfoLine(), GBaseInfo);
		return;
	}
	case EDHBuildPiece::Bed:
		if (ADHPlayerState* PS = User->GetPlayerState<ADHPlayerState>())
		{
			PS->SpawnBed = this;
			BaseTell(User, TEXT("You will wake up in this bed when you die"));
		}
		return;
	case EDHBuildPiece::WaterBarrel:
	{
		const int32 N = FMath::FloorToInt(Store);
		if (N <= 0)
		{
			BaseTell(User, TEXT("Empty - it fills slowly, fast in the rain"), GBaseInfo);
			return;
		}
		Inv->Add(EDHItem::Water, N);
		Store -= N;
		BaseTell(User, FString::Printf(TEXT("Filled %d water bottles"), N));
		return;
	}
	case EDHBuildPiece::Generator:
	{
		const int32 Cans = Inv->GetCount(EDHItem::Fuel);
		const int32 Room = FMath::FloorToInt((MaxStore() - Store) / FuelPerCan);
		if (Cans > 0 && Room > 0)
		{
			const int32 N = FMath::Min(Cans, Room);
			Inv->Remove(EDHItem::Fuel, N);
			Store += N * FuelPerCan;
			bOn = true;
			OnRep_State();
			BaseTell(User, FString::Printf(TEXT("Filled in %d fuel - the generator runs (it is loud)"), N));
			return;
		}
		if (!bOn && Store <= 0.f)
		{
			BaseTell(User, TEXT("No fuel - search cars and gas stations or buy fuel cans"), GBaseWarn);
			return;
		}
		bOn = !bOn;
		OnRep_State();
		BaseTell(User, bOn ? TEXT("Generator on") : TEXT("Generator off"), GBaseInfo);
		return;
	}
	case EDHBuildPiece::Lamp: case EDHBuildPiece::Flamethrower: case EDHBuildPiece::ShockFence: case EDHBuildPiece::Sprinkler:
		bOn = !bOn;
		if (!bOn && bActive)
		{
			bActive = false;
		}
		OnRep_State();
		BaseTell(User, FString::Printf(TEXT("%s switched %s"), *Name, bOn ? TEXT("on") : TEXT("off")), GBaseInfo);
		return;
	case EDHBuildPiece::SolarPanel: case EDHBuildPiece::WindTurbine: case EDHBuildPiece::Battery:
		BaseTell(User, GetInfoLine(), GBaseInfo);
		return;
	case EDHBuildPiece::Planter: case EDHBuildPiece::BigPlanter:
	{
		// 1) harvest what is ripe
		int32 Food = 0, Water = 0, Harvested = 0;
		for (int32 i = 0; i < Crops.Num(); ++i)
		{
			FDHCropSlot& S = Crops[i];
			if (S.Crop != EDHCrop::None && S.Stage >= 3)
			{
				const FDHCropDef& D = DHData::GetCrop(S.Crop);
				Food += D.Food;
				Water += D.Water;
				Inv->Add(D.Seed, D.SeedsBack);
				S = FDHCropSlot();
				S.bDry = !CropWater.IsValidIndex(i) || CropWater[i] <= 0.f;
				if (CropGrowth.IsValidIndex(i)) CropGrowth[i] = 0.f;
				++Harvested;
			}
		}
		if (Harvested > 0)
		{
			Inv->Add(EDHItem::Food, Food);
			Inv->Add(EDHItem::Water, Water);
			OnRep_Crops();
			BaseTell(User, Water > 0 ? FString::Printf(TEXT("Harvested: +%d food, +%d water and seeds"), Food, Water) : FString::Printf(TEXT("Harvested: +%d food and seeds"), Food));
			const UDHAssetSettings* Art = UDHAssetSettings::Get();
			DHAssets::PlaySound3D(this, DHAssets::Load(Art->HarvestSound.IsNull() ? Art->PickupSound : Art->HarvestSound), GetActorLocation(), 1200.f, 0.7f);
			return;
		}
		// 2) plant the empty slots with the seeds you have most of
		int32 Planted = 0;
		EDHCrop LastCrop = EDHCrop::None;
		for (int32 i = 0; i < Crops.Num(); ++i)
		{
			if (Crops[i].Crop != EDHCrop::None)
			{
				continue;
			}
			EDHItem Best = EDHItem::None;
			for (EDHItem Seed : GSeeds)
			{
				if (Inv->GetCount(Seed) > 0 && (Best == EDHItem::None || Inv->GetCount(Seed) > Inv->GetCount(Best)))
				{
					Best = Seed;
				}
			}
			if (Best == EDHItem::None)
			{
				break;
			}
			Inv->Remove(Best, 1);
			Crops[i].Crop = LastCrop = DHData::CropFromSeed(Best);
			Crops[i].Stage = 0;
			Crops[i].bDry = !CropWater.IsValidIndex(i) || CropWater[i] <= 0.f;
			if (CropGrowth.IsValidIndex(i)) CropGrowth[i] = 0.f;
			++Planted;
		}
		if (Planted > 0)
		{
			OnRep_Crops();
			BaseTell(User, FString::Printf(TEXT("Planted %s%s - keep it watered"), DHData::GetCrop(LastCrop).Name, Planted > 1 ? TEXT(" and more") : TEXT("")));
			return;
		}
		// 3) water it with a bottle
		bool bThirsty = false, bAny = false;
		for (int32 i = 0; i < Crops.Num(); ++i)
		{
			bAny |= Crops[i].Crop != EDHCrop::None;
			bThirsty |= Crops[i].Crop != EDHCrop::None && Crops[i].Stage < 3 && (!CropWater.IsValidIndex(i) || CropWater[i] < 0.35f);
		}
		if (bThirsty && Inv->Has(EDHItem::Water, 1))
		{
			Inv->Remove(EDHItem::Water, 1);
			WaterAll();
			BaseTell(User, TEXT("Watered"));
			return;
		}
		BaseTell(User, bAny ? GetInfoLine() : FString(TEXT("You have no seeds - loot them or buy them at the trader")), bAny ? GBaseInfo : GBaseWarn);
		return;
	}
	default:
		return;
	}
}

FString ADHBuildable::GetUsePrompt(const ADHCharacter* Viewer) const
{
	const UDHInventoryComponent* Inv = Viewer ? Viewer->Inventory : nullptr;
	auto Has = [Inv](EDHItem Item) { return Inv && Inv->Has(Item, 1); };
	switch (Piece)
	{
	case EDHBuildPiece::Turret:
		return FString::Printf(TEXT("Reload turret with 5.56 ammo   (%d/%d)"), Ammo, MaxAmmo);
	case EDHBuildPiece::Door:
		return bOn ? TEXT("Close the door") : TEXT("Open the door");
	case EDHBuildPiece::Campfire:
		if (!bOn) return TEXT("Light the campfire (1 wood)");
		if (Has(EDHItem::RawMeat)) return FString::Printf(TEXT("Cook raw meat (%d)"), Inv->GetCount(EDHItem::RawMeat));
		return Has(EDHItem::Wood) && Store <= MaxStore() - 240.f ? TEXT("Add wood") : FString();
	case EDHBuildPiece::Chest:
		return TEXT("Open the chest");
	case EDHBuildPiece::Bed:
		return TEXT("Sleep here - your respawn point");
	case EDHBuildPiece::WaterBarrel:
		return Store >= 1.f ? FString::Printf(TEXT("Take water (%d)"), FMath::FloorToInt(Store)) : FString();
	case EDHBuildPiece::Generator:
		if (Has(EDHItem::Fuel) && Store <= MaxStore() - FuelPerCan) return FString::Printf(TEXT("Fill in fuel (%d cans)"), Inv->GetCount(EDHItem::Fuel));
		return bOn ? TEXT("Switch the generator off") : (Store > 0.f ? TEXT("Start the generator") : FString());
	case EDHBuildPiece::Lamp: case EDHBuildPiece::Flamethrower: case EDHBuildPiece::ShockFence: case EDHBuildPiece::Sprinkler:
		return bOn ? TEXT("Switch off") : TEXT("Switch on");
	case EDHBuildPiece::Planter: case EDHBuildPiece::BigPlanter:
	{
		bool bRipe = false, bEmpty = false, bDry = false;
		for (const FDHCropSlot& S : Crops)
		{
			bRipe |= S.Crop != EDHCrop::None && S.Stage >= 3;
			bEmpty |= S.Crop == EDHCrop::None;
			bDry |= S.Crop != EDHCrop::None && S.Stage < 3 && S.bDry;
		}
		bool bSeeds = false;
		for (EDHItem Seed : GSeeds) bSeeds |= Has(Seed);
		if (bRipe) return TEXT("Harvest");
		if (bEmpty && bSeeds) return TEXT("Plant seeds");
		if (bDry && Has(EDHItem::Water)) return TEXT("Water it (1 bottle)");
		return FString();
	}
	default:
		return FString();
	}
}

FString ADHBuildable::GetInfoLine() const
{
	auto Grid = [this]()
	{
		FString L = FString::Printf(TEXT("grid: %d W made, %d W used"), GridMade, GridUsed);
		if (GridCapacity > 0)
		{
			L += FString::Printf(TEXT(", battery %d%%"), FMath::RoundToInt(100.f * GridStored / FMath::Max(1, GridCapacity)));
		}
		return L;
	};
	switch (Piece)
	{
	case EDHBuildPiece::Generator:
	{
		const int32 Secs = FMath::CeilToInt(Store);
		return FString::Printf(TEXT("%s, fuel %d:%02d - "), bOn ? TEXT("Running") : TEXT("Off"), Secs / 60, Secs % 60) + Grid();
	}
	case EDHBuildPiece::SolarPanel: case EDHBuildPiece::WindTurbine: case EDHBuildPiece::Battery:
		return Grid().Replace(TEXT("grid:"), TEXT("Grid:"));
	case EDHBuildPiece::Lamp: case EDHBuildPiece::Flamethrower: case EDHBuildPiece::ShockFence: case EDHBuildPiece::Sprinkler:
		if (!bOn) return TEXT("Switched off");
		if (!bPowered) return TEXT("NO POWER - a generator, solar panel or wind turbine within 12 m feeds it");
		return TEXT("Powered - ") + Grid();
	case EDHBuildPiece::Campfire:
		return bOn ? FString::Printf(TEXT("Burning, %d min left"), FMath::CeilToInt(Store / 60.f)) : FString(TEXT("Cold"));
	case EDHBuildPiece::WaterBarrel:
		return FString::Printf(TEXT("%d / %d bottles"), FMath::FloorToInt(Store), FMath::RoundToInt(MaxStore()));
	case EDHBuildPiece::Chest:
		return Stash.Num() > 0 ? FString::Printf(TEXT("%d kinds of things inside"), Stash.Num()) : FString(TEXT("Empty"));
	case EDHBuildPiece::Planter: case EDHBuildPiece::BigPlanter:
	{
		static const TCHAR* Stages[] = { TEXT("seedling"), TEXT("growing"), TEXT("almost ripe"), TEXT("RIPE") };
		TArray<FString> Parts;
		bool bDry = false;
		for (const FDHCropSlot& S : Crops)
		{
			if (S.Crop == EDHCrop::None)
			{
				Parts.Add(TEXT("empty"));
				continue;
			}
			Parts.Add(FString::Printf(TEXT("%s %s"), DHData::GetCrop(S.Crop).Name, Stages[FMath::Min<int32>(S.Stage, 3)]));
			bDry |= S.bDry && S.Stage < 3;
		}
		return FString::Join(Parts, TEXT(", ")) + (bDry ? TEXT(" - NEEDS WATER") : TEXT(""));
	}
	default:
		return FString();
	}
}

// ============================================================================
// Server logic
// ============================================================================

void ADHBuildable::WaterAll()
{
	bool bChanged = false;
	for (int32 i = 0; i < Crops.Num(); ++i)
	{
		if (CropWater.IsValidIndex(i))
		{
			CropWater[i] = 1.f;
		}
		if (Crops[i].bDry)
		{
			Crops[i].bDry = false;
			bChanged = true;
		}
	}
	if (bChanged)
	{
		OnRep_Crops();
	}
}

void ADHBuildable::DebugGrow(float Growth)
{
	for (int32 i = 0; i < Crops.Num() && i < CropGrowth.Num(); ++i)
	{
		if (Crops[i].Crop != EDHCrop::None)
		{
			CropGrowth[i] = FMath::Clamp(Growth + 0.34f * i, 0.f, 1.f);
			Crops[i].Stage = (uint8)FMath::Clamp(FMath::FloorToInt(CropGrowth[i] * 3.f), 0, 3);
		}
	}
	OnRep_Crops();
}

float ADHBuildable::CurrentOutput(const FDHBaseContext& Ctx) const
{
	const float Watts = DHData::GetBuild(Piece).Power;
	switch (Piece)
	{
	case EDHBuildPiece::Generator:   return bOn && Store > 0.f ? Watts : 0.f;
	case EDHBuildPiece::SolarPanel:  return Watts * Ctx.Sun;
	case EDHBuildPiece::WindTurbine: return Watts * FMath::Clamp(0.3f + 0.7f * Ctx.Wind, 0.f, 1.f);
	default:                         return 0.f;
	}
}

void ADHBuildable::ServerSecond(float Dt, const FDHBaseContext& Ctx)
{
	switch (Piece)
	{
	case EDHBuildPiece::Campfire:
		if (bOn)
		{
			// rain puts it out faster
			Store -= Dt * (1.f + 2.f * Ctx.Rain);
			if (Store <= 0.f)
			{
				Store = 0.f;
				bOn = false;
				OnRep_State();
			}
		}
		break;
	case EDHBuildPiece::WaterBarrel:
		Store = FMath::Min(MaxStore(), Store + Dt * (1.f / 90.f + Ctx.Rain / 12.f));
		break;
	case EDHBuildPiece::Planter:
	case EDHBuildPiece::BigPlanter:
	{
		if (Ctx.Rain > 0.3f)
		{
			WaterAll();
		}
		bool bChanged = false;
		for (int32 i = 0; i < Crops.Num() && i < CropGrowth.Num() && i < CropWater.Num(); ++i)
		{
			FDHCropSlot& S = Crops[i];
			if (S.Crop != EDHCrop::None && S.Stage < 3 && CropWater[i] > 0.f)
			{
				CropGrowth[i] += Dt / FMath::Max(1.f, DHData::GetCrop(S.Crop).GrowSeconds);
			}
			// a watering lasts four minutes
			CropWater[i] = FMath::Max(0.f, CropWater[i] - Dt / 240.f);
			const uint8 Stage = S.Crop == EDHCrop::None ? 0 : (uint8)FMath::Clamp(FMath::FloorToInt(CropGrowth[i] * 3.f), 0, 3);
			const bool bDry = CropWater[i] <= 0.f;
			if (Stage != S.Stage || bDry != S.bDry)
			{
				S.Stage = Stage;
				S.bDry = bDry;
				bChanged = true;
			}
		}
		if (bChanged)
		{
			OnRep_Crops();
		}
		break;
	}
	default:
		break;
	}
}

void ADHBuildable::ServerTickBase(UWorld* World, float Dt)
{
	if (!World)
	{
		return;
	}
	const ADHGameState* GS = World->GetGameState<ADHGameState>();
	FDHBaseContext Ctx;
	if (GS)
	{
		Ctx.Rain = GS->Rain;
		Ctx.Wind = GS->Wind;
		Ctx.Sun = DHBase::SunFactor(GS->TimeOfDay, FMath::Max(GS->Rain, GS->Cloud * 0.75f)); // clouds shade the panels too
	}
	TArray<ADHBuildable*> Nodes, Planters, Sprinklers;
	for (TActorIterator<ADHBuildable> It(World); It; ++It)
	{
		ADHBuildable* B = *It;
		if (!IsValid(B) || B->IsActorBeingDestroyed() || B->Piece < EDHBuildPiece::StoneWall)
		{
			continue;
		}
		B->ServerSecond(Dt, Ctx);
		if (B->IsPowerPiece()) Nodes.Add(B);
		if (B->IsPlanter()) Planters.Add(B);
		if (B->Piece == EDHBuildPiece::Sprinkler) Sprinklers.Add(B);
	}

	// grids: power pieces within GridRange of each other (chains count)
	const int32 N = Nodes.Num();
	TArray<int32> Parent;
	Parent.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		Parent[i] = i;
	}
	auto Find = [&Parent](int32 i)
	{
		while (Parent[i] != i)
		{
			Parent[i] = Parent[Parent[i]];
			i = Parent[i];
		}
		return i;
	};
	for (int32 i = 0; i < N; ++i)
	{
		for (int32 j = i + 1; j < N; ++j)
		{
			if (FVector::DistSquared(Nodes[i]->GetActorLocation(), Nodes[j]->GetActorLocation()) <= FMath::Square(GridRange))
			{
				Parent[Find(i)] = Find(j);
			}
		}
	}
	TMap<int32, TArray<ADHBuildable*>> Grids;
	for (int32 i = 0; i < N; ++i)
	{
		Grids.FindOrAdd(Find(i)).Add(Nodes[i]);
	}
	const float Now = World->GetTimeSeconds();
	for (TPair<int32, TArray<ADHBuildable*>>& Pair : Grids)
	{
		TArray<ADHBuildable*>& Grid = Pair.Value;
		float Made = 0.f, Used = 0.f, Stored = 0.f, Capacity = 0.f;
		for (ADHBuildable* B : Grid)
		{
			if (B->Piece == EDHBuildPiece::Battery)
			{
				Stored += B->Store;
				Capacity += BatteryCapacity;
			}
			else if (B->IsConsumer())
			{
				Used += B->bOn ? -DHData::GetBuild(B->Piece).Power : 0.f;
			}
			else
			{
				Made += B->CurrentOutput(Ctx);
			}
			// generators burn fuel and make noise while they run
			if (B->Piece == EDHBuildPiece::Generator && B->bOn)
			{
				B->Store = FMath::Max(0.f, B->Store - Dt);
				if (B->Store <= 0.f)
				{
					B->bOn = false;
					B->OnRep_State();
				}
				else if (Now >= B->NextBaseNoise)
				{
					B->NextBaseNoise = Now + 4.f;
					if (ADHHordeDirector* Director = ADHHordeDirector::Get(B))
					{
						Director->ReportNoise(B->GetActorLocation(), 2200.f);
					}
				}
			}
		}
		// what is left over charges the batteries, a shortfall drains them
		float Net = (Made - Used) * Dt;
		bool bOk = true;
		if (Net >= 0.f)
		{
			for (ADHBuildable* B : Grid)
			{
				if (B->Piece == EDHBuildPiece::Battery && Net > 0.f)
				{
					const float Add = FMath::Min(Net, BatteryCapacity - B->Store);
					B->Store += Add;
					Net -= Add;
				}
			}
		}
		else if (Stored >= -Net)
		{
			float Need = -Net;
			for (ADHBuildable* B : Grid)
			{
				if (B->Piece == EDHBuildPiece::Battery && Need > 0.f)
				{
					const float Take = FMath::Min(Need, B->Store);
					B->Store -= Take;
					Need -= Take;
				}
			}
		}
		else
		{
			bOk = false;
		}
		Stored = 0.f;
		for (ADHBuildable* B : Grid)
		{
			Stored += B->Piece == EDHBuildPiece::Battery ? B->Store : 0.f;
		}
		for (ADHBuildable* B : Grid)
		{
			B->GridMade = (int16)FMath::RoundToInt(Made);
			B->GridUsed = (int16)FMath::RoundToInt(Used);
			B->GridStored = FMath::RoundToInt(Stored);
			B->GridCapacity = FMath::RoundToInt(Capacity);
			const bool bNew = B->IsConsumer() ? bOk : (Made > 0.f || Stored > 0.f);
			if (B->bPowered != bNew)
			{
				B->bPowered = bNew;
				B->OnRep_State();
			}
		}
	}

	// powered sprinklers water the planters around them
	for (ADHBuildable* S : Sprinklers)
	{
		if (S->bOn && S->bPowered)
		{
			for (ADHBuildable* P : Planters)
			{
				if (FVector::DistSquared(S->GetActorLocation(), P->GetActorLocation()) <= FMath::Square(560.f))
				{
					P->WaterAll();
				}
			}
		}
	}
}

// ============================================================================
// Chest
// ============================================================================

int32 ADHBuildable::StashCount(EDHItem Item) const
{
	for (const FDHItemStack& S : Stash)
	{
		if (S.Item == Item)
		{
			return S.Count;
		}
	}
	return 0;
}

void ADHBuildable::StashAdd(EDHItem Item, int32 Count)
{
	if (Count <= 0 || Item == EDHItem::None)
	{
		return;
	}
	for (FDHItemStack& S : Stash)
	{
		if (S.Item == Item)
		{
			S.Count += Count;
			return;
		}
	}
	Stash.Add(FDHItemStack(Item, Count));
}

int32 ADHBuildable::StashRemove(EDHItem Item, int32 Count)
{
	for (int32 i = 0; i < Stash.Num(); ++i)
	{
		if (Stash[i].Item == Item)
		{
			const int32 Taken = FMath::Min(Count, Stash[i].Count);
			Stash[i].Count -= Taken;
			if (Stash[i].Count <= 0)
			{
				Stash.RemoveAt(i);
			}
			return Taken;
		}
	}
	return 0;
}
