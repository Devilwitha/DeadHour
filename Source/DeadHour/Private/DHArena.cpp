#include "DHArena.h"

#include "DHAssetSettings.h"
#include "DHCharacter.h"
#include "DHGameMode.h"
#include "DHGameState.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHZombie.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "Camera/PlayerCameraManager.h"

#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	/** What the lucky crate can roll: everything but the starting pistol. */
	const EDHWeaponId GCrateGuns[] =
	{
		EDHWeaponId::Rifle, EDHWeaponId::SMG, EDHWeaponId::Shotgun, EDHWeaponId::Sniper, EDHWeaponId::AK, EDHWeaponId::Val,
		EDHWeaponId::P90, EDHWeaponId::Mac, EDHWeaponId::AutoShotgun, EDHWeaponId::LMG, EDHWeaponId::GL, EDHWeaponId::M45,
		EDHWeaponId::DMR, EDHWeaponId::Slug, EDHWeaponId::M4A4, EDHWeaponId::M1982, EDHWeaponId::CoachGun, EDHWeaponId::HandCannon,
		EDHWeaponId::Burst, EDHWeaponId::Shredder, EDHWeaponId::Arc,
	};

	FLinearColor BoostColor(EDHBoost Boost)
	{
		switch (Boost)
		{
		case EDHBoost::Tough:        return FLinearColor(0.9f, 0.12f, 0.08f);
		case EDHBoost::QuickHands:   return FLinearColor(0.2f, 0.85f, 0.25f);
		case EDHBoost::Sprinter:     return FLinearColor(1.f, 0.75f, 0.1f);
		case EDHBoost::SecondChance: return FLinearColor(0.2f, 0.5f, 1.f);
		default:                     return FLinearColor::White;
		}
	}
}

// ============================================================================
// Station
// ============================================================================

ADHArenaStation::ADHArenaStation()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(4.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Body->SetCanEverAffectNavigation(false);
	GunMount = CreateDefaultSubobject<USceneComponent>(TEXT("GunMount"));
	GunMount->SetupAttachment(Root);
	GunSkeletal = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("GunSkeletal"));
	GunSkeletal->SetupAttachment(GunMount);
	GunSkeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunSkeletal->SetVisibility(false);
	GunStatic = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunStatic"));
	GunStatic->SetupAttachment(GunMount);
	GunStatic->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunStatic->SetVisibility(false);
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(320.f);
	Glow->SetIntensity(0.f);
	Glow->SetVisibility(false);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetTextRenderColor(FColor(255, 214, 110));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetVisibility(false);
}

void ADHArenaStation::SetLabel(const FString& Text, const FVector& At, float Yaw, float Size)
{
	Label->SetText(FText::FromString(Text));
	Label->SetRelativeLocationAndRotation(At, FRotator(0.f, Yaw, 0.f));
	Label->SetWorldSize(Size);
	Label->SetVisibility(true);
}

void ADHArenaStation::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHArenaStation, Kind);
	DOREPLIFETIME(ADHArenaStation, Weapon);
	DOREPLIFETIME(ADHArenaStation, Boost);
	DOREPLIFETIME(ADHArenaStation, Price);
	DOREPLIFETIME(ADHArenaStation, CrateState);
	DOREPLIFETIME(ADHArenaStation, CrateGun);
	DOREPLIFETIME(ADHArenaStation, CrateOwner);
}

ADHArenaStation* ADHArenaStation::Spawn(UWorld* World, EDHStation InKind, const FTransform& Xform, int32 InPrice, EDHWeaponId InWeapon, EDHBoost InBoost, int32 InGate)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADHArenaStation* S = World->SpawnActorDeferred<ADHArenaStation>(ADHArenaStation::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!S)
	{
		return nullptr;
	}
	S->Kind = InKind;
	S->Price = InPrice;
	S->Weapon = InWeapon;
	S->Boost = InBoost;
	S->GateIndex = InGate;
	S->FinishSpawning(Xform);
	return S;
}

void ADHArenaStation::BeginPlay()
{
	Super::BeginPlay();
	ApplyLook();
}

void ADHArenaStation::OnRep_Look()
{
	bLookApplied = false;
	ApplyLook();
}

UStaticMeshComponent* ADHArenaStation::AddPart(const FVector& Center, const FVector& Size, const FLinearColor& Color)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetupAttachment(Root);
	Part->RegisterComponent();
	Part->SetStaticMesh(DHAssets::Mesh(EDHShape::Cube));
	Part->SetRelativeLocation(Center);
	Part->SetRelativeScale3D(Size / 100.f);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	DHAssets::Tint(Part, Color);
	Parts.Add(Part);
	return Part;
}

