#include "DHLootContainer.h"
#include "DHStats.h"

#include "DHCharacter.h"
#include "DHInventoryComponent.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHTrader.h"
#include "DHAssetSettings.h"
#include "Engine/StaticMesh.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

ADHLootContainer::ADHLootContainer()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SetNetCullDistanceSquared(FMath::Square(15000.f));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	Mesh->SetMobility(EComponentMobility::Movable);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Mesh);
	Visual->SetUsingAbsoluteLocation(true);
	Visual->SetUsingAbsoluteRotation(true);
	Visual->SetUsingAbsoluteScale(true);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADHLootContainer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHLootContainer, Kind);
	DOREPLIFETIME(ADHLootContainer, bEmpty);
	DOREPLIFETIME(ADHLootContainer, Look);
}

void ADHLootContainer::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && Kind != EDHContainer::Bag && Contents.Num() == 0)
	{
		Refill();
	}
	ApplyVisuals();
}

void ADHLootContainer::OnRep_State()
{
	ApplyVisuals();
}

void ADHLootContainer::ApplyVisuals()
{
	FVector Scale(1.f);
	FLinearColor Color(0.4f, 0.28f, 0.15f);
	EDHShape Shape = EDHShape::Cube;
	switch (Kind)
	{
	case EDHContainer::Crate:    Scale = FVector(0.9f, 0.7f, 0.6f);  Color = FLinearColor(0.45f, 0.30f, 0.15f); break;
	case EDHContainer::Dumpster: Scale = FVector(1.8f, 1.1f, 1.2f);  Color = FLinearColor(0.10f, 0.30f, 0.15f); break;
	case EDHContainer::CarTrunk: Scale = FVector(0.6f, 1.5f, 0.5f);  Color = FLinearColor(0.20f, 0.20f, 0.22f); break;
	case EDHContainer::Medical:  Scale = FVector(0.8f, 0.5f, 0.5f);  Color = FLinearColor(0.85f, 0.85f, 0.85f); break;
	case EDHContainer::Military: Scale = FVector(1.4f, 0.6f, 0.55f); Color = FLinearColor(0.22f, 0.27f, 0.12f); break;
	case EDHContainer::Bag:      Scale = FVector(0.6f, 0.6f, 0.35f); Color = FLinearColor(0.15f, 0.12f, 0.08f); Shape = EDHShape::Sphere; break;
	case EDHContainer::Airdrop:  Scale = FVector(1.3f, 1.3f, 1.1f);  Color = FLinearColor(0.15f, 0.25f, 0.45f); break;
	// these stand against walls, their long side along Y
	case EDHContainer::Shelf:    Scale = FVector(0.5f, 1.4f, 1.6f);  Color = FLinearColor(0.42f, 0.42f, 0.40f); break;
	case EDHContainer::Locker:   Scale = FVector(0.5f, 0.6f, 1.8f);  Color = FLinearColor(0.20f, 0.26f, 0.36f); break;
	case EDHContainer::GunRack:  Scale = FVector(0.4f, 1.2f, 1.3f);  Color = FLinearColor(0.12f, 0.11f, 0.10f); break;
	case EDHContainer::Stash:    Scale = FVector(0.8f, 0.6f, 0.5f);  Color = FLinearColor(0.25f, 0.22f, 0.15f); break;
	case EDHContainer::AmmoCache:Scale = FVector(0.8f, 0.5f, 0.45f); Color = FLinearColor(0.20f, 0.24f, 0.12f); break;
	}
	if (Kind == EDHContainer::Medical && !bEmpty)
	{
		Color = FLinearColor(0.9f, 0.9f, 0.9f);
	}
	if (bEmpty)
	{
		Color *= 0.35f; // searched containers look dull
		Color.A = 1.f;
	}
	Mesh->SetWorldScale3D(Scale);
	DHAssets::Setup(Mesh, Shape, Color);

	// one of the kind's models (by the look rolled at spawn), else its single model
	UStaticMesh* Model = nullptr;
	bool bOpenLook = false;
	FVector2D Footprint(Scale.X * 100.f, Scale.Y * 100.f);
	TArray<const FDHContainerModel*, TInlineAllocator<8>> Options;
	for (const FDHContainerModel& Option : UDHAssetSettings::Get()->ContainerModels)
	{
		if (Option.Kind == Kind && !Option.Mesh.IsNull())
		{
			Options.Add(&Option);
		}
	}
	if (Options.Num() > 0)
	{
		const FDHContainerModel& Pick = *Options[Look % Options.Num()];
		bOpenLook = bEmpty && !Pick.Empty.IsNull();
		Model = DHAssets::Load(bOpenLook ? Pick.Empty : Pick.Mesh);
		if (!Pick.Footprint.IsNearlyZero())
		{
			Footprint = Pick.Footprint;
			Scale = FVector(Footprint.X / 100.f, Footprint.Y / 100.f, Scale.Z);
			Mesh->SetWorldScale3D(Scale);
		}
	}
	else
	{
		const TSoftObjectPtr<UStaticMesh>* Custom = UDHAssetSettings::Get()->ContainerMeshes.Find(Kind);
		if (!Custom && Kind == EDHContainer::Airdrop)
		{
			Custom = UDHAssetSettings::Get()->ContainerMeshes.Find(EDHContainer::Crate); // a big crate
		}
		Model = Custom ? DHAssets::Load(*Custom) : nullptr;
	}
	Mesh->SetHiddenInGame(Model != nullptr);
	Visual->SetStaticMesh(Model);
	Visual->SetVisibility(Model != nullptr);
	if (Model)
	{
		const float Height = Scale.Z * 100.f;
		const FTransform Base(GetActorRotation(), GetActorLocation() - FVector(0.f, 0.f, Height * 0.5f));
		Visual->SetWorldTransform(DHAssets::FitMesh(Model, FVector(Footprint.X, Footprint.Y, 100000.f), true) * Base);
		// searched containers sink slightly so you can tell them apart (unless they have an open look)
		if (bEmpty && !bOpenLook)
		{
			Visual->AddWorldOffset(FVector(0.f, 0.f, -Height * 0.3f));
		}
	}
}

