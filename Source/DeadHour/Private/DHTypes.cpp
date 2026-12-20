#include "DHTypes.h"

#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace DHData
{
	static const FDHWeaponDef GWeapons[] =
	{
		//  Id                    Name           Ammo                  Dmg  Head  RPM   Auto   Mag Reload Pel  Hip   Ads   RecP  RecY  Range   Fov  AdsT   Noise  Color
		{ EDHWeaponId::None,    TEXT("Unarmed"), EDHItem::None,        0.f, 1.f,  1.f, false,  0, 0.f,   0, 0.f,  0.f,  0.f,  0.f,  0.f,    90.f, 0.2f,  0.f,   FLinearColor(0.2f, 0.2f, 0.2f) },
		{ EDHWeaponId::Rifle,   TEXT("M4 Carbine"), EDHItem::AmmoRifle, 28.f, 2.0f, 780.f, true, 30, 2.1f,  1, 3.0f, 0.20f, 0.55f, 0.30f, 25000.f, 62.f, 0.22f, 5000.f, FLinearColor(0.06f, 0.06f, 0.06f) },
		{ EDHWeaponId::SMG,     TEXT("MP7"),     EDHItem::AmmoSMG,    21.f, 1.6f, 900.f, true, 40, 1.8f,  1, 2.2f, 0.35f, 0.35f, 0.40f, 9000.f,  68.f, 0.16f, 3500.f, FLinearColor(0.12f, 0.14f, 0.10f) },
		{ EDHWeaponId::Shotgun, TEXT("M870"),    EDHItem::AmmoShotgun,15.f, 1.4f, 75.f, false,  6, 3.0f,  9, 5.0f, 3.5f, 2.4f, 0.60f, 3500.f,  75.f, 0.22f, 6000.f, FLinearColor(0.25f, 0.13f, 0.05f) },
		{ EDHWeaponId::Pistol,  TEXT("M1911"),   EDHItem::AmmoPistol, 34.f, 2.0f, 420.f, false, 8, 1.4f,  1, 1.8f, 0.30f, 1.10f, 0.35f, 6000.f,  75.f, 0.13f, 2500.f, FLinearColor(0.15f, 0.15f, 0.17f) },
		{ EDHWeaponId::Sniper,  TEXT("R700"),    EDHItem::AmmoSniper, 95.f, 2.5f, 48.f, false,  5, 2.8f,  1, 8.0f, 0.0f, 4.0f, 0.50f, 40000.f, 30.f, 0.32f, 8000.f, FLinearColor(0.20f, 0.22f, 0.12f), 1 },
		{ EDHWeaponId::AK,      TEXT("KA-5C"),   EDHItem::AmmoRifle,  33.f, 2.0f, 660.f, true, 30, 2.3f,  1, 3.2f, 0.22f, 0.75f, 0.40f, 26000.f, 60.f, 0.24f, 5200.f, FLinearColor(0.10f, 0.09f, 0.07f) },
		{ EDHWeaponId::Val,     TEXT("KA Val"),  EDHItem::AmmoRifle,  30.f, 2.2f, 840.f, true, 20, 2.0f,  1, 2.8f, 0.25f, 0.45f, 0.30f, 18000.f, 58.f, 0.22f, 1400.f, FLinearColor(0.08f, 0.08f, 0.09f) },
		{ EDHWeaponId::P90,     TEXT("SMG-90"),  EDHItem::AmmoSMG,    19.f, 1.6f, 950.f, true, 50, 2.4f,  1, 2.0f, 0.40f, 0.28f, 0.35f, 8000.f,  66.f, 0.17f, 3200.f, FLinearColor(0.14f, 0.15f, 0.12f) },
		{ EDHWeaponId::Mac,     TEXT("SMG-11"),  EDHItem::AmmoPistol, 17.f, 1.5f,1150.f, true, 32, 1.6f,  1, 2.6f, 0.60f, 0.32f, 0.55f, 6000.f,  72.f, 0.13f, 3000.f, FLinearColor(0.12f, 0.12f, 0.13f) },
		{ EDHWeaponId::AutoShotgun, TEXT("Shot-12"), EDHItem::AmmoShotgun, 13.f, 1.3f, 240.f, false, 8, 2.8f, 8, 4.5f, 3.2f, 1.6f, 0.60f, 3200.f, 74.f, 0.24f, 6000.f, FLinearColor(0.10f, 0.10f, 0.10f) },
		{ EDHWeaponId::LMG,     TEXT("M249 LMG"), EDHItem::AmmoRifle, 27.f, 1.8f, 750.f, true, 100, 4.4f, 1, 4.2f, 0.32f, 0.50f, 0.45f, 25000.f, 64.f, 0.36f, 6500.f, FLinearColor(0.09f, 0.09f, 0.08f) },
		//  Id                    Name           Ammo                  Dmg  Head  RPM   Auto   Mag Reload Pel  Hip   Ads   RecP  RecY  Range   Fov  AdsT   Noise  Color                            Pen
		{ EDHWeaponId::GL,      TEXT("KA-5C GL"), EDHItem::AmmoRifle, 33.f, 2.0f, 660.f, true, 30, 2.4f,  1, 3.4f, 0.24f, 0.75f, 0.40f, 26000.f, 60.f, 0.27f, 5200.f, FLinearColor(0.10f, 0.09f, 0.07f) },
		{ EDHWeaponId::M45,     TEXT("M45A1"),   EDHItem::AmmoPistol, 44.f, 2.6f, 380.f, false, 7, 1.5f,  1, 1.6f, 0.22f, 1.40f, 0.30f, 7000.f,  72.f, 0.12f, 2600.f, FLinearColor(0.18f, 0.17f, 0.15f) },
		{ EDHWeaponId::DMR,     TEXT("Mk11 DMR"), EDHItem::AmmoSniper, 58.f, 2.3f, 300.f, false, 15, 2.5f, 1, 3.6f, 0.06f, 1.80f, 0.35f, 35000.f, 50.f, 0.26f, 6500.f, FLinearColor(0.16f, 0.17f, 0.12f), 1 },
		{ EDHWeaponId::Slug,    TEXT("Shot-12 Slug"), EDHItem::AmmoShotgun, 105.f, 1.8f, 190.f, false, 8, 2.8f, 1, 2.6f, 0.30f, 3.00f, 0.70f, 12000.f, 68.f, 0.22f, 6000.f, FLinearColor(0.12f, 0.11f, 0.10f), 3 },
		{ EDHWeaponId::M4A4,    TEXT("M4A4"),    EDHItem::AmmoRifle,  31.f, 2.1f, 800.f, true, 30, 2.0f,  1, 2.8f, 0.15f, 0.48f, 0.26f, 27000.f, 60.f, 0.21f, 5000.f, FLinearColor(0.11f, 0.10f, 0.08f) },
		{ EDHWeaponId::M1982,   TEXT("M1982"),   EDHItem::AmmoShotgun,17.f, 1.5f, 70.f, false,  7, 3.2f,  8, 4.2f, 2.6f, 2.6f, 0.60f, 4200.f,  74.f, 0.22f, 6000.f, FLinearColor(0.20f, 0.14f, 0.08f) },
		{ EDHWeaponId::CoachGun, TEXT("Coach Gun"), EDHItem::AmmoShotgun, 19.f, 1.4f, 220.f, false, 2, 2.0f, 10, 5.5f, 4.0f, 3.2f, 0.80f, 3000.f, 76.f, 0.20f, 6500.f, FLinearColor(0.30f, 0.17f, 0.07f) },
		{ EDHWeaponId::HandCannon, TEXT("HC-50 Magnum"), EDHItem::AmmoPistol, 120.f, 2.5f, 160.f, false, 6, 2.2f, 1, 1.6f, 0.15f, 3.8f, 0.80f, 9000.f, 70.f, 0.16f, 4500.f, FLinearColor(0.25f, 0.22f, 0.18f), 2 },
		{ EDHWeaponId::Burst,   TEXT("BR-3 Burst"), EDHItem::AmmoRifle, 38.f, 2.2f, 900.f, false, 30, 2.2f, 1, 2.4f, 0.12f, 0.35f, 0.20f, 28000.f, 60.f, 0.22f, 5000.f, FLinearColor(0.20f, 0.20f, 0.22f), 1, 3 },
		{ EDHWeaponId::Shredder, TEXT("Shredder"), EDHItem::AmmoRifle, 24.f, 1.6f, 1400.f, true, 150, 5.5f, 1, 4.0f, 1.00f, 0.22f, 0.35f, 20000.f, 66.f, 0.45f, 7000.f, FLinearColor(0.12f, 0.12f, 0.12f) },
		{ EDHWeaponId::Arc,     TEXT("Arc Caster"), EDHItem::AmmoCell, 600.f, 1.0f, 100.f, false, 8, 3.0f, 1, 0.8f, 0.10f, 1.80f, 0.40f, 6000.f, 70.f, 0.20f, 4000.f, FLinearColor(0.30f, 0.60f, 1.00f) },
	};
	static_assert(UE_ARRAY_COUNT(GWeapons) == (int32)EDHWeaponId::MAX, "Weapon table out of sync");

	static const FDHBuildDef GBuilds[] =
	{
		// Name               Wood Scrap Health  Size                        Color                                   Blocks  Cost item          Elec Category                     Watts  Grid
		{ TEXT("Wood Wall"),      4, 0,   600.f, FVector(350.f, 30.f, 280.f),  FLinearColor(0.35f, 0.22f, 0.10f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Metal Wall"),     0, 6,  1500.f, FVector(350.f, 30.f, 280.f),  FLinearColor(0.35f, 0.37f, 0.40f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Spike Trap"),     3, 2,   400.f, FVector(300.f, 150.f, 40.f),  FLinearColor(0.30f, 0.10f, 0.08f), false, EDHItem::None,     0, EDHBuildCategory::Defense,     0.f, false },
		{ TEXT("Sandbags"),       1, 2,   900.f, FVector(300.f, 80.f, 110.f),  FLinearColor(0.55f, 0.48f, 0.30f), true,  EDHItem::None,     0, EDHBuildCategory::Defense,     0.f, false },
		{ TEXT("Claymore"),       0, 0,    60.f, FVector(30.f, 14.f, 28.f),    FLinearColor(0.20f, 0.24f, 0.14f), false, EDHItem::Claymore, 0, EDHBuildCategory::Defense,     0.f, false },
		{ TEXT("Sentry Turret"),  0, 0,   700.f, FVector(90.f, 90.f, 110.f),   FLinearColor(0.22f, 0.24f, 0.20f), true,  EDHItem::Turret,   0, EDHBuildCategory::Defense,     0.f, false },
		{ TEXT("Stone Wall"),     2, 4,  1100.f, FVector(350.f, 30.f, 280.f),  FLinearColor(0.45f, 0.45f, 0.43f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Door"),           5, 1,   500.f, FVector(350.f, 30.f, 280.f),  FLinearColor(0.40f, 0.26f, 0.12f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Window Wall"),    4, 1,   550.f, FVector(350.f, 30.f, 280.f),  FLinearColor(0.38f, 0.24f, 0.11f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Floor"),          4, 0,   500.f, FVector(350.f, 350.f, 26.f),  FLinearColor(0.36f, 0.23f, 0.11f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Stairs"),         6, 0,   500.f, FVector(350.f, 280.f, 280.f), FLinearColor(0.36f, 0.23f, 0.11f), true,  EDHItem::None,     0, EDHBuildCategory::Structure,   0.f, true },
		{ TEXT("Campfire"),       3, 0,   200.f, FVector(120.f, 110.f, 60.f),  FLinearColor(0.30f, 0.20f, 0.12f), true,  EDHItem::None,     0, EDHBuildCategory::Base,        0.f, false },
		{ TEXT("Storage Chest"),  6, 1,   400.f, FVector(88.f, 132.f, 92.f),   FLinearColor(0.40f, 0.28f, 0.14f), true,  EDHItem::None,     0, EDHBuildCategory::Base,        0.f, false },
		{ TEXT("Bed"),            5, 1,   300.f, FVector(113.f, 213.f, 107.f), FLinearColor(0.50f, 0.42f, 0.35f), true,  EDHItem::None,     0, EDHBuildCategory::Base,        0.f, false },
		{ TEXT("Rain Barrel"),    0, 3,   300.f, FVector(68.f, 68.f, 113.f),   FLinearColor(0.20f, 0.22f, 0.24f), true,  EDHItem::None,     0, EDHBuildCategory::Base,        0.f, false },
		{ TEXT("Workbench"),      6, 4,   800.f, FVector(200.f, 90.f, 100.f),  FLinearColor(0.35f, 0.25f, 0.15f), true,  EDHItem::None,     0, EDHBuildCategory::Base,        0.f, false },
		{ TEXT("Generator"),      0, 6,   400.f, FVector(70.f, 100.f, 65.f),   FLinearColor(0.55f, 0.15f, 0.10f), true,  EDHItem::None,     2, EDHBuildCategory::Power,     120.f, false },
		{ TEXT("Solar Panel"),    0, 3,   250.f, FVector(75.f, 135.f, 131.f),  FLinearColor(0.10f, 0.15f, 0.35f), true,  EDHItem::None,     3, EDHBuildCategory::Power,      60.f, false },
		{ TEXT("Wind Turbine"),   2, 5,   300.f, FVector(60.f, 60.f, 275.f),   FLinearColor(0.75f, 0.75f, 0.72f), true,  EDHItem::None,     2, EDHBuildCategory::Power,      45.f, false },
		{ TEXT("Battery"),        0, 4,   400.f, FVector(102.f, 100.f, 113.f), FLinearColor(0.25f, 0.30f, 0.25f), true,  EDHItem::None,     3, EDHBuildCategory::Power,       0.f, false },
		{ TEXT("Lamp Post"),      0, 1,   120.f, FVector(40.f, 40.f, 250.f),   FLinearColor(0.15f, 0.15f, 0.16f), false, EDHItem::None,     1, EDHBuildCategory::Power,     -10.f, false },
		{ TEXT("Flame Trap"),     0, 5,   350.f, FVector(50.f, 55.f, 80.f),    FLinearColor(0.50f, 0.20f, 0.08f), true,  EDHItem::None,     2, EDHBuildCategory::Defense,   -40.f, false },
		{ TEXT("Shock Fence"),    0, 6,  1200.f, FVector(350.f, 20.f, 200.f),  FLinearColor(0.30f, 0.32f, 0.36f), true,  EDHItem::None,     2, EDHBuildCategory::Defense,   -30.f, true },
		{ TEXT("Planter"),        3, 0,   200.f, FVector(110.f, 102.f, 55.f),  FLinearColor(0.35f, 0.25f, 0.15f), true,  EDHItem::None,     0, EDHBuildCategory::Farm,        0.f, false },
		{ TEXT("Big Planter"),    8, 0,   400.f, FVector(260.f, 260.f, 55.f),  FLinearColor(0.35f, 0.25f, 0.15f), true,  EDHItem::None,     0, EDHBuildCategory::Farm,        0.f, false },
		{ TEXT("Sprinkler"),      0, 2,   100.f, FVector(52.f, 52.f, 28.f),    FLinearColor(0.20f, 0.40f, 0.20f), false, EDHItem::None,     1, EDHBuildCategory::Farm,      -10.f, false },
	};
	static_assert(UE_ARRAY_COUNT(GBuilds) == (int32)EDHBuildPiece::MAX, "Build table out of sync");

	static const FDHCropDef GCrops[] =
	{
		// Name            Seed                 Grow   Food Water Seeds
		{ TEXT("-"),       EDHItem::None,        1.f,   0,  0,  0 },
		{ TEXT("Corn"),    EDHItem::SeedCorn,  480.f,   3,  0,  2 },
		{ TEXT("Tomatoes"),EDHItem::SeedTomato,360.f,   2,  1,  2 },
		{ TEXT("Potatoes"),EDHItem::SeedPotato,420.f,   3,  0,  2 },
		{ TEXT("Berries"), EDHItem::SeedBerry, 240.f,   1,  1,  2 },
	};
	static_assert(UE_ARRAY_COUNT(GCrops) == (int32)EDHCrop::MAX, "Crop table out of sync");

	static const FDHRecipeDef GRecipes[] =
	{
		// Name                    Out                    N   In                                                         Count       Bench
		{ TEXT("Bandage x2"),      EDHItem::Bandage,      2, { EDHItem::Cloth, EDHItem::None, EDHItem::None },          { 2, 0, 0 }, false },
		{ TEXT("Medkit"),          EDHItem::Medkit,       1, { EDHItem::Cloth, EDHItem::Bandage, EDHItem::Scrap },      { 2, 2, 1 }, true },
		{ TEXT(".45 Ammo x24"),    EDHItem::AmmoPistol,  24, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 2, 0, 0 }, true },
		{ TEXT("4.6mm Ammo x40"),  EDHItem::AmmoSMG,     40, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 3, 0, 0 }, true },
		{ TEXT("12ga Shells x10"), EDHItem::AmmoShotgun, 10, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 3, 0, 0 }, true },
		{ TEXT("5.56 Ammo x40"),   EDHItem::AmmoRifle,   40, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 4, 0, 0 }, true },
		{ TEXT(".308 Ammo x8"),    EDHItem::AmmoSniper,   8, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 4, 0, 0 }, true },
		{ TEXT("Frag Grenade"),    EDHItem::Grenade,      1, { EDHItem::Scrap, EDHItem::Fuel, EDHItem::None },          { 2, 1, 0 }, true },
		{ TEXT("Claymore"),        EDHItem::Claymore,     1, { EDHItem::Scrap, EDHItem::Electronics, EDHItem::None },   { 3, 1, 0 }, true },
		{ TEXT("Sentry Turret"),   EDHItem::Turret,       1, { EDHItem::Scrap, EDHItem::Electronics, EDHItem::None },   { 10, 4, 0 }, true },
		{ TEXT("Scrap x2"),        EDHItem::Scrap,        2, { EDHItem::Electronics, EDHItem::None, EDHItem::None },    { 1, 0, 0 }, false },
		{ TEXT("Molotov"),         EDHItem::Molotov,      1, { EDHItem::Cloth, EDHItem::Fuel, EDHItem::None },          { 1, 1, 0 }, false },
		{ TEXT("Smoke Grenade"),   EDHItem::SmokeGrenade, 1, { EDHItem::Scrap, EDHItem::Cloth, EDHItem::None },         { 2, 1, 0 }, true },
		{ TEXT("Flashbang"),       EDHItem::Flashbang,    1, { EDHItem::Scrap, EDHItem::Electronics, EDHItem::None },   { 2, 1, 0 }, true },
		{ TEXT("Knife"),           EDHItem::Knife,        1, { EDHItem::Scrap, EDHItem::None, EDHItem::None },          { 2, 0, 0 }, true },
		{ TEXT("Fire Axe"),        EDHItem::FireAxe,      1, { EDHItem::Wood, EDHItem::Scrap, EDHItem::None },          { 2, 3, 0 }, true },
		{ TEXT("Pickaxe"),         EDHItem::Pickaxe,      1, { EDHItem::Wood, EDHItem::Scrap, EDHItem::None },          { 2, 4, 0 }, true },
		{ TEXT("Sledgehammer"),    EDHItem::Sledgehammer, 1, { EDHItem::Wood, EDHItem::Scrap, EDHItem::None },          { 2, 5, 0 }, true },
	};

	static const FDHMeleeDef GMelee[] =
	{
		// Item                   Name              Damage Head  Range  Cooldown Cut   Stagger
		{ EDHItem::None,         TEXT("Rifle Butt"),   55.f, 2.0f, 170.f, 0.70f, 0.5f, 0.25f },
		{ EDHItem::Knife,        TEXT("Knife"),        75.f, 2.2f, 165.f, 0.45f, 1.2f, 0.20f },
		{ EDHItem::FireAxe,      TEXT("Fire Axe"),    135.f, 1.8f, 200.f, 0.85f, 2.2f, 0.45f },
		{ EDHItem::Pickaxe,      TEXT("Pickaxe"),     120.f, 2.4f, 195.f, 0.90f, 1.6f, 0.50f },
		{ EDHItem::Sledgehammer, TEXT("Sledgehammer"),170.f, 1.6f, 205.f, 1.10f, 0.8f, 1.00f },
	};

	const FDHMeleeDef& GetMelee(EDHItem Item)
	{
		for (const FDHMeleeDef& M : GMelee)
		{
			if (M.Item == Item)
			{
				return M;
			}
		}
		return GMelee[0];
	}

	bool IsMelee(EDHItem Item)
	{
		return Item != EDHItem::None && GetMelee(Item).Item == Item;
	}

	bool IsThrowable(EDHItem Item)
	{
		return Item == EDHItem::Grenade || Item == EDHItem::Molotov || Item == EDHItem::Flashbang || Item == EDHItem::SmokeGrenade;
	}

	const FDHCropDef& GetCrop(EDHCrop Crop)
	{
		return GCrops[FMath::Clamp((int32)Crop, 0, (int32)EDHCrop::MAX - 1)];
	}

	EDHCrop CropFromSeed(EDHItem Seed)
	{
		for (int32 i = 1; i < (int32)EDHCrop::MAX; ++i)
		{
			if (GCrops[i].Seed == Seed)
			{
				return (EDHCrop)i;
			}
		}
		return EDHCrop::None;
	}

	int32 NumRecipes()
	{
		return UE_ARRAY_COUNT(GRecipes);
	}

	const FDHRecipeDef& GetRecipe(int32 Index)
	{
		return GRecipes[FMath::Clamp(Index, 0, NumRecipes() - 1)];
	}

	FString BuildCategoryName(EDHBuildCategory Category)
	{
		switch (Category)
		{
		case EDHBuildCategory::Defense:   return TEXT("DEFENSE");
		case EDHBuildCategory::Structure: return TEXT("STRUCTURE");
		case EDHBuildCategory::Base:      return TEXT("BASE");
		case EDHBuildCategory::Power:     return TEXT("POWER");
		case EDHBuildCategory::Farm:      return TEXT("FARM");
		default:                          return TEXT("");
		}
	}

	const FDHWeaponDef& GetWeapon(EDHWeaponId Id)
	{
		const int32 Index = FMath::Clamp((int32)Id, 0, (int32)EDHWeaponId::MAX - 1);
		return GWeapons[Index];
	}

	const FDHBuildDef& GetBuild(EDHBuildPiece Piece)
	{
		const int32 Index = FMath::Clamp((int32)Piece, 0, (int32)EDHBuildPiece::MAX - 1);
		return GBuilds[Index];
	}

	static const FDHModDef GMods[] =
	{
		// Name                  Slot                      Scrap Wood  Effect
		{ TEXT("None"),          EDHModSlot::Optic,         0, 0, TEXT("") },
		{ TEXT("Red Dot"),       EDHModSlot::Optic,         3, 0, TEXT("Tighter ADS spread, slight zoom") },
		{ TEXT("Prism 2.5x"),    EDHModSlot::Optic,         5, 0, TEXT("2.5x zoom, accurate ADS, slower aim") },
		{ TEXT("Sniper Scope"),  EDHModSlot::Optic,         8, 0, TEXT("High zoom, pinpoint ADS, slow aim") },
		{ TEXT("Suppressor"),    EDHModSlot::Muzzle,        6, 0, TEXT("Zombies hear you from 1/3 the distance, -8% damage") },
		{ TEXT("Laser"),         EDHModSlot::Underbarrel,   4, 0, TEXT("40% tighter hip-fire spread") },
		{ TEXT("Extended Mag"),  EDHModSlot::Magazine,      4, 1, TEXT("+50% magazine, slower reload") },
	};
	static_assert(UE_ARRAY_COUNT(GMods) == (int32)EDHMod::MAX, "Mod table out of sync");

	// placeholder paint when no WeaponSkins are set in Dead Hour Assets
	static const FLinearColor GSkinColors[] =
	{
		FLinearColor(0.90f, 0.72f, 0.25f),  // 1 Gold
		FLinearColor(0.49f, 0.03f, 0.0f),   // 2 Rust Red
		FLinearColor(0.03f, 0.03f, 0.03f),  // 3 Blackout
	};
	// names match the FPS template's MI_Skin_01..03, the default WeaponSkins
	static const TCHAR* GSkinNames[] = { TEXT("Factory"), TEXT("Gold"), TEXT("Rust Red"), TEXT("Blackout") };

	static const FDHPerkDef GPerks[] =
	{
		// Name               Tag      Max  Effect (per level)
		{ TEXT("Juggernaut"),    TEXT("JUG"), 3, TEXT("+25 max health") },
		{ TEXT("Quick Hands"),   TEXT("QH"),  2, TEXT("Reload 20% faster") },
		{ TEXT("Deadeye"),       TEXT("DE"),  2, TEXT("+25% headshot damage") },
		{ TEXT("Hollow Points"), TEXT("HP"),  3, TEXT("+12% weapon damage") },
		{ TEXT("Steady Aim"),    TEXT("SA"),  2, TEXT("20% less recoil and spread") },
		{ TEXT("Marathon"),      TEXT("MAR"), 2, TEXT("Sprint 12% faster, stamina lasts longer") },
		{ TEXT("Vampire"),       TEXT("VAM"), 2, TEXT("Heal 4 HP per kill") },
		{ TEXT("Scavenger"),     TEXT("SCV"), 2, TEXT("Infected drop supplies 50% more often") },
		{ TEXT("Bounty Hunter"), TEXT("BTY"), 2, TEXT("+25% cash from kills") },
		{ TEXT("Demolition"),    TEXT("DEM"), 2, TEXT("+1 grenade every dawn, +30% explosion damage") },
		{ TEXT("Thick Skin"),    TEXT("TS"),  3, TEXT("Take 10% less damage") },
		{ TEXT("Second Wind"),   TEXT("2ND"), 1, TEXT("Once per night a deadly hit leaves you at 40 HP") },
		{ TEXT("Iron Fist"),     TEXT("FST"), 1, TEXT("Melee does 2.5x damage (1.5x with melee weapons), melee kills pay double") },
		{ TEXT("Engineer"),      TEXT("ENG"), 1, TEXT("Barricades and turrets get 60% more health, turrets hold 50% more ammo") },
	};
	static_assert(UE_ARRAY_COUNT(GPerks) == (int32)EDHPerk::MAX, "Perk table out of sync");

	static const FDHZombieDef GZombies[] =
	{
		// Name            HP     Dmg   SpdMin SpdMax Scale  Cash XP  Night  Skin                                Clothes
		{ TEXT("Shambler"),  100.f, 15.f, 170.f, 260.f, 1.00f, 10, 10,  1, FLinearColor(0.38f, 0.43f, 0.32f), FLinearColor(0.25f, 0.20f, 0.18f) },
		{ TEXT("Runner"),     75.f, 12.f, 470.f, 580.f, 0.92f, 12, 12,  1, FLinearColor(0.50f, 0.32f, 0.28f), FLinearColor(0.12f, 0.10f, 0.10f) },
		{ TEXT("Brute"),     450.f, 40.f, 300.f, 360.f, 1.35f, 40, 40,  1, FLinearColor(0.30f, 0.30f, 0.25f), FLinearColor(0.15f, 0.20f, 0.25f) },
		{ TEXT("Spitter"),    90.f, 14.f, 260.f, 320.f, 0.95f, 25, 20,  3, FLinearColor(0.55f, 0.75f, 0.10f), FLinearColor(0.20f, 0.30f, 0.05f) },
		{ TEXT("Bloater"),   220.f, 60.f, 150.f, 200.f, 1.25f, 25, 20,  2, FLinearColor(0.95f, 0.55f, 0.15f), FLinearColor(0.45f, 0.25f, 0.10f) },
		{ TEXT("Screamer"),  120.f, 10.f, 380.f, 420.f, 1.05f, 35, 25,  5, FLinearColor(0.92f, 0.92f, 0.88f), FLinearColor(0.70f, 0.70f, 0.70f) },
		{ TEXT("Armored"),   260.f, 22.f, 220.f, 280.f, 1.10f, 35, 30,  4, FLinearColor(0.06f, 0.08f, 0.14f), FLinearColor(0.05f, 0.05f, 0.07f) },
		{ TEXT("Behemoth"), 3500.f, 55.f, 300.f, 330.f, 2.30f,1000,600, 3, FLinearColor(0.45f, 0.05f, 0.04f), FLinearColor(0.15f, 0.02f, 0.02f) },
		{ TEXT("Leaper"),     70.f, 16.f, 430.f, 500.f, 0.90f, 20, 18,  2, FLinearColor(0.62f, 0.66f, 0.72f), FLinearColor(0.10f, 0.12f, 0.16f) },
		{ TEXT("Matriarch"),2800.f, 35.f, 250.f, 290.f, 2.00f,1000,600, 6, FLinearColor(0.42f, 0.18f, 0.55f), FLinearColor(0.12f, 0.04f, 0.16f) },
	};
	static_assert(UE_ARRAY_COUNT(GZombies) == (int32)EDHZombieType::MAX, "Zombie table out of sync");

	static const FDHShopDef GShop[] =
	{
		// Name                      Price Item                    Count Weapon                     Armor  Night
		{ TEXT("5.56 Ammo x60"),       150, EDHItem::AmmoRifle,    60, EDHWeaponId::None,        false, 1 },
		{ TEXT("4.6mm Ammo x80"),      120, EDHItem::AmmoSMG,      80, EDHWeaponId::None,        false, 1 },
		{ TEXT(".45 Ammo x32"),         60, EDHItem::AmmoPistol,   32, EDHWeaponId::None,        false, 1 },
		{ TEXT("12ga Shells x16"),     120, EDHItem::AmmoShotgun,  16, EDHWeaponId::None,        false, 1 },
		{ TEXT(".308 Ammo x10"),       150, EDHItem::AmmoSniper,   10, EDHWeaponId::None,        false, 1 },
		{ TEXT("40mm Grenade x3"),     300, EDHItem::Ammo40mm,      3, EDHWeaponId::None,        false, 3 },
		{ TEXT("Frag Grenade x2"),     250, EDHItem::Grenade,       2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Molotov x2"),          160, EDHItem::Molotov,       2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Flashbang x2"),        200, EDHItem::Flashbang,     2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Smoke Grenade x2"),    140, EDHItem::SmokeGrenade,  2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Claymore x2"),         300, EDHItem::Claymore,      2, EDHWeaponId::None,        false, 2 },
		{ TEXT("Sentry Turret"),      1200, EDHItem::Turret,        1, EDHWeaponId::None,        false, 2 },
		{ TEXT("Armor Vest"),          400, EDHItem::None,          0, EDHWeaponId::None,        true,  1 },
		{ TEXT("Bandage x2"),           80, EDHItem::Bandage,       2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Medkit"),              200, EDHItem::Medkit,        1, EDHWeaponId::None,        false, 1 },
		{ TEXT("Antibiotics"),         150, EDHItem::Antibiotics,   1, EDHWeaponId::None,        false, 1 },
		{ TEXT("Food + Water"),         60, EDHItem::Food,          1, EDHWeaponId::None,        false, 1 },
		{ TEXT("Wood Planks x10"),     150, EDHItem::Wood,         10, EDHWeaponId::None,        false, 1 },
		{ TEXT("Scrap Metal x6"),      220, EDHItem::Scrap,         6, EDHWeaponId::None,        false, 1 },
		{ TEXT("Fuel Can x2"),         160, EDHItem::Fuel,          2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Electronics x2"),      240, EDHItem::Electronics,   2, EDHWeaponId::None,        false, 1 },
		{ TEXT("Cloth x4"),             80, EDHItem::Cloth,         4, EDHWeaponId::None,        false, 1 },
		{ TEXT("Corn Seeds x3"),        60, EDHItem::SeedCorn,      3, EDHWeaponId::None,        false, 1 },
		{ TEXT("Tomato Seeds x3"),      60, EDHItem::SeedTomato,    3, EDHWeaponId::None,        false, 1 },
		{ TEXT("Potato Seeds x3"),      60, EDHItem::SeedPotato,    3, EDHWeaponId::None,        false, 1 },
		{ TEXT("Berry Seeds x3"),       50, EDHItem::SeedBerry,     3, EDHWeaponId::None,        false, 1 },
		{ TEXT("Knife"),               150, EDHItem::Knife,         1, EDHWeaponId::None,        false, 1 },
		{ TEXT("Fire Axe"),            350, EDHItem::FireAxe,       1, EDHWeaponId::None,        false, 1 },
		{ TEXT("Pickaxe"),             400, EDHItem::Pickaxe,       1, EDHWeaponId::None,        false, 2 },
		{ TEXT("Sledgehammer"),        500, EDHItem::Sledgehammer,  1, EDHWeaponId::None,        false, 2 },
		{ TEXT("SMG-11"),              450, EDHItem::None,          0, EDHWeaponId::Mac,         false, 1 },
		{ TEXT("M45A1"),               550, EDHItem::None,          0, EDHWeaponId::M45,         false, 2 },
		{ TEXT("MP7"),                 650, EDHItem::None,          0, EDHWeaponId::SMG,         false, 1 },
		{ TEXT("M870 Shotgun"),        750, EDHItem::None,          0, EDHWeaponId::Shotgun,     false, 1 },
		{ TEXT("M1982 Shotgun"),       950, EDHItem::None,          0, EDHWeaponId::M1982,       false, 2 },
		{ TEXT("Coach Gun"),           800, EDHItem::None,          0, EDHWeaponId::CoachGun,    false, 1 },
		{ TEXT("HC-50 Magnum"),       1100, EDHItem::None,          0, EDHWeaponId::HandCannon,  false, 2 },
		{ TEXT("BR-3 Burst"),         1500, EDHItem::None,          0, EDHWeaponId::Burst,       false, 3 },
		{ TEXT("SMG-90"),             1000, EDHItem::None,          0, EDHWeaponId::P90,         false, 2 },
		{ TEXT("M4 Carbine"),         1100, EDHItem::None,          0, EDHWeaponId::Rifle,       false, 2 },
		{ TEXT("Shot-12 Slug"),       1250, EDHItem::None,          0, EDHWeaponId::Slug,        false, 3 },
		{ TEXT("KA-5C"),              1300, EDHItem::None,          0, EDHWeaponId::AK,          false, 3 },
		{ TEXT("M4A4"),               1450, EDHItem::None,          0, EDHWeaponId::M4A4,        false, 3 },
		{ TEXT("Shot-12"),            1400, EDHItem::None,          0, EDHWeaponId::AutoShotgun, false, 3 },
		{ TEXT("KA Val"),             1500, EDHItem::None,          0, EDHWeaponId::Val,         false, 4 },
		{ TEXT("R700 Sniper"),        1600, EDHItem::None,          0, EDHWeaponId::Sniper,      false, 4 },
		{ TEXT("Mk11 DMR"),           1700, EDHItem::None,          0, EDHWeaponId::DMR,         false, 4 },
		{ TEXT("M249 LMG"),           1800, EDHItem::None,          0, EDHWeaponId::LMG,         false, 3 },
		{ TEXT("KA-5C GL"),           2000, EDHItem::None,          0, EDHWeaponId::GL,          false, 4 },
	};

	const FDHPerkDef& GetPerk(EDHPerk Perk)
	{
		return GPerks[FMath::Clamp((int32)Perk, 0, (int32)EDHPerk::MAX - 1)];
	}

	const FDHZombieDef& GetZombie(EDHZombieType Type)
	{
		return GZombies[FMath::Clamp((int32)Type, 0, (int32)EDHZombieType::MAX - 1)];
	}

	int32 NumShopItems()
	{
		return UE_ARRAY_COUNT(GShop);
	}

	const FDHShopDef& GetShopItem(int32 Index)
	{
		return GShop[FMath::Clamp(Index, 0, NumShopItems() - 1)];
	}

	bool IsSuppressed(EDHWeaponId Weapon, const FDHWeaponMods& Mods)
	{
		return Weapon == EDHWeaponId::Val || Mods.Muzzle == EDHMod::Suppressor;
	}

	int32 XPForLevel(int32 Level)
	{
		return 100 + 75 * FMath::Max(1, Level);
	}

	FString TierName(uint8 Tier)
	{
		static const TCHAR* Names[] = { TEXT("Mk I"), TEXT("Mk II"), TEXT("Mk III"), TEXT("Mk IV") };
		return Names[FMath::Min<int32>(Tier, 3)];
	}

	const FDHDifficultyDef& GetDifficulty(EDHDifficulty Difficulty)
	{
		//                                       count  health damage drain  score
		static const FDHDifficultyDef Defs[] = { { 0.7f, 0.75f, 0.6f,  0.7f, 0.5f },   // Easy
		                                         { 1.f,  1.f,   1.f,   1.f,  1.f },    // Normal
		                                         { 1.3f, 1.2f,  1.35f, 1.2f, 1.5f },   // Hard
		                                         { 1.6f, 1.45f, 1.75f, 1.4f, 2.f } };  // Nightmare
		return Defs[FMath::Clamp((int32)Difficulty, 0, (int32)EDHDifficulty::MAX - 1)];
	}

	const FDHModDef& GetMod(EDHMod Mod)
	{
		return GMods[FMath::Clamp((int32)Mod, 0, (int32)EDHMod::MAX - 1)];
	}

	int32 NumSkins()
	{
		return UE_ARRAY_COUNT(GSkinColors);
	}

	FLinearColor SkinColor(uint8 Skin, const FLinearColor& Factory)
	{
		return (Skin >= 1 && Skin <= NumSkins()) ? GSkinColors[Skin - 1] : Factory;
	}

	FString ModSlotName(EDHModSlot Slot)
	{
		switch (Slot)
		{
		case EDHModSlot::Optic:       return TEXT("Optic");
		case EDHModSlot::Muzzle:      return TEXT("Muzzle");
		case EDHModSlot::Underbarrel: return TEXT("Underbarrel");
		case EDHModSlot::Magazine:    return TEXT("Magazine");
		case EDHModSlot::Skin:        return TEXT("Paint");
		case EDHModSlot::Tier:        return TEXT("Upgrade");
		default:                      return TEXT("?");
		}
	}

	FString ModChoiceName(EDHModSlot Slot, uint8 Value)
	{
		if (Slot == EDHModSlot::Skin)
		{
			return Value < UE_ARRAY_COUNT(GSkinNames) ? GSkinNames[Value] : TEXT("?");
		}
		if (Slot == EDHModSlot::Tier)
		{
			return TierName(Value);
		}
		return GetMod((EDHMod)Value).Name;
	}

	bool CanMount(EDHWeaponId Weapon, EDHModSlot Slot, uint8 Value)
	{
		if (Weapon == EDHWeaponId::None)
		{
			return false;
		}
		// the SMG-90 has no iron sights: it always carries an optic
		if (Slot == EDHModSlot::Optic && Weapon == EDHWeaponId::P90 && Value == 0)
		{
			return false;
		}
		// the KA Val's suppressor is built in
		if (Slot == EDHModSlot::Muzzle && Weapon == EDHWeaponId::Val)
		{
			return Value == 0;
		}
		// the grenade launcher sits where a laser would go
		if (Slot == EDHModSlot::Underbarrel && Weapon == EDHWeaponId::GL)
		{
			return Value == 0;
		}
		if (Value == 0)
		{
			return true; // removing is always possible
		}
		if (Slot == EDHModSlot::Skin)
		{
			return Value <= NumSkins();
		}
		if (Slot == EDHModSlot::Tier)
		{
			return Value <= 3;
		}
		if (Value >= (uint8)EDHMod::MAX || GetMod((EDHMod)Value).Slot != Slot)
		{
			return false;
		}
		switch ((EDHMod)Value)
		{
		case EDHMod::PrismScope:  return Weapon != EDHWeaponId::Pistol && Weapon != EDHWeaponId::Mac && Weapon != EDHWeaponId::M45
			&& Weapon != EDHWeaponId::HandCannon && Weapon != EDHWeaponId::CoachGun;
		case EDHMod::SniperScope: return Weapon == EDHWeaponId::Rifle || Weapon == EDHWeaponId::Sniper || Weapon == EDHWeaponId::AK || Weapon == EDHWeaponId::Val
			|| Weapon == EDHWeaponId::GL || Weapon == EDHWeaponId::DMR || Weapon == EDHWeaponId::M4A4;
		case EDHMod::Suppressor:  return Weapon != EDHWeaponId::LMG && Weapon != EDHWeaponId::Shredder && Weapon != EDHWeaponId::Arc && Weapon != EDHWeaponId::CoachGun;
		// two barrels stay two barrels, and the Arc Caster's cells are what they are
		case EDHMod::ExtendedMag: return Weapon != EDHWeaponId::CoachGun && Weapon != EDHWeaponId::Arc;
		default:                  return true;
		}
	}

	TArray<uint8> ModChoices(EDHWeaponId Weapon, EDHModSlot Slot)
	{
		TArray<uint8> Out;
		const int32 Max = Slot == EDHModSlot::Skin ? NumSkins() + 1 : Slot == EDHModSlot::Tier ? 4 : (int32)EDHMod::MAX;
		for (int32 V = 0; V < Max; ++V)
		{
			if (CanMount(Weapon, Slot, (uint8)V))
			{
				Out.Add((uint8)V);
			}
		}
		return Out;
	}

	void ModCost(EDHModSlot Slot, uint8 Value, int32& OutScrap, int32& OutWood)
	{
		OutScrap = OutWood = 0;
		if (Value == 0)
		{
			return;
		}
		if (Slot == EDHModSlot::Skin)
		{
			OutScrap = 1;
			return;
		}
		if (Slot == EDHModSlot::Tier)
		{
			// total price of an upgrade level from stock (ModCostFrom charges the difference)
			static const int32 TierScrap[] = { 0, 6, 18, 38 };
			static const int32 TierWood[] = { 0, 1, 3, 7 };
			OutScrap = TierScrap[FMath::Min<int32>(Value, 3)];
			OutWood = TierWood[FMath::Min<int32>(Value, 3)];
			return;
		}
		const FDHModDef& Def = GetMod((EDHMod)Value);
		OutScrap = Def.Scrap;
		OutWood = Def.Wood;
	}

	void ModCostFrom(EDHModSlot Slot, uint8 From, uint8 To, int32& OutScrap, int32& OutWood)
	{
		ModCost(Slot, To, OutScrap, OutWood);
		if (Slot == EDHModSlot::Tier)
		{
			int32 PaidScrap = 0, PaidWood = 0;
			ModCost(Slot, From, PaidScrap, PaidWood);
			OutScrap = FMath::Max(0, OutScrap - PaidScrap);
			OutWood = FMath::Max(0, OutWood - PaidWood);
		}
	}

	FDHWeaponDef ApplyMods(const FDHWeaponDef& Base, const FDHWeaponMods& Mods)
	{
		FDHWeaponDef W = Base;
		if (W.Id == EDHWeaponId::None)
		{
			return W;
		}
		switch (Mods.Optic)
		{
		case EDHMod::RedDot:      W.AdsSpread *= 0.75f; W.AdsFov -= 4.f; break;
		case EDHMod::PrismScope:  W.AdsSpread *= 0.6f;  W.AdsFov = FMath::Min(W.AdsFov, 38.f); W.AdsTime *= 1.15f; break;
		case EDHMod::SniperScope: W.AdsSpread *= 0.3f;  W.AdsFov = FMath::Min(W.AdsFov * 0.6f, 22.f); W.AdsTime *= 1.3f; break;
		default: break;
		}
		if (Mods.Muzzle == EDHMod::Suppressor)
		{
			W.NoiseRadius *= 0.33f;
			W.Damage *= 0.92f;
			W.Range *= 0.9f;
		}
		if (Mods.Underbarrel == EDHMod::Laser)
		{
			W.HipSpread *= 0.6f;
		}
		if (Mods.Magazine == EDHMod::ExtendedMag)
		{
			W.MagSize = FMath::CeilToInt(W.MagSize * 1.5f);
			W.ReloadTime *= 1.15f;
		}
		if (W.Id == EDHWeaponId::Val)
		{
			W.NoiseRadius = FMath::Min(W.NoiseRadius, 1400.f); // built-in suppressor
		}
		// upgrades: +20% damage per level, Mk III a bigger magazine, Mk IV a faster action
		W.Damage *= 1.f + 0.2f * Mods.Tier;
		if (Mods.Tier >= 2) W.MagSize = FMath::CeilToInt(W.MagSize * 1.2f);
		if (Mods.Tier >= 3) W.RPM *= 1.1f;
		return W;
	}

	FString ItemName(EDHItem Item)
	{
		switch (Item)
		{
		case EDHItem::AmmoRifle:     return TEXT("5.56 Ammo");
		case EDHItem::AmmoSMG:       return TEXT("4.6mm Ammo");
		case EDHItem::AmmoShotgun:   return TEXT("12ga Shells");
		case EDHItem::AmmoPistol:    return TEXT(".45 Ammo");
		case EDHItem::AmmoSniper:    return TEXT(".308 Ammo");
		case EDHItem::Food:          return TEXT("Canned Food");
		case EDHItem::Water:         return TEXT("Water Bottle");
		case EDHItem::Bandage:       return TEXT("Bandage");
		case EDHItem::Medkit:        return TEXT("Medkit");
		case EDHItem::Antibiotics:   return TEXT("Antibiotics");
		case EDHItem::Scrap:         return TEXT("Scrap Metal");
		case EDHItem::Wood:          return TEXT("Wood Planks");
		case EDHItem::WeaponRifle:   return TEXT("M4 Carbine");
		case EDHItem::WeaponSMG:     return TEXT("MP7");
		case EDHItem::WeaponShotgun: return TEXT("M870 Shotgun");
		case EDHItem::WeaponPistol:  return TEXT("M1911");
		case EDHItem::WeaponSniper:  return TEXT("R700 Sniper");
		case EDHItem::Grenade:       return TEXT("Frag Grenade");
		case EDHItem::WeaponAK:      return TEXT("KA-5C");
		case EDHItem::WeaponVal:     return TEXT("KA Val");
		case EDHItem::WeaponP90:     return TEXT("SMG-90");
		case EDHItem::WeaponMac:     return TEXT("SMG-11");
		case EDHItem::WeaponAutoShotgun: return TEXT("Shot-12");
		case EDHItem::Cash:          return TEXT("Cash");
		case EDHItem::WeaponLMG:     return TEXT("M249 LMG");
		case EDHItem::Claymore:      return TEXT("Claymore");
		case EDHItem::Turret:        return TEXT("Sentry Turret");
		case EDHItem::Ammo40mm:      return TEXT("40mm Grenade");
		case EDHItem::WeaponGL:      return TEXT("KA-5C GL");
		case EDHItem::WeaponM45:     return TEXT("M45A1");
		case EDHItem::WeaponDMR:     return TEXT("Mk11 DMR");
		case EDHItem::WeaponSlug:    return TEXT("Shot-12 Slug");
		case EDHItem::Fuel:          return TEXT("Fuel Can");
		case EDHItem::Electronics:   return TEXT("Electronics");
		case EDHItem::Cloth:         return TEXT("Cloth");
		case EDHItem::SeedCorn:      return TEXT("Corn Seeds");
		case EDHItem::SeedTomato:    return TEXT("Tomato Seeds");
		case EDHItem::SeedPotato:    return TEXT("Potato Seeds");
		case EDHItem::SeedBerry:     return TEXT("Berry Seeds");
		case EDHItem::RawMeat:       return TEXT("Raw Meat");
		case EDHItem::Molotov:       return TEXT("Molotov");
		case EDHItem::Flashbang:     return TEXT("Flashbang");
		case EDHItem::SmokeGrenade:  return TEXT("Smoke Grenade");
		case EDHItem::Knife:         return TEXT("Knife");
		case EDHItem::FireAxe:       return TEXT("Fire Axe");
		case EDHItem::Sledgehammer:  return TEXT("Sledgehammer");
		case EDHItem::Pickaxe:       return TEXT("Pickaxe");
		case EDHItem::WeaponM4A4:    return TEXT("M4A4");
		case EDHItem::WeaponM1982:   return TEXT("M1982 Shotgun");
		case EDHItem::WeaponCoachGun:   return TEXT("Coach Gun");
		case EDHItem::WeaponHandCannon: return TEXT("HC-50 Magnum");
		case EDHItem::WeaponBurst:      return TEXT("BR-3 Burst");
		case EDHItem::WeaponShredder:   return TEXT("Shredder");
		case EDHItem::WeaponArc:        return TEXT("Arc Caster");
		case EDHItem::AmmoCell:         return TEXT("Arc Cells");
		default:                     return TEXT("?");
		}
	}

	int32 ItemCategory(EDHItem Item)
	{
		if (WeaponFromItem(Item) != EDHWeaponId::None || IsMelee(Item))
		{
			return 0;
		}
		switch (Item)
		{
		case EDHItem::AmmoRifle: case EDHItem::AmmoSMG: case EDHItem::AmmoShotgun: case EDHItem::AmmoPistol: case EDHItem::AmmoSniper: case EDHItem::Ammo40mm:
		case EDHItem::AmmoCell:
			return 1;
		case EDHItem::Bandage: case EDHItem::Medkit: case EDHItem::Antibiotics:
			return 2;
		case EDHItem::Food: case EDHItem::Water: case EDHItem::RawMeat:
			return 3;
		case EDHItem::Grenade: case EDHItem::Claymore: case EDHItem::Turret:
		case EDHItem::Molotov: case EDHItem::Flashbang: case EDHItem::SmokeGrenade:
			return 4;
		default:
			return 5;
		}
	}

	FString ItemInfo(EDHItem Item)
	{
		const EDHWeaponId Weapon = WeaponFromItem(Item);
		if (Weapon != EDHWeaponId::None)
		{
			const FDHWeaponDef& W = GetWeapon(Weapon);
			const FString Dmg = W.Pellets > 1 ? FString::Printf(TEXT("%dx%d"), W.Pellets, FMath::RoundToInt(W.Damage)) : FString::Printf(TEXT("%d"), FMath::RoundToInt(W.Damage));
			const FString Mode = W.Id == EDHWeaponId::Arc ? TEXT("leaps to 6 more infected") : W.Burst > 1 ? FString::Printf(TEXT("%d-round bursts"), W.Burst)
				: W.bAutomatic ? TEXT("full auto") : TEXT("semi auto");
			return FString::Printf(TEXT("%s damage, %d rounds, %s - uses %s"), *Dmg, W.MagSize, *Mode, *ItemName(W.AmmoItem));
		}
		if (IsMelee(Item))
		{
			const FDHMeleeDef& M = GetMelee(Item);
			const TCHAR* Trait = Item == EDHItem::Knife ? TEXT("fast") : Item == EDHItem::FireAxe ? TEXT("cuts limbs off")
				: Item == EDHItem::Pickaxe ? TEXT("brutal headshots") : TEXT("knocks the infected back");
			return FString::Printf(TEXT("%d damage, %.1f swings a second, %s. Equip it, swing with the melee key"), FMath::RoundToInt(M.Damage), 1.f / M.Cooldown, Trait);
		}
		if (ItemCategory(Item) == 1)
		{
			if (Item == EDHItem::Ammo40mm)
			{
				return TEXT("For the KA-5C GL launcher - fire it with the grenade button");
			}
			TArray<FString> Guns;
			for (int32 i = 1; i < (int32)EDHItem::MAX; ++i)
			{
				const EDHWeaponId Id = WeaponFromItem((EDHItem)i);
				if (Id != EDHWeaponId::None && GetWeapon(Id).AmmoItem == Item)
				{
					Guns.Add(GetWeapon(Id).Name);
				}
			}
			FString Line = TEXT("For: ") + FString::Join(Guns, TEXT(", "));
			if (Item == EDHItem::AmmoRifle)
			{
				Line += TEXT(" and sentry turrets");
			}
			return Line;
		}
		switch (Item)
		{
		case EDHItem::Food:        return TEXT("Fills hunger by 45");
		case EDHItem::Water:       return TEXT("Fills thirst by 50");
		case EDHItem::Bandage:     return TEXT("Stops bleeding, +15 health");
		case EDHItem::Medkit:      return TEXT("Stops bleeding, +60 health");
		case EDHItem::Antibiotics: return TEXT("Cures the infection");
		case EDHItem::Scrap:       return TEXT("Weapon parts at a workbench, metal walls, sandbags and spike traps");
		case EDHItem::Wood:        return TEXT("Barricades, sandbags and spike traps in build mode");
		case EDHItem::Grenade:     return TEXT("Throw it with the grenade button. [H] or USE here picks which throwable you throw");
		case EDHItem::Molotov:     return TEXT("Bursts into a pool of fire that burns for 9 s and sets the infected alight");
		case EDHItem::Flashbang:   return TEXT("Blinds and stuns the infected that see it for 5 s - and anyone looking at it");
		case EDHItem::SmokeGrenade:return TEXT("A cloud for 20 s: the infected cannot see through it and lose your trail");
		case EDHItem::Claymore:    return TEXT("Place it in build mode, it goes off when infected walk by");
		case EDHItem::Turret:      return TEXT("Place it in build mode, it shoots 5.56");
		case EDHItem::Fuel:        return TEXT("Runs a generator for 2 minutes, also for grenades at a workbench");
		case EDHItem::Electronics: return TEXT("Power gear in build mode, claymores and turrets in the craft tab");
		case EDHItem::Cloth:       return TEXT("Bandages and medkits in the craft tab");
		case EDHItem::SeedCorn: case EDHItem::SeedTomato: case EDHItem::SeedPotato: case EDHItem::SeedBerry:
			return FString::Printf(TEXT("Plant it in a planter ([F]), water it. Ripe after %d min, gives food and seeds"), FMath::RoundToInt(GetCrop(CropFromSeed(Item)).GrowSeconds / 60.f));
		case EDHItem::RawMeat:     return TEXT("Cook it at a lit campfire. Raw: +15 food, may infect you");
		default:                   return FString();
		}
	}

	EDHWeaponId WeaponFromItem(EDHItem Item)
	{
		switch (Item)
		{
		case EDHItem::WeaponRifle:   return EDHWeaponId::Rifle;
		case EDHItem::WeaponSMG:     return EDHWeaponId::SMG;
		case EDHItem::WeaponShotgun: return EDHWeaponId::Shotgun;
		case EDHItem::WeaponPistol:  return EDHWeaponId::Pistol;
		case EDHItem::WeaponSniper:  return EDHWeaponId::Sniper;
		case EDHItem::WeaponAK:      return EDHWeaponId::AK;
		case EDHItem::WeaponVal:     return EDHWeaponId::Val;
		case EDHItem::WeaponP90:     return EDHWeaponId::P90;
		case EDHItem::WeaponMac:     return EDHWeaponId::Mac;
		case EDHItem::WeaponAutoShotgun: return EDHWeaponId::AutoShotgun;
		case EDHItem::WeaponLMG:     return EDHWeaponId::LMG;
		case EDHItem::WeaponGL:      return EDHWeaponId::GL;
		case EDHItem::WeaponM45:     return EDHWeaponId::M45;
		case EDHItem::WeaponDMR:     return EDHWeaponId::DMR;
		case EDHItem::WeaponSlug:    return EDHWeaponId::Slug;
		case EDHItem::WeaponM4A4:    return EDHWeaponId::M4A4;
		case EDHItem::WeaponM1982:   return EDHWeaponId::M1982;
		case EDHItem::WeaponCoachGun:   return EDHWeaponId::CoachGun;
		case EDHItem::WeaponHandCannon: return EDHWeaponId::HandCannon;
		case EDHItem::WeaponBurst:      return EDHWeaponId::Burst;
		case EDHItem::WeaponShredder:   return EDHWeaponId::Shredder;
		case EDHItem::WeaponArc:        return EDHWeaponId::Arc;
		default:                     return EDHWeaponId::None;
		}
	}

	uint8 FactorySkin(EDHWeaponId Id)
	{
		// the guns that share a model with another one wear a finish of their own (1 gold, 2 rust red, 3 blackout)
		switch (Id)
		{
		case EDHWeaponId::CoachGun:   return 2;
		case EDHWeaponId::HandCannon: return 1;
		case EDHWeaponId::Burst:      return 3;
		case EDHWeaponId::Shredder:   return 2;
		case EDHWeaponId::Arc:        return 1;
		default:                      return 0;
		}
	}

	EDHItem ItemFromWeapon(EDHWeaponId Id)
	{
		switch (Id)
		{
		case EDHWeaponId::Rifle:   return EDHItem::WeaponRifle;
		case EDHWeaponId::SMG:     return EDHItem::WeaponSMG;
		case EDHWeaponId::Shotgun: return EDHItem::WeaponShotgun;
		case EDHWeaponId::Pistol:  return EDHItem::WeaponPistol;
		case EDHWeaponId::Sniper:  return EDHItem::WeaponSniper;
		case EDHWeaponId::AK:      return EDHItem::WeaponAK;
		case EDHWeaponId::Val:     return EDHItem::WeaponVal;
		case EDHWeaponId::P90:     return EDHItem::WeaponP90;
		case EDHWeaponId::Mac:     return EDHItem::WeaponMac;
		case EDHWeaponId::AutoShotgun: return EDHItem::WeaponAutoShotgun;
		case EDHWeaponId::LMG:     return EDHItem::WeaponLMG;
		case EDHWeaponId::GL:      return EDHItem::WeaponGL;
		case EDHWeaponId::M45:     return EDHItem::WeaponM45;
		case EDHWeaponId::DMR:     return EDHItem::WeaponDMR;
		case EDHWeaponId::Slug:    return EDHItem::WeaponSlug;
		case EDHWeaponId::M4A4:    return EDHItem::WeaponM4A4;
		case EDHWeaponId::M1982:   return EDHItem::WeaponM1982;
		case EDHWeaponId::CoachGun:   return EDHItem::WeaponCoachGun;
		case EDHWeaponId::HandCannon: return EDHItem::WeaponHandCannon;
		case EDHWeaponId::Burst:      return EDHItem::WeaponBurst;
		case EDHWeaponId::Shredder:   return EDHItem::WeaponShredder;
		case EDHWeaponId::Arc:        return EDHItem::WeaponArc;
		default:                   return EDHItem::None;
		}
	}

	FString WeatherName(EDHWeather Weather)
	{
		switch (Weather)
		{
		case EDHWeather::Cloudy: return TEXT("Cloudy");
		case EDHWeather::Rain:   return TEXT("Rain");
		case EDHWeather::Storm:  return TEXT("Storm");
		case EDHWeather::Fog:    return TEXT("Fog");
		default:                 return TEXT("Clear");
		}
	}

	FString NightEventName(EDHNightEvent Event)
	{
		switch (Event)
		{
		case EDHNightEvent::BloodMoon: return TEXT("BLOOD MOON");
		case EDHNightEvent::Fog:       return TEXT("FOG NIGHT");
		case EDHNightEvent::Swarm:     return TEXT("THE SWARM");
		case EDHNightEvent::Toxic:     return TEXT("TOXIC NIGHT");
		case EDHNightEvent::Siege:     return TEXT("SIEGE");
		default:                       return TEXT("");
		}
	}

	FString NightEventText(EDHNightEvent Event)
	{
		switch (Event)
		{
		case EDHNightEvent::BloodMoon: return TEXT("A bigger, faster horde tonight. Every kill pays double.");
		case EDHNightEvent::Fog:       return TEXT("Thick fog rolls in. You will see them late - listen.");
		case EDHNightEvent::Swarm:     return TEXT("Only runners and leapers, but twice as many. Kills pay +50%.");
		case EDHNightEvent::Toxic:     return TEXT("Spitters and bloaters everywhere. Keep moving, stay out of the acid.");
		case EDHNightEvent::Siege:     return TEXT("Brutes and riot infected come for your walls and hit them harder. Kills pay +50%.");
		default:                       return TEXT("");
		}
	}

	FString ContractText(const FDHContract& C)
	{
		switch (C.Kind)
		{
		case EDHContractKind::Kills:          return FString::Printf(TEXT("Kill %d infected"), C.Goal);
		case EDHContractKind::Headshots:      return FString::Printf(TEXT("Get %d headshot kills"), C.Goal);
		case EDHContractKind::KillType:       return FString::Printf(TEXT("Kill %d %ss"), C.Goal, GetZombie((EDHZombieType)C.Param).Name);
		case EDHContractKind::WeaponKills:    return FString::Printf(TEXT("Kill %d with the %s"), C.Goal, GetWeapon((EDHWeaponId)C.Param).Name);
		case EDHContractKind::ExplosiveKills: return FString::Printf(TEXT("Kill %d with explosives"), C.Goal);
		case EDHContractKind::MeleeKills:     return FString::Printf(TEXT("Kill %d with melee"), C.Goal);
		case EDHContractKind::LootContainers: return FString::Printf(TEXT("Search %d containers"), C.Goal);
		default:                              return TEXT("?");
		}
	}

	FString PhaseName(EDHPhase Phase)
	{
		switch (Phase)
		{
		case EDHPhase::Day:   return TEXT("LOOT");
		case EDHPhase::Dusk:  return TEXT("FORTIFY");
		case EDHPhase::Horde: return TEXT("HORDE");
		case EDHPhase::Dawn:  return TEXT("DAWN");
		default:              return TEXT("");
		}
	}
}