void ADHArenaStation::ApplyLook()
{
	if (bLookApplied)
	{
		return;
	}
	bLookApplied = true;
	for (UStaticMeshComponent* P : Parts)
	{
		if (P) P->DestroyComponent();
	}
	Parts.Reset();
	Glow->SetVisibility(false);
	ShowGun(EDHWeaponId::None);

	const FLinearColor Steel(0.07f, 0.07f, 0.08f);
	const FLinearColor Rust(0.32f, 0.13f, 0.06f);
	switch (Kind)
	{
	case EDHStation::WallWeapon:
	{
		// a pale board on the wall with a bright frame (it hangs in the walls' shadow), the gun on it, name and price above
		Body->SetBoxExtent(FVector(8.f, 62.f, 40.f));
		Body->SetRelativeLocation(FVector(8.f, 0.f, 150.f));
		AddPart(FVector(4.f, 0.f, 150.f), FVector(4.f, 124.f, 64.f), FLinearColor(0.2f, 0.19f, 0.16f));
		AddPart(FVector(6.f, 0.f, 183.f), FVector(2.f, 128.f, 3.f), FLinearColor(1.4f, 1.2f, 0.8f));
		AddPart(FVector(6.f, 0.f, 117.f), FVector(2.f, 128.f, 3.f), FLinearColor(1.4f, 1.2f, 0.8f));
		GunMount->SetRelativeLocation(FVector(16.f, 0.f, 150.f));
		ShowGun(Weapon);
		SetLabel(FString::Printf(TEXT("%s  %d"), DHData::GetWeapon(Weapon).Name, Price), FVector(8.f, 0.f, 200.f));
		break;
	}
	case EDHStation::Gate:
	{
		// a rusted barred gate filling the gap in the wall
		Body->SetBoxExtent(FVector(15.f, 175.f, 140.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
		for (const float Y : { -168.f, 168.f })
		{
			AddPart(FVector(0.f, Y, 140.f), FVector(14.f, 14.f, 280.f), Rust);
		}
		AddPart(FVector(0.f, 0.f, 272.f), FVector(12.f, 350.f, 12.f), Rust);
		AddPart(FVector(0.f, 0.f, 150.f), FVector(8.f, 340.f, 8.f), Rust);
		AddPart(FVector(0.f, 0.f, 45.f), FVector(6.f, 340.f, 90.f), FLinearColor(0.22f, 0.1f, 0.05f));
		for (float Y = -140.f; Y <= 140.f; Y += 28.f)
		{
			AddPart(FVector(0.f, Y, 175.f), FVector(4.f, 4.f, 190.f), Steel);
		}
		// a chain and a padlock in the middle; the price faces the yard it is opened from
		AddPart(FVector(9.f, 0.f, 150.f), FVector(6.f, 30.f, 22.f), FLinearColor(0.45f, 0.42f, 0.35f));
		AddPart(FVector(-9.f, 0.f, 150.f), FVector(6.f, 30.f, 22.f), FLinearColor(0.45f, 0.42f, 0.35f));
		SetLabel(FString::Printf(TEXT("GATE  %d"), Price), FVector(-16.f, 0.f, 225.f), 180.f, 26.f);
		break;
	}
	case EDHStation::Crate:
	{
		// a long wooden crate with iron bands; the gun rises out of it (the box reaches up to eye height: looking
		// straight at it is enough)
		Body->SetBoxExtent(FVector(36.f, 66.f, 90.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
		SetLabel(FString::Printf(TEXT("LUCKY CRATE  %d"), Price), FVector(30.f, 0.f, 190.f));
		AddPart(FVector(0.f, 0.f, 35.f), FVector(70.f, 130.f, 70.f), FLinearColor(0.33f, 0.2f, 0.09f));
		for (const float Y : { -48.f, 48.f })
		{
			AddPart(FVector(0.f, Y, 35.f), FVector(72.f, 6.f, 72.f), Steel);
		}
		AddPart(FVector(0.f, 0.f, 73.f), FVector(66.f, 126.f, 6.f), FLinearColor(0.4f, 0.26f, 0.12f));
		AddPart(FVector(36.f, 0.f, 40.f), FVector(2.f, 40.f, 14.f), FLinearColor(0.2f, 0.6f, 1.f));
		Glow->SetRelativeLocation(FVector(30.f, 0.f, 110.f));
		Glow->SetLightColor(FLinearColor(0.3f, 0.6f, 1.f));
		Glow->SetIntensity(1800.f);
		Glow->SetVisibility(true);
		GunMount->SetRelativeLocation(FVector(0.f, 0.f, 95.f));
		break;
	}
	case EDHStation::Boost:
	{
		// a tall injector cabinet in its colour, with a glowing window
		const FLinearColor C = BoostColor(Boost);
		Body->SetBoxExtent(FVector(26.f, 36.f, 96.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 96.f));
		AddPart(FVector(0.f, 0.f, 95.f), FVector(50.f, 70.f, 190.f), C * 0.55f);
		AddPart(FVector(26.f, 0.f, 120.f), FVector(2.f, 46.f, 70.f), C);
		AddPart(FVector(26.f, 0.f, 55.f), FVector(3.f, 40.f, 12.f), FLinearColor(0.02f, 0.02f, 0.02f));
		AddPart(FVector(0.f, 0.f, 192.f), FVector(54.f, 74.f, 6.f), Steel);
		SetLabel(FString::Printf(TEXT("%s  %d"), *BoostName(Boost).ToUpper(), Price), FVector(30.f, 0.f, 215.f), 0.f, 20.f);
		Glow->SetRelativeLocation(FVector(60.f, 0.f, 130.f));
		Glow->SetLightColor(C);
		Glow->SetIntensity(1500.f);
		Glow->SetVisibility(true);
		break;
	}
	case EDHStation::Forge:
	{
		// a heavy bench with an anvil and glowing coals
		Body->SetBoxExtent(FVector(40.f, 75.f, 90.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
		SetLabel(FString::Printf(TEXT("FORGE  %d"), Price), FVector(42.f, 0.f, 175.f));
		AddPart(FVector(0.f, 0.f, 45.f), FVector(80.f, 150.f, 90.f), Steel);
		AddPart(FVector(0.f, -30.f, 104.f), FVector(34.f, 60.f, 26.f), FLinearColor(0.12f, 0.12f, 0.13f));
		AddPart(FVector(0.f, 45.f, 94.f), FVector(50.f, 50.f, 8.f), FLinearColor(1.f, 0.35f, 0.05f));
		Glow->SetRelativeLocation(FVector(40.f, 45.f, 140.f));
		Glow->SetLightColor(FLinearColor(1.f, 0.45f, 0.1f));
		Glow->SetIntensity(2500.f);
		Glow->SetVisibility(true);
		break;
	}
	}
}

void ADHArenaStation::ShowGun(EDHWeaponId Id)
{
	GunSkeletal->SetVisibility(false);
	GunStatic->SetVisibility(false);
	if (Id == EDHWeaponId::None || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FDHWeaponVisual* V = UDHAssetSettings::Get()->FindWeapon(Id);
	if (!V)
	{
		return;
	}
	FBox Bounds(ForceInit);
	USceneComponent* Shown = nullptr;
	if (USkeletalMesh* Skel = DHAssets::Load(V->SkeletalMesh))
	{
		GunSkeletal->SetSkeletalMeshAsset(Skel);
		Bounds = Skel->GetBounds().GetBox();
		Shown = GunSkeletal;
	}
	else if (UStaticMesh* Mesh = DHAssets::Load(V->StaticMesh))
	{
		GunStatic->SetStaticMesh(Mesh);
		Bounds = Mesh->GetBoundingBox();
		Shown = GunStatic;
	}
	if (!Shown || !Bounds.IsValid)
	{
		return;
	}
	// a gun that shares its model with another one wears its own finish here too
	if (UMeshComponent* Paint = Cast<UMeshComponent>(Shown))
	{
		Paint->EmptyOverrideMaterials();
		const uint8 Skin = DHData::FactorySkin(Id);
		const TArray<TSoftObjectPtr<UMaterialInterface>>& Skins = UDHAssetSettings::Get()->WeaponSkins;
		if (UMaterialInterface* SkinMat = Skins.IsValidIndex(Skin - 1) ? DHAssets::Load(Skins[Skin - 1]) : nullptr)
		{
			Paint->SetMaterial(0, SkinMat);
		}
	}
	// hang it sideways: the barrel (its longest side) along the board, centered on it
	const FVector Size = Bounds.GetSize();
	const bool bLongX = Size.X > Size.Y;
	const FRotator Turn(0.f, bLongX ? 90.f : 0.f, 0.f);
	const float Scale = FMath::Min(1.f, 110.f / FMath::Max(1.f, FMath::Max(Size.X, Size.Y)));
	Shown->SetRelativeScale3D(FVector(Scale));
	Shown->SetRelativeRotation(Turn);
	Shown->SetRelativeLocation(-Turn.RotateVector(Bounds.GetCenter()) * Scale);
	Shown->SetVisibility(true);
}

void ADHArenaStation::OnRep_Crate()
{
	if (CrateState == 1)
	{
		RollStart = GetWorld()->GetTimeSeconds();
		RollFlip = 0.f;
		SetActorTickEnabled(true);
	}
	else if (CrateState == 2)
	{
		ShowGun(CrateGun);
		SetActorTickEnabled(true);
	}
	else
	{
		ShowGun(EDHWeaponId::None);
		GunMount->SetRelativeLocation(FVector(0.f, 0.f, 95.f));
		SetActorTickEnabled(false);
	}
}

void ADHArenaStation::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Kind != EDHStation::Crate || GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (CrateState == 1)
	{
		// the guns flick by, slower towards the end, while it rises out of the crate
		const float T = Now - RollStart;
		RollFlip -= DeltaSeconds;
		if (RollFlip <= 0.f)
		{
			RollFlip = 0.06f + 0.05f * T;
			ShowGun(GCrateGuns[FMath::RandRange(0, UE_ARRAY_COUNT(GCrateGuns) - 1)]);
		}
		GunMount->SetRelativeLocation(FVector(0.f, 0.f, 95.f + FMath::Min(T, 3.f) * 15.f));
	}
	else if (CrateState == 2)
	{
		GunMount->SetRelativeLocation(FVector(0.f, 0.f, 140.f + 4.f * FMath::Sin(Now * 2.f)));
		GunMount->SetRelativeRotation(FRotator(0.f, 20.f * FMath::Sin(Now * 0.8f), 0.f));
	}
}

FString ADHArenaStation::BoostName(EDHBoost InBoost)
{
	switch (InBoost)
	{
	case EDHBoost::Tough:        return TEXT("TOUGH");
	case EDHBoost::QuickHands:   return TEXT("QUICK HANDS");
	case EDHBoost::Sprinter:     return TEXT("SPRINTER");
	case EDHBoost::SecondChance: return TEXT("SECOND CHANCE");
	default:                     return TEXT("");
	}
}

FString ADHArenaStation::BoostInfo(EDHBoost InBoost)
{
	switch (InBoost)
	{
	case EDHBoost::Tough:        return TEXT("take 40% less damage");
	case EDHBoost::QuickHands:   return TEXT("reload twice as fast");
	case EDHBoost::Sprinter:     return TEXT("move 15% faster");
	case EDHBoost::SecondChance: return TEXT("get back up once when you go down");
	default:                     return TEXT("");
	}
}

FString ADHArenaStation::GetPrompt(const ADHCharacter* Char) const
{
	if (!Char || IsHidden())
	{
		return FString();
	}
	switch (Kind)
	{
	case EDHStation::WallWeapon:
	{
		const FDHWeaponDef& W = DHData::GetWeapon(Weapon);
		const bool bHave = Char->Slots[0] == Weapon || Char->Slots[1] == Weapon;
		return bHave ? FString::Printf(TEXT("Ammo for %s - %d"), W.Name, Price / 2) : FString::Printf(TEXT("Buy %s - %d"), W.Name, Price);
	}
	case EDHStation::Gate:
		return FString::Printf(TEXT("Open the gate - %d"), Price);
	case EDHStation::Crate:
		if (CrateState == 0)
		{
			return FString::Printf(TEXT("Lucky crate: a random gun - %d"), Price);
		}
		if (CrateState == 2 && CrateOwner == Char->GetPlayerState())
		{
			return FString::Printf(TEXT("Take the %s"), DHData::GetWeapon(CrateGun).Name);
		}
		return FString();
	case EDHStation::Boost:
		return Char->HasBoost(Boost) ? FString::Printf(TEXT("%s - you have it"), *BoostName(Boost))
			: FString::Printf(TEXT("%s: %s - %d"), *BoostName(Boost), *BoostInfo(Boost), Price);
	case EDHStation::Forge:
	{
		const EDHWeaponId Id = Char->GetActiveWeaponId();
		if (Id == EDHWeaponId::None)
		{
			return TEXT("Forge: hold a gun to forge it");
		}
		const uint8 Slot = Char->ActiveSlot < 2 ? Char->ActiveSlot : 0;
		return Char->Mods[Slot].Tier >= 3 ? FString::Printf(TEXT("%s is forged already"), DHData::GetWeapon(Id).Name)
			: FString::Printf(TEXT("Forge %s: more damage, a bigger magazine - %d"), DHData::GetWeapon(Id).Name, Price);
	}
	}
	return FString();
}

void ADHArenaStation::Tell(ADHCharacter* Char, const FString& Text, const FLinearColor& Color) const
{
	if (ADHPlayerController* PC = Char ? Cast<ADHPlayerController>(Char->GetController()) : nullptr)
	{
		PC->ClientNotify(Text, Color);
	}
}

bool ADHArenaStation::Pay(ADHCharacter* Char, int32 Amount) const
{
	ADHPlayerState* PS = Char ? Char->GetPlayerState<ADHPlayerState>() : nullptr;
	if (!PS)
	{
		return false;
	}
	if (PS->Cash < Amount)
	{
		Tell(Char, FString::Printf(TEXT("Not enough points (%d of %d)"), PS->Cash, Amount), FLinearColor(1.f, 0.4f, 0.3f));
		return false;
	}
	PS->Cash -= Amount;
	PS->ForceNetUpdate();
	return true;
}

void ADHArenaStation::Use(ADHCharacter* Char)
{
	if (!Char || Char->bDead || IsHidden()) // a gate that just opened is on its way out
	{
		return;
	}
	switch (Kind)
	{
	case EDHStation::WallWeapon:
	{
		const bool bHave = Char->Slots[0] == Weapon || Char->Slots[1] == Weapon;
		if (bHave)
		{
			if (!Char->ArenaRefillAmmo(Weapon))
			{
				Tell(Char, TEXT("Your ammo is full"), FLinearColor(0.8f, 0.8f, 0.8f));
				return;
			}
			// paid after the check: a full gun costs nothing (refilled again if the points are short)
			if (!Pay(Char, Price / 2))
			{
				return;
			}
		}
		else
		{
			if (!Pay(Char, Price))
			{
				return;
			}
			Char->ArenaGiveWeapon(Weapon);
		}
		MulticastSound(0, GetActorLocation() + FVector(0.f, 0.f, 150.f), 1500.f);
		break;
	}
	case EDHStation::Gate:
		if (!Pay(Char, Price))
		{
			return;
		}
		if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
		{
			GM->ArenaGateOpened(GateIndex, Char);
		}
		MulticastSound(1, GetActorLocation() + FVector(0.f, 0.f, 120.f), 3000.f);
		// out of the way at once; destroyed a moment later, once the sound is on its way to everyone
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
		SetLifeSpan(0.5f);
		break;
	case EDHStation::Crate:
		if (CrateState == 0)
		{
			if (!Pay(Char, Price))
			{
				return;
			}
			// never one you already carry
			TArray<EDHWeaponId> Pool;
			for (const EDHWeaponId Id : GCrateGuns)
			{
				if (Char->Slots[0] != Id && Char->Slots[1] != Id) Pool.Add(Id);
			}
			CrateGun = Pool[FMath::RandRange(0, Pool.Num() - 1)];
			CrateOwner = Char->GetPlayerState();
			CrateState = 1;
			OnRep_Crate();
			GetWorldTimerManager().SetTimer(CrateTimer, this, &ADHArenaStation::CrateTimeUp, 3.2f, false);
		}
		else if (CrateState == 2 && CrateOwner == Char->GetPlayerState())
		{
			Char->ArenaGiveWeapon(CrateGun);
			MulticastSound(0, GetActorLocation() + FVector(0.f, 0.f, 120.f), 1500.f);
			CrateState = 0;
			CrateGun = EDHWeaponId::None;
			CrateOwner = nullptr;
			GetWorldTimerManager().ClearTimer(CrateTimer);
			OnRep_Crate();
		}
		break;
	case EDHStation::Boost:
		if (Char->HasBoost(Boost) || !Pay(Char, Price))
		{
			return;
		}
		Char->GiveBoost(Boost);
		Tell(Char, BoostName(Boost) + TEXT(": ") + BoostInfo(Boost), BoostColor(Boost));
		MulticastSound(2, GetActorLocation() + FVector(0.f, 0.f, 120.f), 1500.f);
		break;
	case EDHStation::Forge:
	{
		const uint8 Slot = Char->ActiveSlot < 2 ? Char->ActiveSlot : 0;
		if (Char->GetActiveWeaponId() == EDHWeaponId::None || Char->Mods[Slot].Tier >= 3 || !Pay(Char, Price))
		{
			return;
		}
		Char->ArenaForge();
		Tell(Char, FString::Printf(TEXT("%s forged: Mk IV"), DHData::GetWeapon(Char->GetActiveWeaponId()).Name), FLinearColor(1.f, 0.6f, 0.2f));
		MulticastSound(1, GetActorLocation() + FVector(0.f, 0.f, 100.f), 2000.f);
		break;
	}
	}
}

void ADHArenaStation::MulticastSound_Implementation(uint8 Which, FVector_NetQuantize At, float Radius)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	const TSoftObjectPtr<USoundBase>& Sound = Which == 0 ? Art->EquipSound : Which == 1 ? Art->BuildSound : Art->MedicalSound;
	DHAssets::PlaySound3D(this, DHAssets::Load(Sound), At, Radius);
}

void ADHArenaStation::CrateTimeUp()
{
	if (CrateState == 1)
	{
		// up it comes: the owner has a few seconds to take it
		CrateState = 2;
		OnRep_Crate();
		GetWorldTimerManager().SetTimer(CrateTimer, this, &ADHArenaStation::CrateTimeUp, 9.f, false);
		return;
	}
	CrateState = 0;
	CrateGun = EDHWeaponId::None;
	CrateOwner = nullptr;
	OnRep_Crate();
}

// ============================================================================
// Breach
// ============================================================================

ADHArenaBreach::ADHArenaBreach()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(5.f);
	Tags.Add(TEXT("DHSmash"));   // the infected tear at it like at a barricade

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	auto SurvivorsOnly = [](UBoxComponent* Box)
	{
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetCollisionObjectType(ECC_WorldDynamic);
		Box->SetCollisionResponseToAllChannels(ECR_Ignore);
		Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		Box->SetCanEverAffectNavigation(false);
	};
	// the hole is one wall piece wide (3.5 m) and one storey high
	Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
	Blocker->SetupAttachment(Root);
	Blocker->SetBoxExtent(FVector(12.f, 175.f, 140.f));
	Blocker->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	SurvivorsOnly(Blocker);
	BoardBlock = CreateDefaultSubobject<UBoxComponent>(TEXT("BoardBlock"));
	BoardBlock->SetupAttachment(Root);
	BoardBlock->SetBoxExtent(FVector(8.f, 175.f, 110.f));
	BoardBlock->SetRelativeLocation(FVector(-28.f, 0.f, 110.f));
	SurvivorsOnly(BoardBlock);
	for (int32 i = 0; i < MaxBoards; ++i)
	{
		Board[i] = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Board%d"), i));
		Board[i]->SetupAttachment(Root);
		Board[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Board[i]->SetCanEverAffectNavigation(false);
	}
}

void ADHArenaBreach::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHArenaBreach, Boards);
}

ADHArenaBreach* ADHArenaBreach::Spawn(UWorld* World, const FTransform& Xform, int32 InZone)
{
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADHArenaBreach* B = World->SpawnActor<ADHArenaBreach>(ADHArenaBreach::StaticClass(), Xform, P);
	if (B)
	{
		B->Zone = InZone;
	}
	return B;
}

void ADHArenaBreach::BeginPlay()
{
	Super::BeginPlay();
	ApplyBoards();
	// the infected already about (a client: the breach can come in after them)
	for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
	{
		It->GetCapsuleComponent()->IgnoreComponentWhenMoving(Blocker, true);
	}
}

void ADHArenaBreach::LetThrough(ACharacter* Infected)
{
	if (!Infected || !Infected->GetCapsuleComponent() || !Infected->GetWorld())
	{
		return;
	}
	for (TActorIterator<ADHArenaBreach> It(Infected->GetWorld()); It; ++It)
	{
		Infected->GetCapsuleComponent()->IgnoreComponentWhenMoving(It->Blocker, true);
	}
}

void ADHArenaBreach::OnRep_Boards()
{
	ApplyBoards();
}

void ADHArenaBreach::ApplyBoards()
{
	// boards nailed across the hole, a little crooked; set up the first time they show
	UStaticMesh* Cube = DHAssets::Mesh(EDHShape::Cube);
	for (int32 i = 0; i < MaxBoards; ++i)
	{
		UStaticMeshComponent* B = Board[i];
		if (B->GetStaticMesh() != Cube)
		{
			const float Tilt = ((i * 37) % 11 - 5) * 1.6f;
			B->SetStaticMesh(Cube);
			B->SetRelativeLocation(FVector(-32.f, ((i * 53) % 7 - 3) * 6.f, 35.f + i * 36.f));
			B->SetRelativeRotation(FRotator(0.f, 0.f, Tilt));
			B->SetRelativeScale3D(FVector(5.f, 380.f, 17.f) / 100.f);
			DHAssets::Tint(B, FLinearColor(0.36f, 0.24f, 0.13f) * (0.8f + 0.08f * (i % 3)));
		}
		B->SetVisibility(i < Boards);
	}
	BoardBlock->SetCollisionEnabled(Boards > 0 ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	// a board torn off, or one nailed back on: everyone hears it (the server sees it happen, clients by OnRep)
	if (ShownBoards >= 0 && Boards != ShownBoards && GetNetMode() != NM_DedicatedServer)
	{
		if (Boards < ShownBoards)
		{
			DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->MeleeHitSound), GetActorLocation() + FVector(0.f, 0.f, 110.f), 2500.f, 0.8f, 0.7f);
		}
		else
		{
			DHAssets::PlaySound3D(this, DHAssets::Load(UDHAssetSettings::Get()->BuildSound), GetActorLocation() + FVector(0.f, 0.f, 110.f), 2000.f, 0.7f);
		}
	}
	ShownBoards = Boards;
}

float ADHArenaBreach::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// only the infected tear the boards off (a stray bullet or grenade leaves them on)
	if (!HasAuthority() || Boards <= 0 || !DamageCauser || !DamageCauser->IsA<APawn>() || DamageCauser->IsA<ADHCharacter>())
	{
		return 0.f;
	}
	BoardHealth += DamageAmount;
	// a shambler's two hits a board
	while (BoardHealth >= 24.f && Boards > 0)
	{
		BoardHealth -= 24.f;
		--Boards;
	}
	ApplyBoards();
	return DamageAmount;
}

bool ADHArenaBreach::Repair(ADHCharacter* By)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (!HasAuthority() || Boards >= MaxBoards || Now < NextRepair)
	{
		return false;
	}
	NextRepair = Now + 0.6f;
	++Boards;
	BoardHealth = 0.f;
	ApplyBoards();
	return true;
}