void ADHLootContainer::Roll(EDHItem Item, float Chance, int32 Min, int32 Max)
{
	if (FMath::FRand() < Chance)
	{
		Contents.Add(FDHItemStack(Item, FMath::RandRange(Min, Max)));
	}
}

void ADHLootContainer::RollSeeds(float Chance)
{
	static const EDHItem Seeds[] = { EDHItem::SeedCorn, EDHItem::SeedTomato, EDHItem::SeedPotato, EDHItem::SeedBerry };
	Roll(Seeds[FMath::RandRange(0, UE_ARRAY_COUNT(Seeds) - 1)], Chance, 1, 3);
}

void ADHLootContainer::Refill()
{
	Contents.Reset();
	switch (Kind)
	{
	case EDHContainer::Crate:
		Roll(EDHItem::Food, 0.45f, 1, 2);
		Roll(EDHItem::Water, 0.45f, 1, 2);
		Roll(EDHItem::Bandage, 0.25f, 1, 2);
		Roll(EDHItem::Wood, 0.55f, 2, 4);
		Roll(EDHItem::Scrap, 0.40f, 1, 3);
		Roll(EDHItem::AmmoPistol, 0.45f, 10, 20);
		Roll(EDHItem::AmmoSMG, 0.25f, 20, 40);
		Roll(EDHItem::AmmoShotgun, 0.15f, 4, 10);
		Roll(EDHItem::AmmoRifle, 0.12f, 15, 30);
		Roll(EDHItem::WeaponPistol, 0.05f, 1, 1);
		Roll(EDHItem::WeaponSMG, 0.04f, 1, 1);
		Roll(EDHItem::WeaponMac, 0.04f, 1, 1);
		Roll(EDHItem::WeaponM45, 0.03f, 1, 1);
		Roll(EDHItem::Cash, 0.25f, 15, 40);
		Roll(EDHItem::Cloth, 0.30f, 1, 3);
		Roll(EDHItem::Electronics, 0.12f, 1, 1);
		RollSeeds(0.22f);
		Roll(EDHItem::Knife, 0.04f, 1, 1);
		Roll(EDHItem::Molotov, 0.06f, 1, 1);
		break;
	case EDHContainer::Dumpster:
		Roll(EDHItem::Scrap, 0.75f, 2, 4);
		Roll(EDHItem::Wood, 0.65f, 2, 5);
		Roll(EDHItem::Food, 0.20f, 1, 1);
		Roll(EDHItem::Water, 0.15f, 1, 1);
		Roll(EDHItem::AmmoShotgun, 0.2f, 4, 8);
		Roll(EDHItem::AmmoPistol, 0.15f, 6, 12);
		Roll(EDHItem::Electronics, 0.30f, 1, 2);
		Roll(EDHItem::Cloth, 0.35f, 1, 3);
		Roll(EDHItem::RawMeat, 0.10f, 1, 1);
		Roll(EDHItem::Pickaxe, 0.03f, 1, 1);
		Roll(EDHItem::Sledgehammer, 0.02f, 1, 1);
		break;
	case EDHContainer::CarTrunk:
		Roll(EDHItem::Scrap, 0.55f, 1, 3);
		Roll(EDHItem::Water, 0.30f, 1, 2);
		Roll(EDHItem::Bandage, 0.20f, 1, 1);
		Roll(EDHItem::AmmoShotgun, 0.35f, 4, 10);
		Roll(EDHItem::AmmoSMG, 0.25f, 20, 40);
		Roll(EDHItem::AmmoRifle, 0.2f, 20, 40);
		Roll(EDHItem::AmmoPistol, 0.2f, 8, 16);
		Roll(EDHItem::WeaponShotgun, 0.07f, 1, 1);
		Roll(EDHItem::WeaponSMG, 0.05f, 1, 1);
		Roll(EDHItem::WeaponP90, 0.03f, 1, 1);
		Roll(EDHItem::WeaponM45, 0.03f, 1, 1);
		Roll(EDHItem::WeaponSlug, 0.02f, 1, 1);
		Roll(EDHItem::WeaponM1982, 0.03f, 1, 1);
		Roll(EDHItem::Grenade, 0.08f, 1, 1);
		Roll(EDHItem::Cash, 0.3f, 20, 50);
		Roll(EDHItem::Fuel, 0.40f, 1, 2);
		Roll(EDHItem::Electronics, 0.25f, 1, 2);
		Roll(EDHItem::FireAxe, 0.05f, 1, 1);
		Roll(EDHItem::Molotov, 0.10f, 1, 2);
		break;
	case EDHContainer::Medical:
		Roll(EDHItem::Bandage, 0.75f, 1, 3);
		Roll(EDHItem::Medkit, 0.45f, 1, 1);
		Roll(EDHItem::Antibiotics, 0.40f, 1, 2);
		Roll(EDHItem::Water, 0.30f, 1, 1);
		Roll(EDHItem::Cloth, 0.50f, 2, 4);
		break;
	case EDHContainer::Military:
		Roll(EDHItem::AmmoRifle, 0.9f, 40, 80);
		Roll(EDHItem::AmmoSniper, 0.45f, 8, 15);
		Roll(EDHItem::AmmoSMG, 0.3f, 30, 50);
		Roll(EDHItem::AmmoShotgun, 0.3f, 8, 16);
		Roll(EDHItem::WeaponRifle, 0.28f, 1, 1);
		Roll(EDHItem::WeaponSniper, 0.10f, 1, 1);
		Roll(EDHItem::WeaponSMG, 0.12f, 1, 1);
		Roll(EDHItem::WeaponAK, 0.10f, 1, 1);
		Roll(EDHItem::WeaponAutoShotgun, 0.06f, 1, 1);
		Roll(EDHItem::WeaponLMG, 0.04f, 1, 1);
		Roll(EDHItem::WeaponDMR, 0.06f, 1, 1);
		Roll(EDHItem::WeaponGL, 0.04f, 1, 1);
		Roll(EDHItem::WeaponSlug, 0.04f, 1, 1);
		Roll(EDHItem::WeaponM4A4, 0.08f, 1, 1);
		Roll(EDHItem::Ammo40mm, 0.3f, 1, 3);
		Roll(EDHItem::Grenade, 0.40f, 1, 2);
		Roll(EDHItem::Flashbang, 0.30f, 1, 2);
		Roll(EDHItem::SmokeGrenade, 0.30f, 1, 2);
		Roll(EDHItem::Knife, 0.15f, 1, 1);
		Roll(EDHItem::Claymore, 0.15f, 1, 1);
		Roll(EDHItem::Medkit, 0.30f, 1, 1);
		Roll(EDHItem::Scrap, 0.55f, 3, 6);
		Roll(EDHItem::Electronics, 0.45f, 1, 3);
		Roll(EDHItem::Fuel, 0.30f, 1, 2);
		break;
	case EDHContainer::Shelf:
		Roll(EDHItem::Food, 0.80f, 1, 3);
		Roll(EDHItem::Water, 0.75f, 1, 3);
		Roll(EDHItem::Bandage, 0.15f, 1, 2);
		Roll(EDHItem::Antibiotics, 0.05f, 1, 1);
		Roll(EDHItem::Cash, 0.20f, 10, 30);
		RollSeeds(0.35f);
		Roll(EDHItem::RawMeat, 0.20f, 1, 2);
		break;
	case EDHContainer::Locker:
		Roll(EDHItem::AmmoPistol, 0.70f, 12, 24);
		Roll(EDHItem::AmmoShotgun, 0.50f, 6, 12);
		Roll(EDHItem::AmmoSMG, 0.20f, 20, 40);
		Roll(EDHItem::WeaponPistol, 0.25f, 1, 1);
		Roll(EDHItem::WeaponShotgun, 0.15f, 1, 1);
		Roll(EDHItem::WeaponM45, 0.10f, 1, 1);
		Roll(EDHItem::WeaponSMG, 0.08f, 1, 1);
		Roll(EDHItem::Bandage, 0.35f, 1, 2);
		Roll(EDHItem::Medkit, 0.15f, 1, 1);
		Roll(EDHItem::Grenade, 0.06f, 1, 1);
		Roll(EDHItem::Flashbang, 0.12f, 1, 1);
		Roll(EDHItem::SmokeGrenade, 0.10f, 1, 1);
		Roll(EDHItem::Cash, 0.30f, 20, 60);
		break;
	case EDHContainer::GunRack:
	{
		// always at least one gun, with ammo for it
		static const EDHItem Guns[] = { EDHItem::WeaponPistol, EDHItem::WeaponPistol, EDHItem::WeaponShotgun, EDHItem::WeaponShotgun, EDHItem::WeaponM45, EDHItem::WeaponMac,
			EDHItem::WeaponSMG, EDHItem::WeaponRifle, EDHItem::WeaponSlug, EDHItem::WeaponDMR, EDHItem::WeaponSniper, EDHItem::WeaponM1982, EDHItem::WeaponM4A4,
			EDHItem::WeaponCoachGun, EDHItem::WeaponHandCannon, EDHItem::WeaponBurst };
		const EDHItem Gun = Guns[FMath::RandRange(0, UE_ARRAY_COUNT(Guns) - 1)];
		const FDHWeaponDef& W = DHData::GetWeapon(DHData::WeaponFromItem(Gun));
		Contents.Add(FDHItemStack(Gun, 1));
		Contents.Add(FDHItemStack(W.AmmoItem, W.MagSize * 2));
		Roll(EDHItem::WeaponShotgun, 0.15f, 1, 1);
		Roll(EDHItem::WeaponPistol, 0.15f, 1, 1);
		Roll(EDHItem::AmmoPistol, 0.50f, 12, 30);
		Roll(EDHItem::AmmoShotgun, 0.45f, 8, 16);
		Roll(EDHItem::AmmoRifle, 0.35f, 20, 40);
		Roll(EDHItem::AmmoSMG, 0.30f, 20, 40);
		Roll(EDHItem::AmmoSniper, 0.12f, 5, 10);
		Roll(EDHItem::Scrap, 0.30f, 1, 3);
		break;
	}
	case EDHContainer::Bag:
		break;
	case EDHContainer::Stash:
		// someone hid their supplies: a bit of everything
		Roll(EDHItem::Food, 0.60f, 1, 3);
		Roll(EDHItem::Water, 0.60f, 1, 3);
		Roll(EDHItem::Bandage, 0.45f, 1, 2);
		Roll(EDHItem::Medkit, 0.15f, 1, 1);
		Roll(EDHItem::Antibiotics, 0.15f, 1, 1);
		Roll(EDHItem::AmmoPistol, 0.40f, 12, 24);
		Roll(EDHItem::AmmoShotgun, 0.30f, 6, 12);
		Roll(EDHItem::AmmoRifle, 0.20f, 20, 40);
		Roll(EDHItem::Cash, 0.45f, 30, 90);
		Roll(EDHItem::Molotov, 0.20f, 1, 2);
		Roll(EDHItem::Fuel, 0.25f, 1, 1);
		Roll(EDHItem::Cloth, 0.40f, 1, 3);
		Roll(EDHItem::Scrap, 0.40f, 2, 4);
		RollSeeds(0.30f);
		Roll(EDHItem::WeaponPistol, 0.08f, 1, 1);
		Roll(EDHItem::WeaponShotgun, 0.05f, 1, 1);
		Roll(EDHItem::WeaponM1982, 0.03f, 1, 1);
		Roll(EDHItem::WeaponCoachGun, 0.03f, 1, 1);
		Roll(EDHItem::FireAxe, 0.05f, 1, 1);
		break;
	case EDHContainer::AmmoCache:
	{
		// two or three kinds of ammo in quantity, and something that goes bang
		static const EDHItem Ammo[] = { EDHItem::AmmoRifle, EDHItem::AmmoSMG, EDHItem::AmmoShotgun, EDHItem::AmmoPistol, EDHItem::AmmoSniper };
		const int32 Kinds = FMath::RandRange(2, 3);
		for (int32 k = 0; k < Kinds; ++k)
		{
			const EDHItem A = Ammo[FMath::RandRange(0, UE_ARRAY_COUNT(Ammo) - 1)];
			Contents.Add(FDHItemStack(A, A == EDHItem::AmmoSniper ? FMath::RandRange(8, 15) : (A == EDHItem::AmmoShotgun ? FMath::RandRange(10, 20) : FMath::RandRange(30, 70))));
		}
		Roll(EDHItem::Grenade, 0.55f, 1, 3);
		Roll(EDHItem::Flashbang, 0.25f, 1, 2);
		Roll(EDHItem::SmokeGrenade, 0.25f, 1, 2);
		Roll(EDHItem::Claymore, 0.15f, 1, 1);
		Roll(EDHItem::Ammo40mm, 0.15f, 1, 3);
		break;
	}
	case EDHContainer::Airdrop:
	{
		// one rare weapon with ammo, explosives, armor and cash
		static const EDHItem Rare[] = { EDHItem::WeaponAK, EDHItem::WeaponVal, EDHItem::WeaponP90, EDHItem::WeaponAutoShotgun, EDHItem::WeaponSniper, EDHItem::WeaponRifle, EDHItem::WeaponLMG,
			EDHItem::WeaponGL, EDHItem::WeaponDMR, EDHItem::WeaponSlug, EDHItem::WeaponM4A4, EDHItem::WeaponBurst, EDHItem::WeaponShredder, EDHItem::WeaponArc };
		const EDHItem Gun = Rare[FMath::RandRange(0, UE_ARRAY_COUNT(Rare) - 1)];
		const FDHWeaponDef& W = DHData::GetWeapon(DHData::WeaponFromItem(Gun));
		Contents.Add(FDHItemStack(Gun, 1));
		Contents.Add(FDHItemStack(W.AmmoItem, W.MagSize * 4));
		// and a second kind of ammo
		static const EDHItem Ammo[] = { EDHItem::AmmoRifle, EDHItem::AmmoSMG, EDHItem::AmmoShotgun, EDHItem::AmmoPistol, EDHItem::AmmoSniper };
		const EDHItem Extra = Ammo[FMath::RandRange(0, UE_ARRAY_COUNT(Ammo) - 1)];
		if (Extra != W.AmmoItem)
		{
			Contents.Add(FDHItemStack(Extra, Extra == EDHItem::AmmoSniper ? 15 : (Extra == EDHItem::AmmoShotgun ? 16 : 60)));
		}
		if (Gun == EDHItem::WeaponGL)
		{
			Contents.Add(FDHItemStack(EDHItem::Ammo40mm, 4));
		}
		Contents.Add(FDHItemStack(EDHItem::Grenade, FMath::RandRange(2, 3)));
		Contents.Add(FDHItemStack(EDHItem::Claymore, FMath::RandRange(1, 2)));
		Contents.Add(FDHItemStack(FMath::RandBool() ? EDHItem::Flashbang : EDHItem::SmokeGrenade, 2));
		Contents.Add(FDHItemStack(EDHItem::Molotov, 2));
		Contents.Add(FDHItemStack(EDHItem::Medkit, 1));
		Contents.Add(FDHItemStack(EDHItem::Scrap, FMath::RandRange(5, 9)));
		Contents.Add(FDHItemStack(EDHItem::Cash, FMath::RandRange(5, 9) * 50));
		break;
	}
	}
	// never completely empty, there is always some junk to build with
	if (Contents.Num() == 0 && Kind != EDHContainer::Bag)
	{
		Contents.Add(FDHItemStack(FMath::RandBool() ? EDHItem::Scrap : EDHItem::Wood, 1));
	}
	bEmpty = false;
	ApplyVisuals();
}

