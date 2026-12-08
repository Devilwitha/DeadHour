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
		{ EDHWeaponId::Sniper,  TEXT("R700"),    EDHItem::AmmoSniper, 95.f, 2.5f, 48.f, false,  5, 2.8f,  1, 8.0f, 0.0f, 4.0f, 0.50f, 40000.f, 30.f, 0.32f, 8000.f, FLinearColor(0.20f, 0.22f, 0.12f) },
	};
	static_assert(UE_ARRAY_COUNT(GWeapons) == (int32)EDHWeaponId::MAX, "Weapon table out of sync");

	static const FDHBuildDef GBuilds[] =
	{
		// Name               Wood Scrap Health  Size                       Color                                   Blocks
		{ TEXT("Wood Barricade"), 4, 0,   600.f, FVector(400.f, 30.f, 280.f), FLinearColor(0.35f, 0.22f, 0.10f), true },
		{ TEXT("Metal Wall"),     0, 6,  1500.f, FVector(400.f, 20.f, 320.f), FLinearColor(0.35f, 0.37f, 0.40f), true },
		{ TEXT("Spike Trap"),     3, 2,   400.f, FVector(300.f, 150.f, 40.f), FLinearColor(0.30f, 0.10f, 0.08f), false },
		{ TEXT("Sandbags"),       1, 2,   900.f, FVector(300.f, 80.f, 110.f), FLinearColor(0.55f, 0.48f, 0.30f), true },
	};
	static_assert(UE_ARRAY_COUNT(GBuilds) == (int32)EDHBuildPiece::MAX, "Build table out of sync");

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
		default:                     return TEXT("?");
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
		default:                     return EDHWeaponId::None;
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
		default:                   return EDHItem::None;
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