// ============================================================================
// Power-up
// ============================================================================

ADHArenaPowerUp::ADHArenaPowerUp()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(4.f);

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Spinner = CreateDefaultSubobject<USceneComponent>(TEXT("Spinner"));
	Spinner->SetupAttachment(Root);
	Spinner->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
	auto Visual = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Parent);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(false);
		return C;
	};
	// a block on its corner, a smaller bright one in it, a ring of light on the floor
	Core = Visual(TEXT("Core"), Spinner);
	Core->SetRelativeRotation(FRotator(45.f, 0.f, 35.26f));
	Core->SetRelativeScale3D(FVector(0.32f));
	Inner = Visual(TEXT("Inner"), Spinner);
	Inner->SetRelativeRotation(FRotator(0.f, 45.f, 0.f));
	Inner->SetRelativeScale3D(FVector(0.18f, 0.18f, 0.42f));
	Halo = Visual(TEXT("Halo"), Root);
	Halo->SetRelativeLocation(FVector(0.f, 0.f, 2.f));
	Halo->SetRelativeScale3D(FVector(0.9f, 0.9f, 0.02f));
	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Spinner);
	Glow->SetCastShadows(false);
	Glow->SetAttenuationRadius(420.f);
	Glow->SetIntensity(3500.f);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(26.f);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADHArenaPowerUp::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHArenaPowerUp, Kind);
}