namespace DHAssets
{
	UStaticMesh* Mesh(EDHShape Shape)
	{
		static UStaticMesh* Cache[3] = { nullptr, nullptr, nullptr };
		static const TCHAR* Paths[3] =
		{
			TEXT("/Engine/BasicShapes/Cube.Cube"),
			TEXT("/Engine/BasicShapes/Cylinder.Cylinder"),
			TEXT("/Engine/BasicShapes/Sphere.Sphere")
		};
		const int32 Index = (int32)Shape;
		if (!Cache[Index])
		{
			Cache[Index] = LoadObject<UStaticMesh>(nullptr, Paths[Index]);
			if (Cache[Index])
			{
				Cache[Index]->AddToRoot();
			}
		}
		return Cache[Index];
	}

	UMaterialInterface* BaseMaterial()
	{
		static UMaterialInterface* Mat = nullptr;
		if (!Mat)
		{
			Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			if (Mat)
			{
				Mat->AddToRoot();
			}
		}
		return Mat;
	}

	UMaterialInstanceDynamic* Tint(UPrimitiveComponent* Comp, const FLinearColor& Color)
	{
		if (!Comp || !BaseMaterial())
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial(), Comp);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Comp->SetMaterial(0, MID);
		return MID;
	}

	void Setup(UStaticMeshComponent* Comp, EDHShape Shape, const FLinearColor& Color)
	{
		if (!Comp)
		{
			return;
		}
		Comp->SetStaticMesh(Mesh(Shape));
		Tint(Comp, Color);
	}

	void MakeHitbox(UStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Comp->SetCollisionResponseToAllChannels(ECR_Ignore);
		Comp->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Comp->SetGenerateOverlapEvents(false);
	}

	void MakeVisualOnly(UStaticMeshComponent* Comp)
	{
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCastShadow(false);
	}
}