void ADHLootContainer::LootBy(ADHCharacter* Looter)
{
	if (!HasAuthority() || !Looter || bEmpty)
	{
		return;
	}
	if (const ADHAirdrop* Drop = Cast<ADHAirdrop>(this))
	{
		if (!Drop->bLanded)
		{
			return;
		}
	}
	TArray<FString> Parts;
	for (const FDHItemStack& Stack : Contents)
	{
		const EDHWeaponId WeaponId = DHData::WeaponFromItem(Stack.Item);
		if (Stack.Item == EDHItem::Cash)
		{
			if (ADHPlayerState* PS = Looter->GetPlayerState<ADHPlayerState>())
			{
				PS->AddCash(Stack.Count);
			}
			Parts.Add(FString::Printf(TEXT("$%d"), Stack.Count));
			continue;
		}
		if (WeaponId != EDHWeaponId::None)
		{
			for (int32 i = 0; i < Stack.Count; ++i)
			{
				Looter->ReceiveWeapon(WeaponId);
			}
		}
		else
		{
			Looter->Inventory->Add(Stack.Item, Stack.Count);
		}
		Parts.Add(Stack.Count > 1 ? FString::Printf(TEXT("%dx %s"), Stack.Count, *DHData::ItemName(Stack.Item)) : DHData::ItemName(Stack.Item));
	}
	Contents.Reset();
	bEmpty = true;
	ApplyVisuals();
	if (ADHPlayerState* LooterPS = Looter->GetPlayerState<ADHPlayerState>())
	{
		LooterPS->ProgressContract(EDHContractKind::LootContainers);
	}
	if (ADHPlayerController* StatPC = Cast<ADHPlayerController>(Looter->GetController()))
	{
		StatPC->ClientStat(DHStat::Looted, 1);
	}

	if (ADHPlayerController* PC = Cast<ADHPlayerController>(Looter->GetController()))
	{
		PC->ClientNotify(Parts.Num() ? TEXT("Found: ") + FString::Join(Parts, TEXT(", ")) : TEXT("Nothing useful"), FLinearColor(1.f, 0.9f, 0.5f));
	}
	if (Kind == EDHContainer::Bag)
	{
		Destroy();
	}
}