ADHArenaPowerUp* ADHArenaPowerUp::Spawn(UWorld* World, EDHPowerUp InKind, const FVector& Feet)
{
	const FTransform Xform(Feet);
	ADHArenaPowerUp* U = World ? World->SpawnActorDeferred<ADHArenaPowerUp>(ADHArenaPowerUp::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
	if (!U)
	{
		return nullptr;
	}
	U->Kind = InKind;
	U->FinishSpawning(Xform);
	return U;
}

FString ADHArenaPowerUp::PowerUpName(EDHPowerUp InKind)
{
	switch (InKind)
	{
	case EDHPowerUp::AmmoCache:   return TEXT("AMMO CACHE");
	case EDHPowerUp::Killshot:    return TEXT("KILLSHOT");
	case EDHPowerUp::DoubleScore: return TEXT("DOUBLE SCORE");
	case EDHPowerUp::Shockwave:   return TEXT("SHOCKWAVE");
	case EDHPowerUp::BoardUp:     return TEXT("BOARD UP");
	default:                      return FString();
	}
}

FLinearColor ADHArenaPowerUp::PowerUpColor(EDHPowerUp InKind)
{
	switch (InKind)
	{
	case EDHPowerUp::AmmoCache:   return FLinearColor(0.3f, 1.f, 0.35f);
	case EDHPowerUp::Killshot:    return FLinearColor(1.f, 0.22f, 0.15f);
	case EDHPowerUp::DoubleScore: return FLinearColor(1.f, 0.8f, 0.2f);
	case EDHPowerUp::Shockwave:   return FLinearColor(0.45f, 0.7f, 1.f);
	case EDHPowerUp::BoardUp:     return FLinearColor(0.9f, 0.58f, 0.25f);
	default:                      return FLinearColor::White;
	}
}

void ADHArenaPowerUp::BeginPlay()
{
	Super::BeginPlay();
	Born = GetWorld()->GetTimeSeconds();
	ApplyLook();
}

void ADHArenaPowerUp::OnRep_Kind()
{
	ApplyLook();
}

void ADHArenaPowerUp::ApplyLook()
{
	const FLinearColor Color = PowerUpColor(Kind);
	Core->SetStaticMesh(DHAssets::Mesh(EDHShape::Cube));
	Inner->SetStaticMesh(DHAssets::Mesh(EDHShape::Cube));
	Halo->SetStaticMesh(DHAssets::Mesh(EDHShape::Cylinder));
	DHAssets::Tint(Core, Color);
	DHAssets::Tint(Inner, FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.5f));
	DHAssets::Tint(Halo, Color * 0.7f);
	Glow->SetLightColor(Color);
	Label->SetText(FText::FromString(PowerUpName(Kind)));
	Label->SetTextRenderColor(Color.ToFColor(true));
}