uint8 FDHWeaponMods::Get(EDHModSlot Slot) const
{
	switch (Slot)
	{
	case EDHModSlot::Optic:       return (uint8)Optic;
	case EDHModSlot::Muzzle:      return (uint8)Muzzle;
	case EDHModSlot::Underbarrel: return (uint8)Underbarrel;
	case EDHModSlot::Magazine:    return (uint8)Magazine;
	case EDHModSlot::Skin:        return Skin;
	case EDHModSlot::Tier:        return Tier;
	default:                      return 0;
	}
}

void FDHWeaponMods::Set(EDHModSlot Slot, uint8 Value)
{
	switch (Slot)
	{
	case EDHModSlot::Optic:       Optic = (EDHMod)Value; break;
	case EDHModSlot::Muzzle:      Muzzle = (EDHMod)Value; break;
	case EDHModSlot::Underbarrel: Underbarrel = (EDHMod)Value; break;
	case EDHModSlot::Magazine:    Magazine = (EDHMod)Value; break;
	case EDHModSlot::Skin:        Skin = Value; break;
	case EDHModSlot::Tier:        Tier = Value; break;
	default: break;
	}
}

namespace DHArenaMap
{
	FString Name(uint8 Map)
	{
		switch (Map)
		{
		case Factory: return TEXT("DIE FABRIK");
		case OldTown: return TEXT("DIE ALTSTADT");
		case Bunker:  return TEXT("DER BUNKER");
		default:      return TEXT("DER HOF");
		}
	}