FString ADHLootContainer::GetLabel() const
{
	switch (Kind)
	{
	case EDHContainer::Crate:    return TEXT("Crate");
	case EDHContainer::Dumpster: return TEXT("Dumpster");
	case EDHContainer::CarTrunk: return TEXT("Car Trunk");
	case EDHContainer::Medical:  return TEXT("Medical Box");
	case EDHContainer::Military: return TEXT("Military Crate");
	case EDHContainer::Bag:      return TEXT("Backpack");
	case EDHContainer::Airdrop:  return TEXT("Supply Drop");
	case EDHContainer::Shelf:    return TEXT("Shelf");
	case EDHContainer::Locker:   return TEXT("Police Locker");
	case EDHContainer::GunRack:  return TEXT("Gun Rack");
	case EDHContainer::Stash:    return TEXT("Stash");
	case EDHContainer::AmmoCache:return TEXT("Ammo Cache");
	default:                     return TEXT("Container");
	}
}

float ADHLootContainer::HalfHeight(EDHContainer Kind)
{
	switch (Kind)
	{
	case EDHContainer::Dumpster: return 60.f;
	case EDHContainer::CarTrunk:
	case EDHContainer::Medical:  return 25.f;
	case EDHContainer::Military: return 27.5f;
	case EDHContainer::Shelf:    return 80.f;
	case EDHContainer::Locker:   return 90.f;
	case EDHContainer::GunRack:  return 65.f;
	case EDHContainer::Stash:    return 25.f;
	case EDHContainer::AmmoCache:return 22.5f;
	default:                     return 30.f;
	}
}