void ADHArenaPowerUp::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Age = GetWorld()->GetTimeSeconds() - Born;
	if (GetNetMode() != NM_DedicatedServer)
	{
		// it bobs and turns; in its last seconds it blinks; the name faces the camera
		Spinner->SetRelativeLocationAndRotation(FVector(0.f, 0.f, 75.f + 12.f * FMath::Sin(Age * 2.5f)), FRotator(0.f, Age * 120.f, 0.f));
		const bool bShow = Age < Lifetime - 6.f || FMath::Fmod(Age, 0.4f) < 0.25f;
		Spinner->SetVisibility(bShow, true);
		Halo->SetVisibility(bShow);
		Label->SetVisibility(bShow);
		const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
		if (Viewer && Viewer->PlayerCameraManager)
		{
			const FVector ToCamera = Viewer->PlayerCameraManager->GetCameraLocation() - Label->GetComponentLocation();
			Label->SetWorldRotation(FRotator(0.f, ToCamera.Rotation().Yaw, 0.f));
		}
	}
	if (!HasAuthority() || bTaken)
	{
		return;
	}
	if (Age > Lifetime)
	{
		Destroy();
		return;
	}
	// a survivor walks into it
	const FVector Here = GetActorLocation();
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		const FVector At = It->GetActorLocation();
		if (!It->bDead && FVector::Dist2D(At, Here) < 110.f && FMath::Abs(At.Z - Here.Z) < 250.f)
		{
			bTaken = true;
			MulticastTaken();
			SetActorHiddenInGame(true);
			SetLifeSpan(0.5f);   // the sound goes out to everyone first
			if (ADHGameMode* GM = GetWorld()->GetAuthGameMode<ADHGameMode>())
			{
				GM->ArenaPowerUpTaken(Kind, *It);
			}
			return;
		}
	}
}

void ADHArenaPowerUp::MulticastTaken_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UDHAssetSettings* Art = UDHAssetSettings::Get();
	USoundBase* Sound = DHAssets::Load(Art->PickupSound);
	DHAssets::PlaySound3D(this, Sound ? Sound : DHAssets::Load(Art->EquipSound), GetActorLocation() + FVector(0.f, 0.f, 80.f), 3000.f, 1.f, 0.8f);
}