	FString Info(uint8 Map)
	{
		switch (Map)
		{
		case Factory: return TEXT("Laderampe, Lager, eine lange Werkhalle, Buero und Kesselhaus");
		case OldTown: return TEXT("Ein Marktplatz mit vier Gassen, sie kommen von allen Seiten");
		case Bunker:  return TEXT("Ein Ring aus Graeben um einen sicheren Innenhof");
		default:      return TEXT("Vier Hoefe im Quadrat, die Tore kosten Punkte");
		}
	}
}

namespace DHCampaign
{
	namespace
	{
		constexpr uint32 Bit(EDHZombieType T) { return 1u << (uint32)T; }
		constexpr uint8 Clear = 0, Cloudy = 1, Rain = 2, Storm = 3, Fog = 4;
		// ADHCityGenerator::EDistrict
		constexpr uint8 Military = 0, Residential = 2, Construction = 4, Park = 5, Hospital = 6, GasStation = 7, Police = 8, Shops = 9;

		const FChapter GChapters[Count][Chapters] =
		{
			{
				{ TEXT("DIE VORSTADT"), TEXT("Der Funk sagt: Evakuierung am Stuetzpunkt im Zentrum, morgen frueh. Bis dahin sind es vier Viertel."),
					4101, 16.2f, Cloudy, Residential, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Bloater), EDHZombieType::Brute,
					EDHWeaponId::SMG, EDHWeaponId::Rifle, true },
				{ TEXT("DIE EINKAUFSSTRASSE"), TEXT("Regen ueber den Laeden. Die Schaufenster sind leer, die Strasse ist es nicht."),
					4207, 17.3f, Rain, Shops, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Bloater) | Bit(EDHZombieType::Spitter), EDHZombieType::Boss,
					EDHWeaponId::Mac, EDHWeaponId::AK, true },
				{ TEXT("DIE BAUSTELLE"), TEXT("Nebel zwischen den Kraenen. Von hier aus sieht man schon die Lichter des Stuetzpunkts."),
					4313, 7.2f, Fog, Construction, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Bloater) | Bit(EDHZombieType::Spitter) | Bit(EDHZombieType::Screamer) | Bit(EDHZombieType::Armored), EDHZombieType::Boss,
					EDHWeaponId::P90, EDHWeaponId::AutoShotgun, true },
				{ TEXT("DER STUETZPUNKT"), TEXT("Der Stuetzpunkt ist verlassen, das Funkgeraet geht noch. Ruft den Hubschrauber und haltet durch."),
					4419, 8.1f, Storm, Military, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Bloater) | Bit(EDHZombieType::Spitter) | Bit(EDHZombieType::Screamer) | Bit(EDHZombieType::Armored), EDHZombieType::Boss,
					EDHWeaponId::M4A4, EDHWeaponId::LMG, false },
			},
			{
				{ TEXT("DIE TANKSTELLE"), TEXT("Ein Polizeifunk wiederholt sich: Die Wache hat noch Strom und einen Sender. Sie liegt hinter der Tankstelle."),
					5103, 7.6f, Fog, GasStation, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Spitter), EDHZombieType::Brute,
					EDHWeaponId::SMG, EDHWeaponId::Rifle, true },
				{ TEXT("DIE POLIZEIWACHE"), TEXT("Ein Gewitter zieht auf. Wer den Sender erreicht, kann Hilfe zum Krankenhaus bestellen."),
					5211, 15.6f, Storm, Police, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Spitter) | Bit(EDHZombieType::Bloater), EDHZombieType::Boss,
					EDHWeaponId::Mac, EDHWeaponId::M4A4, true },
				{ TEXT("DER PARK"), TEXT("Die Antwort kam: Ein Panzerwagen holt Ueberlebende am Krankenhaus ab. Der kuerzeste Weg fuehrt durch den Park."),
					5317, 17.2f, Clear, Park, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Spitter) | Bit(EDHZombieType::Bloater) | Bit(EDHZombieType::Screamer) | Bit(EDHZombieType::Armored), EDHZombieType::Boss,
					EDHWeaponId::P90, EDHWeaponId::Sniper, true },
				{ TEXT("DAS KRANKENHAUS"), TEXT("Das Krankenhaus. Funkt den Panzerwagen an und haltet die Strasse, bis er da ist."),
					5421, 16.4f, Rain, Hospital, Bit(EDHZombieType::Leaper) | Bit(EDHZombieType::Spitter) | Bit(EDHZombieType::Bloater) | Bit(EDHZombieType::Screamer) | Bit(EDHZombieType::Armored), EDHZombieType::Matriarch,
					EDHWeaponId::M4A4, EDHWeaponId::Shredder, false },
			},
		};
	}

	FString Name(int32 Campaign)
	{
		return Campaign == 1 ? TEXT("FUNKSTILLE") : TEXT("LETZTER FLUG");
	}

	FString Tagline(int32 Campaign)
	{
		return Campaign == 1 ? TEXT("Ueber die Polizeiwache zum Krankenhaus, wo ein Panzerwagen wartet")
			: TEXT("Quer durch die Stadt zum Stuetzpunkt, der letzte Hubschrauber fliegt morgen frueh");
	}

	const FChapter& GetChapter(int32 Campaign, int32 Chapter)
	{
		return GChapters[FMath::Clamp(Campaign, 0, Count - 1)][FMath::Clamp(Chapter, 0, Chapters - 1)];
	}

	uint8 RescueKind(int32 Campaign)
	{
		return Campaign == 1 ? 1 : 0;
	}

	const TCHAR* BotName(int32 Index)
	{
		static const TCHAR* Names[] = { TEXT("MARA"), TEXT("JONAS"), TEXT("VIKTOR") };
		return Names[FMath::Abs(Index) % UE_ARRAY_COUNT(Names)];
	}
}

namespace DHStage
{
	FString Objective(uint8 Stage, bool bFinale)
	{
		switch (Stage)
		{
		case SafeRoom:    return TEXT("Ruestet euch aus und oeffnet die Tuer");
		case Travel:      return bFinale ? TEXT("Erreicht das Funkgeraet") : TEXT("Erreicht den naechsten Schutzraum");
		case Alarm:       return TEXT("Alarm! Haltet durch, bis das Tor oben ist");
		case Holdout:     return TEXT("Haltet durch, bis die Rettung da ist");
		case Rescue:      return TEXT("Die Rettung ist da - steigt ein!");
		case ChapterDone: return TEXT("Geschafft");
		case Escaped:     return TEXT("Entkommen");
		case Wiped:       return TEXT("Alle gefallen");
		default:          return FString();
		}
	}
}