TArray<FDHItemStack> ADHLootContainer::TakeAll()
{
	TArray<FDHItemStack> Taken;
	if (!HasAuthority() || bEmpty)
	{
		return Taken;
	}
	Taken = MoveTemp(Contents);
	Contents.Reset();
	bEmpty = true;
	ApplyVisuals();
	return Taken;
}

void ADHLootContainer::Stock(const TArray<FDHItemStack>& Items)
{
	if (!HasAuthority() || Items.Num() == 0)
	{
		return;
	}
	Contents.Append(Items);
	bEmpty = false;
	ApplyVisuals();
}

ADHLootContainer* ADHLootContainer::SpawnContainer(UWorld* World, EDHContainer InKind, const FTransform& Xform, int32 InLook)
{
	if (!World)
	{
		return nullptr;
	}
	ADHLootContainer* C = World->SpawnActorDeferred<ADHLootContainer>(ADHLootContainer::StaticClass(), Xform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (C)
	{
		C->Kind = InKind;
		C->Look = InLook >= 0 ? (uint8)InLook : (uint8)FMath::RandRange(0, 255);
		C->FinishSpawning(Xform);
	}
	return C;
}

ADHLootContainer* ADHLootContainer::SpawnBag(UWorld* World, const FVector& Location, const TArray<FDHItemStack>& Items)
{
	ADHLootContainer* Bag = SpawnContainer(World, EDHContainer::Bag, FTransform(Location + FVector(0.f, 0.f, 20.f)));
	if (Bag)
	{
		Bag->Contents = Items;
		Bag->SetLifeSpan(900.f);
	}
	return Bag;
}
