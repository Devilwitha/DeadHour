// Inventory screen, full map and minimap of the Canvas HUD.
#include "DHHUD.h"
#include "DHInputDevice.h"

#include "DHCharacter.h"
#include "DHCityGenerator.h"
#include "DHGameState.h"
#include "DHInventoryComponent.h"
#include "DHLootContainer.h"
#include "DHMenu.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"
#include "DHTrader.h"
#include "DHWorkbench.h"
#include "DHBuildable.h"
#include "DHZombie.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	using EDistrict = ADHCityGenerator::EDistrict;

	/** Map colours are picked as screen (sRGB) values, the canvas works in linear colour. */
	FLinearColor Srgb(uint8 R, uint8 G, uint8 B, float A = 1.f)
	{
		FLinearColor C(FColor(R, G, B));
		C.A = A;
		return C;
	}

	const FLinearColor ScrAccent(0.85f, 0.55f, 0.15f, 1.f);
	const FLinearColor MapGround = Srgb(36, 40, 30);
	const FLinearColor MapAsphalt = Srgb(20, 20, 23);

	FLinearColor ItemCategoryColor(int32 Cat)
	{
		switch (Cat)
		{
		case 0:  return FLinearColor(0.45f, 0.65f, 1.f);   // weapons
		case 1:  return FLinearColor(1.f, 0.78f, 0.3f);    // ammo
		case 2:  return FLinearColor(1.f, 0.35f, 0.3f);    // medical
		case 3:  return FLinearColor(0.45f, 0.9f, 0.45f);  // food and water
		case 4:  return FLinearColor(1.f, 0.5f, 0.15f);    // explosives
		default: return FLinearColor(0.75f, 0.62f, 0.5f);  // materials
		}
	}

	const TCHAR* ItemCategoryName(int32 Cat)
	{
		static const TCHAR* Names[] = { TEXT("WEAPON"), TEXT("AMMO"), TEXT("MEDICAL"), TEXT("FOOD & WATER"), TEXT("EXPLOSIVE"), TEXT("MATERIAL") };
		return Names[FMath::Clamp(Cat, 0, 5)];
	}

	FLinearColor DistrictColor(EDistrict D)
	{
		switch (D)
		{
		case EDistrict::Military:     return Srgb(64, 66, 38);
		case EDistrict::Downtown:     return Srgb(50, 52, 62);
		case EDistrict::Industrial:   return Srgb(68, 54, 40);
		case EDistrict::Construction: return Srgb(76, 66, 40);
		case EDistrict::Park:         return Srgb(34, 62, 30);
		case EDistrict::Hospital:     return Srgb(66, 70, 78);
		case EDistrict::GasStation:   return Srgb(78, 46, 38);
		case EDistrict::Police:       return Srgb(42, 52, 82);
		case EDistrict::Shops:        return Srgb(82, 66, 40);
		default:                      return Srgb(56, 51, 44); // houses
		}
	}

	const TCHAR* DistrictName(EDistrict D)
	{
		switch (D)
		{
		case EDistrict::Military:     return TEXT("MILITARY BASE");
		case EDistrict::Downtown:     return TEXT("DOWNTOWN");
		case EDistrict::Industrial:   return TEXT("INDUSTRIAL");
		case EDistrict::Construction: return TEXT("CONSTRUCTION");
		case EDistrict::Park:         return TEXT("PARK");
		case EDistrict::Hospital:     return TEXT("HOSPITAL");
		case EDistrict::GasStation:   return TEXT("GAS STATION");
		case EDistrict::Police:       return TEXT("POLICE");
		case EDistrict::Shops:        return TEXT("SHOPS");
		default:                      return TEXT("HOUSES");
		}
	}

	FLinearColor ShapeColor(uint8 Kind)
	{
		switch (Kind)
		{
		case ADHCityGenerator::MapHouse:      return Srgb(178, 140, 100);
		case ADHCityGenerator::MapMilitary:   return Srgb(140, 138, 84);
		case ADHCityGenerator::MapIndustrial: return Srgb(160, 96, 58);
		case ADHCityGenerator::MapGreen:      return Srgb(58, 108, 46);
		case ADHCityGenerator::MapHospital:   return Srgb(226, 226, 220);
		case ADHCityGenerator::MapFrame:      return Srgb(170, 160, 128, 0.6f);
		default:                              return Srgb(134, 132, 126);
		}
	}

	/** "D4 DOWNTOWN": the block you stand in, columns A.. left to right, rows 1.. top to bottom on the map. */
	FString CellName(const ADHCityGenerator* City, const FVector& P)
	{
		const float Half = City->GetHalfExtent();
		if (FMath::Abs(P.X) > Half || FMath::Abs(P.Y) > Half)
		{
			return TEXT("OUTSKIRTS");
		}
		const float Pitch = City->BlockSize + City->StreetWidth;
		const int32 N = City->GridSize;
		const int32 bx = FMath::Clamp(FMath::FloorToInt((P.X + Half - City->StreetWidth * 0.5f) / Pitch), 0, N - 1);
		const int32 by = FMath::Clamp(FMath::FloorToInt((P.Y + Half - City->StreetWidth * 0.5f) / Pitch), 0, N - 1);
		return FString::Chr(TCHAR('A' + by)) + FString::FromInt(N - bx) + TEXT("  ") + DistrictName(City->GetDistrict(bx, by));
	}
}

// ============================================================================
// Helpers
// ============================================================================

ADHCityGenerator* ADHHUD::GetCity()
{
	if (!CachedCity.IsValid())
	{
		CachedCity = ADHCityGenerator::Find(GetWorld());
	}
	return CachedCity.Get();
}

TArray<FString> ADHHUD::WrapText(const FString& Text, UFont* Font, float Scale, float MaxWidth)
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float TW = 0.f, TH = 0.f;
		GetTextSize(Try, TW, TH, Font, Scale);
		if (TW > MaxWidth && !Line.IsEmpty())
		{
			Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Try;
		}
	}
	if (!Line.IsEmpty())
	{
		Lines.Add(Line);
	}
	return Lines;
}

void ADHHUD::DrawItemIcon(EDHItem Item, float CX, float CY, float Size)
{
	// drawn on a 10 x 10 grid around the center
	const float U = Size / 10.f;
	auto R = [&](float X, float Y, float BW, float BH, const FLinearColor& Col) { DrawRect(Col, CX + (X - 5.f) * U, CY + (Y - 5.f) * U, BW * U, BH * U); };
	auto D = [&](float X, float Y, float Rad, const FLinearColor& Col) { DrawDisc(FVector2D(CX + (X - 5.f) * U, CY + (Y - 5.f) * U), Rad * U, Col); };
	const FLinearColor Steel(0.62f, 0.64f, 0.68f), DarkSteel(0.3f, 0.31f, 0.34f);
	switch (Item)
	{
	case EDHItem::Ammo40mm:
		R(3.4f, 4.f, 3.2f, 4.6f, FLinearColor(0.85f, 0.65f, 0.25f));
		D(5.f, 4.f, 1.6f, FLinearColor(0.35f, 0.4f, 0.22f));
		return;
	case EDHItem::Bandage:
		R(1.5f, 3.f, 7.f, 4.f, FLinearColor(0.9f, 0.86f, 0.76f));
		R(4.4f, 3.f, 1.2f, 4.f, FLinearColor(0.72f, 0.68f, 0.58f));
		return;
	case EDHItem::Medkit:
		R(4.f, 1.6f, 2.f, 0.8f, DarkSteel);
		R(1.5f, 2.4f, 7.f, 5.8f, FLinearColor(0.9f, 0.9f, 0.88f));
		R(4.3f, 3.2f, 1.4f, 4.2f, FLinearColor(0.85f, 0.12f, 0.1f));
		R(2.9f, 4.6f, 4.2f, 1.4f, FLinearColor(0.85f, 0.12f, 0.1f));
		return;
	case EDHItem::Antibiotics:
		R(2.9f, 1.8f, 4.2f, 1.3f, FLinearColor(0.92f, 0.92f, 0.9f));
		R(3.2f, 3.1f, 3.6f, 5.6f, FLinearColor(0.95f, 0.58f, 0.18f));
		R(3.2f, 4.6f, 3.6f, 1.8f, FLinearColor(0.95f, 0.95f, 0.92f));
		return;
	case EDHItem::Food:
		R(2.5f, 2.5f, 5.f, 6.f, FLinearColor(0.6f, 0.6f, 0.62f));
		R(2.5f, 3.9f, 5.f, 2.8f, FLinearColor(0.78f, 0.3f, 0.18f));
		return;
	case EDHItem::Water:
		R(4.3f, 1.4f, 1.4f, 1.6f, FLinearColor(0.2f, 0.4f, 0.85f));
		R(3.4f, 3.f, 3.2f, 6.f, FLinearColor(0.4f, 0.65f, 0.95f, 0.9f));
		return;
	case EDHItem::Grenade:
		D(5.f, 5.8f, 2.6f, FLinearColor(0.3f, 0.38f, 0.2f));
		R(4.3f, 2.3f, 1.6f, 1.4f, Steel);
		R(5.6f, 2.4f, 2.f, 0.6f, Steel);
		return;
	case EDHItem::Claymore:
		R(2.5f, 7.f, 0.6f, 1.6f, DarkSteel);
		R(6.9f, 7.f, 0.6f, 1.6f, DarkSteel);
		R(1.8f, 3.4f, 6.4f, 3.8f, FLinearColor(0.36f, 0.41f, 0.22f));
		return;
	case EDHItem::Turret:
		R(3.f, 6.2f, 4.f, 2.4f, DarkSteel);
		R(3.8f, 3.6f, 2.6f, 2.6f, FLinearColor(0.42f, 0.44f, 0.4f));
		R(6.2f, 4.3f, 3.f, 0.8f, DarkSteel);
		return;
	case EDHItem::Scrap:
		D(5.f, 5.f, 3.2f, FLinearColor(0.52f, 0.52f, 0.55f));
		D(5.f, 5.f, 1.4f, FLinearColor(0.12f, 0.12f, 0.13f));
		R(7.3f, 2.2f, 1.6f, 1.6f, FLinearColor(0.45f, 0.3f, 0.2f));
		return;
	case EDHItem::Wood:
		R(1.5f, 2.4f, 7.f, 1.6f, FLinearColor(0.58f, 0.38f, 0.18f));
		R(1.f, 4.4f, 7.f, 1.6f, FLinearColor(0.5f, 0.32f, 0.15f));
		R(2.f, 6.4f, 7.f, 1.6f, FLinearColor(0.62f, 0.42f, 0.2f));
		return;
	case EDHItem::Fuel:
		// red jerry can
		R(2.6f, 2.6f, 4.8f, 6.2f, FLinearColor(0.75f, 0.12f, 0.08f));
		R(3.2f, 1.6f, 2.4f, 1.0f, DarkSteel);
		R(6.0f, 1.4f, 1.0f, 1.6f, Steel);
		R(3.4f, 4.2f, 3.2f, 0.5f, FLinearColor(0.55f, 0.08f, 0.05f));
		return;
	case EDHItem::Electronics:
		// green board with chips
		R(1.5f, 2.5f, 7.f, 5.f, FLinearColor(0.1f, 0.42f, 0.18f));
		R(2.4f, 3.4f, 2.f, 1.6f, FLinearColor(0.08f, 0.08f, 0.09f));
		R(5.2f, 3.2f, 1.6f, 1.6f, FLinearColor(0.08f, 0.08f, 0.09f));
		R(2.6f, 5.6f, 4.6f, 0.4f, FLinearColor(0.85f, 0.7f, 0.25f));
		R(5.6f, 5.2f, 0.4f, 1.6f, FLinearColor(0.85f, 0.7f, 0.25f));
		return;
	case EDHItem::Cloth:
		R(1.8f, 3.0f, 6.4f, 1.6f, FLinearColor(0.82f, 0.76f, 0.62f));
		R(2.2f, 4.6f, 6.0f, 1.6f, FLinearColor(0.7f, 0.64f, 0.52f));
		R(1.6f, 6.2f, 6.6f, 1.4f, FLinearColor(0.78f, 0.72f, 0.58f));
		return;
	case EDHItem::SeedCorn:
	case EDHItem::SeedTomato:
	case EDHItem::SeedPotato:
	case EDHItem::SeedBerry:
	{
		// a paper packet with the crop's color
		const FLinearColor Crop = Item == EDHItem::SeedCorn ? FLinearColor(0.95f, 0.8f, 0.2f) : Item == EDHItem::SeedTomato ? FLinearColor(0.85f, 0.15f, 0.1f)
			: Item == EDHItem::SeedPotato ? FLinearColor(0.7f, 0.55f, 0.3f) : FLinearColor(0.45f, 0.15f, 0.55f);
		R(2.4f, 1.8f, 5.2f, 6.8f, FLinearColor(0.88f, 0.84f, 0.72f));
		D(5.f, 4.4f, 1.7f, Crop);
		R(3.2f, 7.f, 3.6f, 0.6f, FLinearColor(0.2f, 0.45f, 0.15f));
		return;
	}
	case EDHItem::Molotov:
		// green bottle, rag in the neck
		R(3.4f, 4.2f, 3.2f, 5.0f, FLinearColor(0.2f, 0.42f, 0.18f, 0.95f));
		R(4.3f, 2.2f, 1.4f, 2.2f, FLinearColor(0.2f, 0.42f, 0.18f, 0.95f));
		R(4.1f, 0.8f, 1.8f, 1.6f, FLinearColor(0.85f, 0.75f, 0.55f));
		D(5.0f, 0.9f, 0.8f, FLinearColor(1.f, 0.55f, 0.15f));
		return;
	case EDHItem::Flashbang:
		R(3.3f, 2.8f, 3.4f, 5.6f, FLinearColor(0.62f, 0.64f, 0.66f));
		R(3.3f, 4.6f, 3.4f, 0.6f, FLinearColor(0.2f, 0.2f, 0.22f));
		R(3.6f, 1.8f, 2.8f, 1.0f, Steel);
		R(6.4f, 2.0f, 0.6f, 3.0f, Steel);
		return;
	case EDHItem::SmokeGrenade:
		R(3.3f, 2.8f, 3.4f, 5.6f, FLinearColor(0.32f, 0.38f, 0.26f));
		R(3.3f, 3.6f, 3.4f, 1.0f, FLinearColor(0.85f, 0.85f, 0.8f));
		R(3.6f, 1.8f, 2.8f, 1.0f, Steel);
		D(7.4f, 1.8f, 1.2f, FLinearColor(0.75f, 0.75f, 0.75f, 0.7f));
		return;
	case EDHItem::Knife:
		R(1.4f, 4.4f, 4.4f, 1.4f, FLinearColor(0.78f, 0.8f, 0.82f));
		R(5.6f, 4.2f, 0.6f, 1.8f, DarkSteel);
		R(6.2f, 4.4f, 2.6f, 1.4f, FLinearColor(0.25f, 0.18f, 0.12f));
		return;
	case EDHItem::FireAxe:
		R(4.5f, 1.2f, 1.0f, 7.6f, FLinearColor(0.55f, 0.36f, 0.18f));
		R(2.0f, 1.2f, 3.0f, 2.4f, FLinearColor(0.75f, 0.12f, 0.1f));
		R(1.4f, 1.0f, 1.0f, 2.8f, FLinearColor(0.8f, 0.8f, 0.82f));
		return;
	case EDHItem::Sledgehammer:
		R(4.5f, 3.0f, 1.0f, 5.8f, FLinearColor(0.55f, 0.36f, 0.18f));
		R(2.4f, 1.0f, 5.2f, 2.4f, DarkSteel);
		return;
	case EDHItem::Pickaxe:
		R(4.5f, 2.0f, 1.0f, 6.8f, FLinearColor(0.55f, 0.36f, 0.18f));
		R(1.2f, 1.4f, 7.6f, 1.0f, Steel);
		R(1.0f, 2.2f, 1.0f, 0.8f, Steel);
		R(8.0f, 2.2f, 1.0f, 0.8f, Steel);
		return;
	case EDHItem::RawMeat:
		D(4.4f, 5.2f, 2.8f, FLinearColor(0.72f, 0.12f, 0.12f));
		D(6.0f, 4.4f, 1.9f, FLinearColor(0.78f, 0.16f, 0.15f));
		D(4.0f, 5.6f, 0.9f, FLinearColor(0.92f, 0.85f, 0.8f));
		return;
	default:
		break;
	}
	switch (DHData::ItemCategory(Item))
	{
	case 0:
		// stock, receiver, barrel, grip, magazine
		R(0.4f, 3.7f, 2.f, 1.9f, DarkSteel);
		R(2.3f, 3.4f, 4.4f, 1.8f, Steel);
		R(6.6f, 3.9f, 3.f, 0.7f, Steel);
		R(3.f, 5.1f, 1.1f, 2.4f, DarkSteel);
		R(4.8f, 5.1f, 1.f, 2.1f, DarkSteel);
		return;
	case 1:
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = 2.f + i * 2.3f;
			R(X, 4.2f, 1.6f, 4.4f, FLinearColor(0.85f, 0.65f, 0.25f));
			D(X + 0.8f, 4.2f, 0.8f, FLinearColor(0.72f, 0.45f, 0.25f));
		}
		return;
	default:
		D(5.f, 5.f, 3.f, Steel);
		return;
	}
}

// ============================================================================
// Map drawing (canvas triangles, clipped in software for the minimap)
// ============================================================================

FVector2D ADHHUD::MapToScreen(const FVector& World) const
{
	const float RX = World.X - MapWorldCenter.X, RY = World.Y - MapWorldCenter.Y;
	const float QX = RX * MapCos - RY * MapSin, QY = RX * MapSin + RY * MapCos;
	// north (+X) is up, +Y is right
	return FVector2D(MapCenter.X + QY * MapScale, MapCenter.Y - QX * MapScale);
}

void ADHHUD::AddMapTri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
{
	FCanvasUVTri T;
	T.V0_Pos = A;
	T.V1_Pos = B;
	T.V2_Pos = C;
	T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
	T.V0_Color = T.V1_Color = T.V2_Color = Color;
	MapTris.Add(T);
}

void ADHHUD::AddMapPoly(const FVector2D* Points, int32 Num, const FLinearColor& Color)
{
	TArray<FVector2D, TInlineAllocator<16>> Poly;
	Poly.Append(Points, Num);
	if (bMapClip)
	{
		// Sutherland-Hodgman against the four edges of the minimap
		for (int32 Edge = 0; Edge < 4 && Poly.Num() >= 3; ++Edge)
		{
			auto Inside = [this, Edge](const FVector2D& V)
			{
				switch (Edge)
				{
				case 0:  return V.X >= MapClip.Min.X;
				case 1:  return V.X <= MapClip.Max.X;
				case 2:  return V.Y >= MapClip.Min.Y;
				default: return V.Y <= MapClip.Max.Y;
				}
			};
			auto Cut = [this, Edge](const FVector2D& A, const FVector2D& B)
			{
				float T;
				switch (Edge)
				{
				case 0:  T = (MapClip.Min.X - A.X) / (B.X - A.X); break;
				case 1:  T = (MapClip.Max.X - A.X) / (B.X - A.X); break;
				case 2:  T = (MapClip.Min.Y - A.Y) / (B.Y - A.Y); break;
				default: T = (MapClip.Max.Y - A.Y) / (B.Y - A.Y); break;
				}
				return A + (B - A) * T;
			};
			TArray<FVector2D, TInlineAllocator<16>> Out;
			for (int32 i = 0; i < Poly.Num(); ++i)
			{
				const FVector2D& Cur = Poly[i];
				const FVector2D& Prev = Poly[(i + Poly.Num() - 1) % Poly.Num()];
				const bool bCur = Inside(Cur), bPrev = Inside(Prev);
				if (bCur)
				{
					if (!bPrev) Out.Add(Cut(Prev, Cur));
					Out.Add(Cur);
				}
				else if (bPrev)
				{
					Out.Add(Cut(Prev, Cur));
				}
			}
			Poly = Out;
		}
	}
	for (int32 i = 1; i + 1 < Poly.Num(); ++i)
	{
		AddMapTri(Poly[0], Poly[i], Poly[i + 1], Color);
	}
}

void ADHHUD::FlushMap()
{
	if (MapTris.Num() > 0 && Canvas && Canvas->DefaultTexture)
	{
		FCanvasTriangleItem Tris(MapTris, Canvas->DefaultTexture->GetResource());
		Tris.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Tris);
	}
	MapTris.Reset();
}

void ADHHUD::DrawCityMap(const FVector2D& Center, float HalfSize, const FVector2D& WorldCenter, float WorldHalf, float Yaw, bool bClip)
{
	MapCenter = Center;
	MapWorldCenter = WorldCenter;
	MapScale = HalfSize / FMath::Max(1.f, WorldHalf);
	MapYaw = Yaw;
	const float Rad = FMath::DegreesToRadians(-Yaw);
	MapCos = FMath::Cos(Rad);
	MapSin = FMath::Sin(Rad);
	MapClip = FBox2D(Center - FVector2D(HalfSize), Center + FVector2D(HalfSize));
	bMapClip = bClip;

	const ADHCityGenerator* City = GetCity();
	if (!City || !City->IsGenerated())
	{
		return;
	}
	const float Reach = WorldHalf * 1.5f; // minimap: skip what is far off the square
	auto Rect = [&](const FVector2D& C, const FVector2D& Half, float RectYaw, const FLinearColor& Col)
	{
		if (bClip && FVector2D::Distance(C, WorldCenter) > Reach + Half.GetMax())
		{
			return;
		}
		const float R = FMath::DegreesToRadians(RectYaw);
		const float Co = FMath::Cos(R), Si = FMath::Sin(R);
		static const FVector2D Corners[4] = { FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f), FVector2D(1.f, 1.f), FVector2D(-1.f, 1.f) };
		FVector2D P[4];
		for (int32 i = 0; i < 4; ++i)
		{
			const float LX = Corners[i].X * Half.X, LY = Corners[i].Y * Half.Y;
			P[i] = MapToScreen(FVector(C.X + LX * Co - LY * Si, C.Y + LX * Si + LY * Co, 0.f));
		}
		AddMapPoly(P, 4, Col);
	};

	// streets under everything, then the blocks in their district colour
	const float Half = City->GetHalfExtent();
	Rect(FVector2D::ZeroVector, FVector2D(Half), 0.f, MapAsphalt);
	const float Pitch = City->BlockSize + City->StreetWidth;
	for (int32 bx = 0; bx < City->GridSize; ++bx)
	{
		for (int32 by = 0; by < City->GridSize; ++by)
		{
			const FVector2D BC(-Half + City->StreetWidth + bx * Pitch + City->BlockSize * 0.5f, -Half + City->StreetWidth + by * Pitch + City->BlockSize * 0.5f);
			Rect(BC, FVector2D(City->BlockSize * 0.5f), 0.f, DistrictColor(City->GetDistrict(bx, by)));
		}
	}
	// lawns and slabs first, buildings on top
	const TArray<ADHCityGenerator::FMapShape>& Shapes = City->GetMapShapes();
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const ADHCityGenerator::FMapShape& Sh : Shapes)
		{
			const bool bFlat = Sh.Kind == ADHCityGenerator::MapGreen || Sh.Kind == ADHCityGenerator::MapFrame;
			if (bFlat == (Pass == 0))
			{
				Rect(Sh.Center, Sh.Half, Sh.Yaw, ShapeColor(Sh.Kind));
			}
		}
	}
	FlushMap();
}

void ADHHUD::DrawMapArrow(const FVector2D& At, float WorldYaw, float Size, const FLinearColor& Color)
{
	const float A = FMath::DegreesToRadians(WorldYaw - MapYaw);
	const FVector2D Dir(FMath::Sin(A), -FMath::Cos(A));
	const FVector2D Side(-Dir.Y, Dir.X);
	auto Arrow = [&](float Sz, const FLinearColor& Col)
	{
		const FVector2D Tip = At + Dir * Sz;
		const FVector2D Notch = At - Dir * Sz * 0.3f;
		const FVector2D L = At - Dir * Sz * 0.75f + Side * Sz * 0.7f;
		const FVector2D R = At - Dir * Sz * 0.75f - Side * Sz * 0.7f;
		AddMapTri(Tip, L, Notch, Col);
		AddMapTri(Tip, Notch, R, Col);
	};
	Arrow(Size * 1.45f, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Arrow(Size, Color);
	FlushMap();
}

void ADHHUD::DrawMapMarkers(ADHCharacter* C, ADHGameState* GS, float S, bool bMinimap)
{
	UWorld* World = GetWorld();
	const FVector2D Ctr = MapClip.GetCenter();
	const float Edge = MapClip.GetExtent().X - 9.f * S;
	// screen position; off the square it is dropped, or pinned to the edge when bPin
	auto Place = [&](const FVector& Where, bool bPin, FVector2D& Out)
	{
		Out = MapToScreen(Where);
		const FVector2D D = Out - Ctr;
		const float M = FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y));
		if (M <= Edge)
		{
			return true;
		}
		if (!bPin)
		{
			return false;
		}
		Out = Ctr + D * (Edge / M);
		return true;
	};
	auto Badge = [&](const FVector2D& P, float R, const FLinearColor& Fill, const TCHAR* Letter)
	{
		DrawDisc(P, R + 1.5f * S, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		DrawDisc(P, R, Fill);
		if (Letter)
		{
			DrawCenteredText(Letter, P.X, P.Y, FLinearColor(0.f, 0.f, 0.f), R / 11.f);
		}
	};
	FVector2D P;

	if (!bMinimap)
	{
		// dropped gear and the bags of the fallen
		for (TActorIterator<ADHLootContainer> It(World); It; ++It)
		{
			if (It->Kind == EDHContainer::Bag && !It->bEmpty && Place(It->GetActorLocation(), false, P))
			{
				Badge(P, 5.f * S, FLinearColor(0.62f, 0.42f, 0.2f), nullptr);
			}
		}
	}
	else
	{
		// infected close by
		for (TActorIterator<ADHZombie> It(World); It; ++It)
		{
			if (!It->bDead && Place(It->GetActorLocation(), false, P))
			{
				const float R = (It->IsBoss() ? 5.5f : 3.f) * S;
				DrawDisc(P, R + 1.3f * S, FLinearColor(0.f, 0.f, 0.f, 0.8f));
				DrawDisc(P, R, It->IsBoss() ? FLinearColor(1.f, 0.2f, 0.9f) : FLinearColor(1.f, 0.12f, 0.08f));
			}
		}
	}

	// traders (a workbench stands beside each); on the minimap the nearest one waits on the edge
	const ADHTrader* Nearest = nullptr;
	float NearestDist = TNumericLimits<float>::Max();
	for (TActorIterator<ADHTrader> It(World); It; ++It)
	{
		const float Dist = FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation());
		if (Dist < NearestDist)
		{
			NearestDist = Dist;
			Nearest = *It;
		}
	}
	for (TActorIterator<ADHTrader> It(World); It; ++It)
	{
		if (Place(It->GetActorLocation(), bMinimap && *It == Nearest, P))
		{
			Badge(P, (bMinimap ? 7.f : 8.f) * S, FLinearColor(0.45f, 1.f, 0.5f), TEXT("$"));
		}
	}

	if (GS && GS->bAirdropActive && Place(FVector(GS->AirdropLocation), true, P))
	{
		const float Blink = 0.6f + 0.4f * FMath::Sin(World->GetRealTimeSeconds() * 5.f);
		DrawRing(P, 13.f * S, FLinearColor(1.f, 0.3f, 0.2f, Blink), 2.f);
		Badge(P, 7.f * S, FLinearColor(1.f, 0.35f, 0.25f), TEXT("!"));
		if (!bMinimap)
		{
			DrawCenteredText(TEXT("SUPPLY DROP"), P.X, P.Y - 24.f * S, FLinearColor(1.f, 0.45f, 0.35f), 0.95f * S);
		}
	}

	// dusk and night: where the horde comes in, a blinking red arrow (minimap: on the rim, pointing at you;
	// map: outside the city, pointing at its centre)
	if (GS && (GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde))
	{
		const ADHCityGenerator* HordeCity = GetCity();
		const float Dist = (HordeCity ? HordeCity->GetHalfExtent() : 20000.f) + 2500.f;
		const float Blink = 0.65f + 0.35f * FMath::Sin(World->GetRealTimeSeconds() * 4.f);
		for (const float Yaw : GS->HordeYaws)
		{
			const float Rad = FMath::DegreesToRadians(Yaw);
			const FVector Entry(FMath::Cos(Rad) * Dist, FMath::Sin(Rad) * Dist, 0.f);
			if (!Place(Entry, true, P))
			{
				continue;
			}
			const float Toward = bMinimap ? (C->GetActorLocation() - Entry).Rotation().Yaw : Yaw + 180.f;
			if (!bMinimap)
			{
				DrawRing(P, 26.f * S, FLinearColor(1.f, 0.15f, 0.1f, Blink), 2.5f);
			}
			DrawMapArrow(P, Toward, (bMinimap ? 8.f : 18.f) * S, FLinearColor(1.f, 0.12f, 0.08f, Blink));
			if (!bMinimap)
			{
				DrawCenteredText(TEXT("HORDE"), P.X, P.Y - 38.f * S, FLinearColor(1.f, 0.3f, 0.2f, Blink), 1.1f * S);
			}
		}
	}

	// other survivors, only close ones (it is PvP by day, the map must not give everyone away)
	for (TActorIterator<ADHCharacter> It(World); It; ++It)
	{
		if (*It == C || It->bDead || FVector::Dist2D(It->GetActorLocation(), C->GetActorLocation()) > 3500.f || !Place(It->GetActorLocation(), false, P))
		{
			continue;
		}
		DrawMapArrow(P, It->GetActorRotation().Yaw, 7.f * S, FLinearColor(0.35f, 0.85f, 1.f));
		if (!bMinimap)
		{
			const APlayerState* Other = It->GetPlayerState();
			DrawCenteredText(Other ? Other->GetPlayerName() : TEXT("Survivor"), P.X, P.Y - 20.f * S, FLinearColor(0.5f, 0.9f, 1.f), 0.9f * S);
		}
	}

	// you
	DrawMapArrow(MapToScreen(C->GetActorLocation()), C->GetControlRotation().Yaw, (bMinimap ? 9.f : 11.f) * S, FLinearColor(1.f, 0.95f, 0.75f));
}

// ============================================================================
// Minimap
// ============================================================================

void ADHHUD::DrawMinimap(ADHCharacter* C, ADHGameState* GS, float W, float H, float S)
{
	ADHCityGenerator* City = GetCity();
	if (!City || !City->IsGenerated())
	{
		return;
	}
	// top right; on phones under the weapon box and clear of the round buttons
	const float Size = (bTouchLayout ? 190.f : 250.f) * S;
	const float U = UnitS0 * FDHUserSettings::Get().ButtonScale;
	const float X0 = bTouchLayout ? W - TouchRight - 150.f * U - Size : W - 24.f * S - Size;
	const float Y0 = bTouchLayout ? 120.f * S : 24.f * S;
	MinimapRect = FBox2D(FVector2D(X0, Y0), FVector2D(X0 + Size, Y0 + Size));
	const FVector2D Center(X0 + Size * 0.5f, Y0 + Size * 0.5f);

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X0 - 3.f * S, Y0 - 3.f * S, Size + 6.f * S, Size + 6.f * S);
	DrawRect(MapGround * FLinearColor(1.f, 1.f, 1.f, 0.9f), X0, Y0, Size, Size);
	const FVector Me = C->GetActorLocation();
	const float Yaw = C->GetControlRotation().Yaw;
	DrawCityMap(Center, Size * 0.5f, FVector2D(Me.X, Me.Y), 4500.f, Yaw, true);
	DrawMapMarkers(C, GS, S, true);

	// north on the rim
	const float A = FMath::DegreesToRadians(-Yaw);
	FVector2D North(FMath::Sin(A), -FMath::Cos(A));
	North *= (Size * 0.5f - 11.f * S) / FMath::Max(FMath::Abs(North.X), FMath::Abs(North.Y));
	DrawDisc(Center + North, 9.f * S, FLinearColor(0.f, 0.f, 0.f, 0.8f));
	DrawCenteredText(TEXT("N"), Center.X + North.X, Center.Y + North.Y, FLinearColor(1.f, 0.85f, 0.4f), 0.85f * S);
	DrawFrame(X0, Y0, Size, Size, FLinearColor(1.f, 1.f, 1.f, 0.4f), 1.5f);

	DrawPanel(X0 - 3.f * S, Y0 + Size + 3.f * S, Size + 6.f * S, (bTouchLayout ? 24.f : 46.f) * S, S);
	DrawCenteredText(CellName(City, Me), Center.X, Y0 + Size + 14.f * S, FLinearColor(1.f, 1.f, 1.f, 0.9f), 0.95f * S);
	if (!bTouchLayout)
	{
		DrawCenteredText(bGamepad ? TEXT("[VIEW] map / inventory") : TEXT("[M] map   [I] inventory"), Center.X, Y0 + Size + 36.f * S, FLinearColor(0.75f, 0.75f, 0.75f, 0.8f), 0.85f * S);
	}
}

// ============================================================================
// Screen panel
// ============================================================================

void ADHHUD::DrawScreenFrame(ADHCharacter* C, float W, float H, float S, FBox2D& OutContent)
{
	EditorButtons.Reset();
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, W, H);
	// clear of the touch edge on both sides, so the panel stays centred
	const float PW = FMath::Min(1600.f * S, W - 40.f * S - 2.f * TouchRight);
	const float PH = FMath::Min(820.f * S, H - 150.f * S);
	const float PX = (W - PW) * 0.5f;
	const float PY = FMath::Max(105.f * S, (H - PH) * 0.5f + 20.f * S);
	DrawRect(FLinearColor(0.02f, 0.02f, 0.025f, 0.9f), PX, PY, PW, PH);
	DrawRect(ScrAccent, PX, PY, PW, 4.f * S);
	ScreenBottom = PY + PH;

	const ADHCharacter::EDHScreen Page = C->GetScreen();
	const float TW = 230.f * S, TH = 48.f * S;
	const float TY = PY + 16.f * S;
	float TX = PX + 20.f * S;
	auto Tab = [&](const FString& Label, bool bActive, const TCHAR* Action)
	{
		DrawRect(bActive ? FLinearColor(0.85f, 0.55f, 0.15f, 0.9f) : FLinearColor(1.f, 1.f, 1.f, 0.08f), TX, TY, TW, TH);
		DrawCenteredText(Label, TX + TW * 0.5f, TY + TH * 0.5f, bActive ? FLinearColor::White : FLinearColor(0.75f, 0.75f, 0.75f), 1.3f * S);
		AddEditorButton(Action, TX, TY, TW, TH);
		TX += TW + 10.f * S;
	};
	if (C->GetOpenChest())
	{
		Tab(TEXT("CHEST"), Page == ADHCharacter::EDHScreen::Chest, TEXT("ScrTabChest"));
	}
	Tab(bGamepad ? FString(TEXT("INVENTORY")) : Key(TEXT("I")) + TEXT("INVENTORY"), Page == ADHCharacter::EDHScreen::Inventory, TEXT("ScrTabInv"));
	Tab(bGamepad ? FString(TEXT("CRAFT")) : Key(TEXT("K")) + TEXT("CRAFT"), Page == ADHCharacter::EDHScreen::Craft, TEXT("ScrTabCraft"));
	Tab(bGamepad ? FString(TEXT("MAP")) : Key(TEXT("M")) + TEXT("MAP"), Page == ADHCharacter::EDHScreen::Map, TEXT("ScrTabMap"));
	if (bGamepad)
	{
		DrawText(TEXT("[LB] [RB] switch"), FLinearColor(0.75f, 0.75f, 0.75f), TX + 6.f * S, TY + 13.f * S, GEngine->GetSmallFont(), 1.05f * S);
	}
	const float CW = 210.f * S;
	const float CX = PX + PW - CW - 20.f * S;
	DrawRect(FLinearColor(0.3f, 0.3f, 0.32f, 0.95f), CX, TY, CW, TH);
	DrawCenteredText(Key(TEXT("TAB")) + TEXT("CLOSE"), CX + CW * 0.5f, TY + TH * 0.5f, FLinearColor::White, 1.3f * S);
	AddEditorButton(TEXT("ScrClose"), CX, TY, CW, TH);

	OutContent = FBox2D(FVector2D(PX + 20.f * S, TY + TH + 20.f * S), FVector2D(PX + PW - 20.f * S, PY + PH - 44.f * S));
}

// ============================================================================
// Inventory
// ============================================================================

void ADHHUD::DrawInventoryScreen(ADHCharacter* C, float W, float H, float S)
{
	FBox2D Box;
	DrawScreenFrame(C, W, H, S, Box);
	UFont* Small = GEngine->GetSmallFont();
	UFont* Medium = GEngine->GetMediumFont();
	const UDHInventoryComponent* Inv = C->Inventory;
	const UDHSurvivalComponent* V = C->Survival;
	const float Top = Box.Min.Y, Bottom = Box.Max.Y;
	const FLinearColor Dim(0.75f, 0.75f, 0.75f);
	float TW = 0.f, TH = 0.f;

	// ---- left: the two weapon slots, gear on you, condition ----
	const float LX = Box.Min.X, LW = 370.f * S;
	float Y = Top;
	DrawText(TEXT("EQUIPPED"), FLinearColor(0.95f, 0.7f, 0.3f), LX, Y, Medium, 1.2f * S);
	Y += 32.f * S;
	for (int32 i = 0; i < 2; ++i)
	{
		const EDHWeaponId Id = C->Slots[i];
		const bool bActive = C->ActiveSlot == i;
		const float CardH = 84.f * S;
		DrawRect(bActive ? FLinearColor(0.85f, 0.55f, 0.15f, 0.2f) : FLinearColor(1.f, 1.f, 1.f, 0.05f), LX, Y, LW, CardH);
		if (bActive)
		{
			DrawRect(ScrAccent, LX, Y, 4.f * S, CardH);
		}
		DrawText(FString::FromInt(i + 1), Dim, LX + 14.f * S, Y + 8.f * S, Medium, 1.1f * S);
		if (Id == EDHWeaponId::None)
		{
			DrawText(TEXT("empty slot"), FLinearColor(0.5f, 0.5f, 0.5f), LX + 42.f * S, Y + 28.f * S, Medium, 1.1f * S);
		}
		else
		{
			const FDHWeaponDef& Wd = DHData::GetWeapon(Id);
			const uint8 Tier = C->Mods[i].Tier;
			FString Name = FString(Wd.Name).ToUpper();
			if (Tier > 0)
			{
				Name += TEXT("  ") + DHData::TierName(Tier).ToUpper();
			}
			DrawText(Name, Tier > 0 ? FLinearColor(1.f, 0.85f, 0.35f) : FLinearColor::White, LX + 42.f * S, Y + 8.f * S, Medium, 1.2f * S);
			DrawText(FString::Printf(TEXT("%d / %d  %s"), C->MagAmmo[i], Inv->GetCount(Wd.AmmoItem), *DHData::ItemName(Wd.AmmoItem)), Dim, LX + 42.f * S, Y + 44.f * S, Small, 1.1f * S);
			DrawItemIcon(DHData::ItemFromWeapon(Id), LX + LW - 48.f * S, Y + CardH * 0.5f, 62.f * S);
		}
		Y += CardH + 8.f * S;
	}
	Y += 10.f * S;
	DrawText(TEXT("ON YOU"), FLinearColor(0.95f, 0.7f, 0.3f), LX, Y, Medium, 1.2f * S);
	Y += 32.f * S;
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	TArray<FString> Gear;
	Gear.Add(FString::Printf(TEXT("Frag grenades  %d"), Inv->GetCount(EDHItem::Grenade)));
	for (EDHItem T : { EDHItem::Molotov, EDHItem::Flashbang, EDHItem::SmokeGrenade })
	{
		if (Inv->GetCount(T) > 0) Gear.Add(FString::Printf(TEXT("%ss  %d"), *DHData::ItemName(T), Inv->GetCount(T)));
	}
	Gear.Add(FString::Printf(TEXT("Throws: %s   Melee: %s"), *DHData::ItemName(C->GetThrowable()), C->GetMeleeItem() != EDHItem::None ? *DHData::ItemName(C->GetMeleeItem()) : TEXT("rifle butt")));
	if (Inv->GetCount(EDHItem::Ammo40mm) > 0) Gear.Add(FString::Printf(TEXT("40mm grenades  %d"), Inv->GetCount(EDHItem::Ammo40mm)));
	Gear.Add(FString::Printf(TEXT("Armor  %d"), FMath::CeilToInt(V->Armor)));
	if (PS) Gear.Add(FString::Printf(TEXT("Cash  $%d"), PS->Cash));
	for (const FString& G : Gear)
	{
		DrawText(G, FLinearColor(0.9f, 0.9f, 0.9f), LX + 4.f * S, Y, Small, 1.15f * S);
		Y += 24.f * S;
	}
	Y += 12.f * S;
	DrawText(TEXT("CONDITION"), FLinearColor(0.95f, 0.7f, 0.3f), LX, Y, Medium, 1.2f * S);
	Y += 32.f * S;
	const float BarH = 22.f * S, BarGap = 27.f * S;
	DrawBar(LX, Y, LW, BarH, V->Health / FMath::Max(1.f, V->MaxHealthRep), FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S * 0.9f); Y += BarGap;
	DrawBar(LX, Y, LW, BarH, V->Hunger / 100.f, FLinearColor(0.75f, 0.5f, 0.1f), TEXT("FOOD"), S * 0.9f); Y += BarGap;
	DrawBar(LX, Y, LW, BarH, V->Thirst / 100.f, FLinearColor(0.15f, 0.45f, 0.85f), TEXT("WATER"), S * 0.9f); Y += BarGap;
	FString Status;
	if (V->bBleeding) Status += TEXT("BLEEDING   ");
	if (V->bInfected) Status += TEXT("INFECTED");
	if (!Status.IsEmpty() && Y < Bottom - 20.f * S)
	{
		DrawText(Status, FLinearColor(1.f, 0.3f, 0.2f), LX, Y + 4.f * S, Medium, 1.1f * S);
	}

	// ---- middle: the backpack grid ----
	const TArray<FDHItemStack> List = C->GetInventoryList();
	const float DW = 400.f * S;
	const float GX = LX + LW + 26.f * S;
	const float GW = Box.Max.X - DW - 26.f * S - GX;
	int32 Total = 0;
	for (const FDHItemStack& St : List)
	{
		Total += St.Count;
	}
	DrawText(FString::Printf(TEXT("BACKPACK   %d kinds, %d things"), List.Num(), Total), FLinearColor(0.95f, 0.7f, 0.3f), GX, Top, Medium, 1.2f * S);
	const float GridTop = Top + 34.f * S;
	const int32 Cols = ADHCharacter::InventoryColumns;
	const float Gap = 10.f * S;
	const float TileW = (GW - Gap * (Cols - 1)) / Cols;
	const float TileH = FMath::Min(TileW * 0.85f, 132.f * S);
	const int32 VisRows = FMath::Max(1, FMath::FloorToInt((Bottom - GridTop + Gap) / (TileH + Gap)));
	const int32 Cursor = FMath::Clamp(C->GetInventoryCursor(), 0, FMath::Max(0, List.Num() - 1));
	const int32 CursorRow = Cursor / Cols;
	if (CursorRow < InvScroll) InvScroll = CursorRow;
	if (CursorRow >= InvScroll + VisRows) InvScroll = CursorRow - VisRows + 1;
	InvScroll = FMath::Clamp(InvScroll, 0, FMath::Max(0, (List.Num() - 1) / Cols - VisRows + 1));
	if (List.Num() == 0)
	{
		DrawText(TEXT("Empty - search crates, car trunks and the houses"), Dim, GX, GridTop + 10.f * S, Medium, 1.1f * S);
	}
	for (int32 i = InvScroll * Cols; i < List.Num() && i < (InvScroll + VisRows) * Cols; ++i)
	{
		const int32 Row = i / Cols - InvScroll, Col = i % Cols;
		const float X = GX + Col * (TileW + Gap), TY = GridTop + Row * (TileH + Gap);
		const FDHItemStack& St = List[i];
		const int32 Cat = DHData::ItemCategory(St.Item);
		const bool bSel = i == Cursor;
		DrawRect(bSel ? FLinearColor(0.85f, 0.55f, 0.15f, 0.26f) : FLinearColor(1.f, 1.f, 1.f, 0.06f), X, TY, TileW, TileH);
		DrawRect(ItemCategoryColor(Cat), X, TY, TileW, 4.f * S);
		if (bSel)
		{
			DrawFrame(X, TY, TileW, TileH, ScrAccent, 2.f);
		}
		DrawItemIcon(St.Item, X + TileW * 0.5f, TY + TileH * 0.44f, FMath::Min(TileW, TileH) * 0.5f);
		// name along the bottom, shrunk to fit
		const FString Name = DHData::ItemName(St.Item);
		float NameScale = 1.0f * S;
		GetTextSize(Name, TW, TH, Small, NameScale);
		if (TW > TileW - 14.f * S)
		{
			NameScale *= (TileW - 14.f * S) / TW;
		}
		DrawText(Name, FLinearColor(0.92f, 0.92f, 0.92f), X + 7.f * S, TY + TileH - 22.f * S, Small, NameScale);
		if (Cat != 0 || St.Count > 1)
		{
			const FString Num = FString::Printf(TEXT("x%d"), St.Count);
			GetTextSize(Num, TW, TH, Medium, 1.1f * S);
			DrawText(Num, FLinearColor::White, X + TileW - TW - 8.f * S, TY + 8.f * S, Medium, 1.1f * S);
		}
		AddEditorButton(*FString::Printf(TEXT("ScrItem%d"), i), X, TY, TileW, TileH);
	}
	if (InvScroll > 0)
	{
		DrawCenteredText(TEXT("more above"), GX + GW * 0.5f, GridTop - 6.f * S, Dim, 0.85f * S);
	}
	if ((InvScroll + VisRows) * Cols < List.Num())
	{
		DrawCenteredText(TEXT("more below"), GX + GW * 0.5f, Bottom + 8.f * S, Dim, 0.85f * S);
	}

	// ---- right: the selected item ----
	const float DX = Box.Max.X - DW;
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.04f), DX, Top, DW, Bottom - Top);
	if (List.IsValidIndex(Cursor))
	{
		const FDHItemStack& St = List[Cursor];
		const int32 Cat = DHData::ItemCategory(St.Item);
		float DY = Top + 18.f * S;
		DrawItemIcon(St.Item, DX + DW * 0.5f, DY + 56.f * S, 112.f * S);
		DY += 128.f * S;
		DrawCenteredText(DHData::ItemName(St.Item).ToUpper(), DX + DW * 0.5f, DY, FLinearColor::White, 1.5f * S);
		DY += 34.f * S;
		DrawCenteredText(FString::Printf(TEXT("%s   x%d"), ItemCategoryName(Cat), St.Count), DX + DW * 0.5f, DY, ItemCategoryColor(Cat), 1.05f * S);
		DY += 34.f * S;
		for (const FString& Line : WrapText(DHData::ItemInfo(St.Item), Small, 1.15f * S, DW - 40.f * S))
		{
			DrawText(Line, FLinearColor(0.85f, 0.85f, 0.8f), DX + 20.f * S, DY, Small, 1.15f * S);
			DY += 24.f * S;
		}
		if (Cat == 0 && DHData::IsMelee(St.Item))
		{
			DY += 8.f * S;
			DrawText(C->GetMeleeItem() == St.Item ? TEXT("Equipped - the melee key swings it") : TEXT("Equip it to swing it with the melee key"), Dim, DX + 20.f * S, DY, Small, 1.1f * S);
		}
		else if (Cat == 0)
		{
			const FDHWeaponDef& Wd = DHData::GetWeapon(DHData::WeaponFromItem(St.Item));
			DY += 8.f * S;
			DrawText(FString::Printf(TEXT("You carry %d %s for it"), Inv->GetCount(Wd.AmmoItem), *DHData::ItemName(Wd.AmmoItem)), Dim, DX + 20.f * S, DY, Small, 1.1f * S);
			DY += 24.f * S;
			DrawText(TEXT("Equipping puts it in an empty slot or swaps it with the gun in your hands"), FLinearColor(0.6f, 0.6f, 0.6f), DX + 20.f * S, DY, Small, 0.9f * S);
		}

		// actions
		const bool bDeploy = St.Item == EDHItem::Claymore || St.Item == EDHItem::Turret;
		const FString Primary = DHData::IsMelee(St.Item) && C->GetMeleeItem() == St.Item ? TEXT("PUT AWAY") : Cat == 0 ? TEXT("EQUIP") : (Cat == 2 || Cat == 3) ? TEXT("USE")
			: bDeploy ? TEXT("PLACE") : DHData::IsThrowable(St.Item) ? (C->GetThrowable() == St.Item ? TEXT("SELECTED") : TEXT("SELECT")) : FString();
		const float BH = 54.f * S, BW = (DW - 52.f * S) * 0.5f;
		const float BY = Bottom - BH - 16.f * S;
		if (!Primary.IsEmpty())
		{
			DrawRect(FLinearColor(0.2f, 0.55f, 0.2f, 0.95f), DX + 20.f * S, BY, BW, BH);
			DrawCenteredText((bGamepad ? FString(TEXT("[A] ")) : Key(TEXT("F"))) + Primary, DX + 20.f * S + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
			AddEditorButton(TEXT("ScrUse"), DX + 20.f * S, BY, BW, BH);
		}
		DrawRect(FLinearColor(0.45f, 0.18f, 0.15f, 0.95f), DX + 32.f * S + BW, BY, BW, BH);
		DrawCenteredText(Key(TEXT("R")) + TEXT("DROP"), DX + 32.f * S + BW * 1.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
		AddEditorButton(TEXT("ScrDrop"), DX + 32.f * S + BW, BY, BW, BH);
	}

	const FString Hint = bTouchLayout ? FString(TEXT("Tap an item to pick it, tap it again to use it. DROP leaves the stack in a backpack at your feet."))
		: bGamepad ? FString(TEXT("[L-STICK] pick   [A] use / equip   [X] drop   [LB/RB] map   [B] close"))
		: FString(TEXT("[W/A/S/D] pick   [F] use / equip   [R] drop   [M] map   [TAB] close   - or click"));
	DrawCenteredText(Hint, Box.GetCenter().X, Bottom + 26.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.05f * S);
}

// ============================================================================
// Craft
// ============================================================================

void ADHHUD::DrawCraftScreen(ADHCharacter* C, float W, float H, float S)
{
	FBox2D Box;
	DrawScreenFrame(C, W, H, S, Box);
	UFont* Small = GEngine->GetSmallFont();
	UFont* Medium = GEngine->GetMediumFont();
	const UDHInventoryComponent* Inv = C->Inventory;
	const float Top = Box.Min.Y, Bottom = Box.Max.Y;
	const FLinearColor Dim(0.7f, 0.7f, 0.7f);
	const int32 Num = DHData::NumRecipes();
	const int32 Cursor = FMath::Clamp(C->GetCraftCursor(), 0, Num - 1);
	const bool bBench = ADHWorkbench::IsNearAny(GetWorld(), C->GetActorLocation());

	// ---- left: the recipes ----
	const float DW = 470.f * S;
	const float LX = Box.Min.X, LW = Box.Max.X - DW - 26.f * S - LX;
	DrawText(bBench ? TEXT("RECIPES   - workbench close by") : TEXT("RECIPES   - most need a workbench (town or build one)"), FLinearColor(0.95f, 0.7f, 0.3f), LX, Top, Medium, 1.2f * S);
	const float RowH = 52.f * S, ListTop = Top + 36.f * S;
	const int32 VisRows = FMath::Max(1, FMath::FloorToInt((Bottom - ListTop) / RowH));
	if (Cursor < CraftScroll) CraftScroll = Cursor;
	if (Cursor >= CraftScroll + VisRows) CraftScroll = Cursor - VisRows + 1;
	CraftScroll = FMath::Clamp(CraftScroll, 0, FMath::Max(0, Num - VisRows));
	for (int32 i = CraftScroll; i < Num && i < CraftScroll + VisRows; ++i)
	{
		const FDHRecipeDef& R = DHData::GetRecipe(i);
		const float Y = ListTop + (i - CraftScroll) * RowH;
		const bool bSel = i == Cursor;
		const bool bCan = C->CanCraft(i);
		DrawRect(bSel ? FLinearColor(0.85f, 0.55f, 0.15f, 0.26f) : FLinearColor(1.f, 1.f, 1.f, 0.05f), LX, Y, LW, RowH - 6.f * S);
		if (bSel)
		{
			DrawFrame(LX, Y, LW, RowH - 6.f * S, ScrAccent, 2.f);
		}
		DrawItemIcon(R.Out, LX + 26.f * S, Y + (RowH - 6.f * S) * 0.5f, 36.f * S);
		DrawText(R.Name, bCan ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f), LX + 54.f * S, Y + 6.f * S, Medium, 1.05f * S);
		TArray<FString> Parts;
		for (int32 k = 0; k < 3; ++k)
		{
			if (R.In[k] != EDHItem::None)
			{
				Parts.Add(FString::Printf(TEXT("%d %s"), R.InCount[k], *DHData::ItemName(R.In[k])));
			}
		}
		const FString Needs = FString::Join(Parts, TEXT(" + ")) + (R.bBench ? TEXT("   [bench]") : TEXT(""));
		float TW = 0.f, TH = 0.f;
		GetTextSize(Needs, TW, TH, Small, 1.0f * S);
		DrawText(Needs, bCan ? FLinearColor(0.6f, 1.f, 0.6f) : FLinearColor(1.f, 0.55f, 0.45f), LX + LW - TW - 14.f * S, Y + 12.f * S, Small, 1.0f * S);
		AddEditorButton(*FString::Printf(TEXT("ScrRecipe%d"), i), LX, Y, LW, RowH - 6.f * S);
	}

	// ---- right: the selected recipe ----
	const float DX = Box.Max.X - DW;
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.04f), DX, Top, DW, Bottom - Top);
	const FDHRecipeDef& R = DHData::GetRecipe(Cursor);
	float DY = Top + 18.f * S;
	DrawItemIcon(R.Out, DX + DW * 0.5f, DY + 56.f * S, 112.f * S);
	DY += 128.f * S;
	DrawCenteredText(FString(R.Name).ToUpper(), DX + DW * 0.5f, DY, FLinearColor::White, 1.5f * S);
	DY += 30.f * S;
	for (const FString& Line : WrapText(DHData::ItemInfo(R.Out), Small, 1.05f * S, DW - 40.f * S))
	{
		DrawText(Line, FLinearColor(0.85f, 0.85f, 0.8f), DX + 20.f * S, DY, Small, 1.05f * S);
		DY += 22.f * S;
	}
	DY += 12.f * S;
	DrawText(TEXT("NEEDS"), FLinearColor(0.95f, 0.7f, 0.3f), DX + 20.f * S, DY, Medium, 1.1f * S);
	DY += 30.f * S;
	for (int32 k = 0; k < 3; ++k)
	{
		if (R.In[k] == EDHItem::None)
		{
			continue;
		}
		const int32 Have = Inv->GetCount(R.In[k]);
		DrawItemIcon(R.In[k], DX + 36.f * S, DY + 12.f * S, 30.f * S);
		DrawText(FString::Printf(TEXT("%s   %d / %d"), *DHData::ItemName(R.In[k]), Have, R.InCount[k]), Have >= R.InCount[k] ? FLinearColor(0.6f, 1.f, 0.6f) : FLinearColor(1.f, 0.5f, 0.4f), DX + 62.f * S, DY, Small, 1.15f * S);
		DY += 34.f * S;
	}
	if (R.bBench)
	{
		DrawText(bBench ? TEXT("Workbench   close by") : TEXT("Workbench   go to one"), bBench ? FLinearColor(0.6f, 1.f, 0.6f) : FLinearColor(1.f, 0.5f, 0.4f), DX + 62.f * S, DY, Small, 1.15f * S);
	}
	const float BH = 54.f * S, BW = DW - 40.f * S;
	const float BY = Bottom - BH - 16.f * S;
	const bool bCan = C->CanCraft(Cursor);
	DrawRect(bCan ? FLinearColor(0.2f, 0.55f, 0.2f, 0.95f) : FLinearColor(0.3f, 0.3f, 0.3f, 0.95f), DX + 20.f * S, BY, BW, BH);
	DrawCenteredText((bGamepad ? FString(TEXT("[A] ")) : Key(TEXT("F"))) + FString::Printf(TEXT("CRAFT  (+%d %s)"), R.OutCount, *DHData::ItemName(R.Out)), DX + 20.f * S + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.25f * S);
	AddEditorButton(TEXT("ScrUse"), DX + 20.f * S, BY, BW, BH);

	const FString Hint = bTouchLayout ? FString(TEXT("Tap a recipe to pick it, tap it again to craft."))
		: bGamepad ? FString(TEXT("[L-STICK] pick   [A] craft   [LB/RB] tabs   [B] close"))
		: FString(TEXT("[W/S] pick   [F] craft   [I] inventory   [M] map   [TAB] close   - or click"));
	DrawCenteredText(Hint, Box.GetCenter().X, Bottom + 26.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.05f * S);
}

// ============================================================================
// Chest
// ============================================================================

void ADHHUD::DrawStackColumn(const TArray<FDHItemStack>& List, int32 Selected, bool bActive, const TCHAR* ButtonPrefix, float X, float Y, float CW, float Bottom, float S, int32& Scroll)
{
	UFont* Medium = GEngine->GetMediumFont();
	const float RowH = 50.f * S;
	const int32 VisRows = FMath::Max(1, FMath::FloorToInt((Bottom - Y) / RowH));
	if (Selected < Scroll) Scroll = Selected;
	if (Selected >= Scroll + VisRows) Scroll = Selected - VisRows + 1;
	Scroll = FMath::Clamp(Scroll, 0, FMath::Max(0, List.Num() - VisRows));
	if (List.Num() == 0)
	{
		DrawText(TEXT("empty"), FLinearColor(0.55f, 0.55f, 0.55f), X + 10.f * S, Y + 10.f * S, Medium, 1.05f * S);
	}
	for (int32 i = Scroll; i < List.Num() && i < Scroll + VisRows; ++i)
	{
		const FDHItemStack& St = List[i];
		const float RY = Y + (i - Scroll) * RowH;
		const bool bSel = bActive && i == Selected;
		DrawRect(bSel ? FLinearColor(0.85f, 0.55f, 0.15f, 0.26f) : FLinearColor(1.f, 1.f, 1.f, 0.05f), X, RY, CW, RowH - 6.f * S);
		DrawRect(ItemCategoryColor(DHData::ItemCategory(St.Item)), X, RY, 4.f * S, RowH - 6.f * S);
		if (bSel)
		{
			DrawFrame(X, RY, CW, RowH - 6.f * S, ScrAccent, 2.f);
		}
		DrawItemIcon(St.Item, X + 30.f * S, RY + (RowH - 6.f * S) * 0.5f, 34.f * S);
		DrawText(DHData::ItemName(St.Item), FLinearColor(0.92f, 0.92f, 0.92f), X + 58.f * S, RY + 8.f * S, Medium, 1.05f * S);
		const FString Num = FString::Printf(TEXT("x%d"), St.Count);
		float TW = 0.f, TH = 0.f;
		GetTextSize(Num, TW, TH, Medium, 1.05f * S);
		DrawText(Num, FLinearColor::White, X + CW - TW - 12.f * S, RY + 8.f * S, Medium, 1.05f * S);
		AddEditorButton(*FString::Printf(TEXT("%s%d"), ButtonPrefix, i), X, RY, CW, RowH - 6.f * S);
	}
	// how much is scrolled out of view above and below
	UFont* Small = GEngine->GetSmallFont();
	if (Scroll > 0)
	{
		const FString Up = FString::Printf(TEXT("^ %d more"), Scroll);
		DrawText(Up, FLinearColor(0.7f, 0.7f, 0.7f), X + CW - 90.f * S, Y - 16.f * S, Small, 1.f * S);
	}
	const int32 Below = List.Num() - (Scroll + VisRows);
	if (Below > 0)
	{
		const FString Down = FString::Printf(TEXT("v %d more"), Below);
		DrawText(Down, FLinearColor(0.7f, 0.7f, 0.7f), X + CW - 90.f * S, Y + VisRows * RowH - 4.f * S, Small, 1.f * S);
	}
}

void ADHHUD::DrawChestScreen(ADHCharacter* C, float W, float H, float S)
{
	FBox2D Box;
	DrawScreenFrame(C, W, H, S, Box);
	UFont* Medium = GEngine->GetMediumFont();
	const float Top = Box.Min.Y, Bottom = Box.Max.Y;
	const float Gap = 40.f * S;
	const float CW = (Box.GetSize().X - Gap) * 0.5f;
	const TArray<FDHItemStack> Bag = C->GetInventoryList();
	const TArray<FDHItemStack> Box2 = C->GetStashList();
	const bool bChest = C->IsChestSide();
	DrawText(TEXT("BACKPACK"), !bChest ? FLinearColor(0.95f, 0.7f, 0.3f) : FLinearColor(0.7f, 0.7f, 0.7f), Box.Min.X, Top, Medium, 1.2f * S);
	DrawText(FString::Printf(TEXT("CHEST   %d / %d kinds"), Box2.Num(), ADHBuildable::StashKinds), bChest ? FLinearColor(0.95f, 0.7f, 0.3f) : FLinearColor(0.7f, 0.7f, 0.7f), Box.Min.X + CW + Gap, Top, Medium, 1.2f * S);
	const float ListTop = Top + 36.f * S, ListBottom = Bottom - 76.f * S;
	DrawStackColumn(Bag, C->GetChestCursor(), !bChest, TEXT("ScrBag"), Box.Min.X, ListTop, CW, ListBottom, S, BagScroll);
	DrawStackColumn(Box2, C->GetChestCursor(), bChest, TEXT("ScrBox"), Box.Min.X + CW + Gap, ListTop, CW, ListBottom, S, BoxScroll);
	DrawCenteredText(bChest ? TEXT("<<") : TEXT(">>"), Box.Min.X + CW + Gap * 0.5f, (ListTop + ListBottom) * 0.5f, ScrAccent, 1.6f * S);

	const float BH = 54.f * S, BW = 420.f * S;
	const float BX = Box.GetCenter().X - BW * 0.5f, BY = Bottom - BH - 10.f * S;
	DrawRect(FLinearColor(0.2f, 0.55f, 0.2f, 0.95f), BX, BY, BW, BH);
	DrawCenteredText((bGamepad ? FString(TEXT("[A] ")) : Key(TEXT("F"))) + (bChest ? TEXT("TAKE THE STACK") : TEXT("STORE THE STACK")), BX + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.25f * S);
	AddEditorButton(TEXT("ScrUse"), BX, BY, BW, BH);

	const FString Hint = bTouchLayout ? FString(TEXT("Tap a stack to pick it, tap it again to move it."))
		: bGamepad ? FString(TEXT("[L-STICK] pick, left / right switches side   [A] move   [B] close"))
		: FString(TEXT("[W/S] pick   [A/D] switch side   [F] move   [TAB] close   - or click twice"));
	DrawCenteredText(Hint, Box.GetCenter().X, Bottom + 26.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.05f * S);
}

// ============================================================================
// Map
// ============================================================================

void ADHHUD::DrawMapScreen(ADHCharacter* C, ADHGameState* GS, float W, float H, float S)
{
	FBox2D Box;
	DrawScreenFrame(C, W, H, S, Box);
	UFont* Small = GEngine->GetSmallFont();
	UFont* Medium = GEngine->GetMediumFont();
	const float Label = 28.f * S;
	const float MS = FMath::Min(Box.GetSize().Y - Label, Box.GetSize().X * 0.62f);
	const float MX = Box.Min.X + Label, MY = Box.Min.Y + Label;
	DrawRect(MapGround, MX, MY, MS, MS);

	ADHCityGenerator* City = GetCity();
	if (!City || !City->IsGenerated())
	{
		DrawCenteredText(TEXT("No map of this place"), MX + MS * 0.5f, MY + MS * 0.5f, FLinearColor::White, 1.3f * S);
		return;
	}
	const float Half = City->GetHalfExtent();
	DrawCityMap(FVector2D(MX + MS * 0.5f, MY + MS * 0.5f), MS * 0.5f, FVector2D::ZeroVector, Half + 1200.f, 0.f, false);
	DrawFrame(MX, MY, MS, MS, FLinearColor(1.f, 1.f, 1.f, 0.35f), 1.5f);

	// grid: letters across, numbers down (as in "D4" under the minimap)
	const float Pitch = City->BlockSize + City->StreetWidth;
	const int32 N = City->GridSize;
	for (int32 k = 0; k < N; ++k)
	{
		const float Mid = -Half + City->StreetWidth + k * Pitch + City->BlockSize * 0.5f;
		const FVector2D ColAt = MapToScreen(FVector(0.f, Mid, 0.f));
		const FVector2D RowAt = MapToScreen(FVector(Mid, 0.f, 0.f));
		DrawCenteredText(FString::Chr(TCHAR('A' + k)), ColAt.X, MY - Label * 0.5f, FLinearColor(0.8f, 0.8f, 0.8f), 1.05f * S);
		DrawCenteredText(FString::FromInt(N - k), MX - Label * 0.5f, RowAt.Y, FLinearColor(0.8f, 0.8f, 0.8f), 1.05f * S);
	}
	// district names (downtown once, the houses need none)
	bool bDowntown = false;
	TSet<uint8> Present;
	for (int32 bx = 0; bx < N; ++bx)
	{
		for (int32 by = 0; by < N; ++by)
		{
			const EDistrict D = City->GetDistrict(bx, by);
			Present.Add((uint8)D);
			if (D == EDistrict::Residential || (D == EDistrict::Downtown && bDowntown))
			{
				continue;
			}
			bDowntown |= D == EDistrict::Downtown;
			const FVector2D P = MapToScreen(FVector(-Half + City->StreetWidth + bx * Pitch + City->BlockSize * 0.5f, -Half + City->StreetWidth + by * Pitch + City->BlockSize * 0.5f, 0.f));
			DrawCenteredText(DistrictName(D), P.X + 1.f, P.Y + 1.f, FLinearColor(0.f, 0.f, 0.f, 0.8f), 0.8f * S);
			DrawCenteredText(DistrictName(D), P.X, P.Y, FLinearColor(1.f, 1.f, 1.f, 0.85f), 0.8f * S);
		}
	}
	DrawMapMarkers(C, GS, S, false);

	// ---- legend ----
	const float LX = MX + MS + 36.f * S;
	float LY = Box.Min.Y;
	DrawText(TEXT("YOU ARE IN"), FLinearColor(0.75f, 0.75f, 0.75f), LX, LY, Small, 1.05f * S);
	LY += 22.f * S;
	DrawText(CellName(City, C->GetActorLocation()), FLinearColor::White, LX, LY, Medium, 1.5f * S);
	LY += 52.f * S;
	DrawText(TEXT("DISTRICTS"), FLinearColor(0.95f, 0.7f, 0.3f), LX, LY, Medium, 1.15f * S);
	LY += 30.f * S;
	static const EDistrict Order[] = { EDistrict::Military, EDistrict::Downtown, EDistrict::Residential, EDistrict::Hospital, EDistrict::Police, EDistrict::Shops,
		EDistrict::GasStation, EDistrict::Industrial, EDistrict::Construction, EDistrict::Park };
	static const TCHAR* Notes[] = { TEXT("best loot, armory bench"), TEXT("towers, stairs to the roof"), TEXT("walk-in houses, crates inside"), TEXT("3 floors of medical boxes"),
		TEXT("lockers: pistols, shotguns"), TEXT("food shelves, pharmacy, guns"), TEXT("fuel drums, bench"), TEXT("containers, warehouse"), TEXT("open frames, scaffolds"), TEXT("open ground") };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Order); ++i)
	{
		if (!Present.Contains((uint8)Order[i]))
		{
			continue;
		}
		DrawRect(DistrictColor(Order[i]), LX, LY + 3.f * S, 24.f * S, 16.f * S);
		DrawFrame(LX, LY + 3.f * S, 24.f * S, 16.f * S, FLinearColor(1.f, 1.f, 1.f, 0.3f), 1.f);
		DrawText(DistrictName(Order[i]), FLinearColor(0.92f, 0.92f, 0.92f), LX + 34.f * S, LY, Small, 1.1f * S);
		DrawText(Notes[i], FLinearColor(0.6f, 0.6f, 0.6f), LX + 210.f * S, LY, Small, 1.f * S);
		LY += 25.f * S;
	}
	LY += 14.f * S;
	DrawText(TEXT("MARKERS"), FLinearColor(0.95f, 0.7f, 0.3f), LX, LY, Medium, 1.15f * S);
	LY += 32.f * S;
	auto Row = [&](const FString& Text)
	{
		DrawText(Text, FLinearColor(0.92f, 0.92f, 0.92f), LX + 34.f * S, LY - 9.f * S, Small, 1.1f * S);
		LY += 27.f * S;
	};
	MapYaw = 0.f;
	DrawMapArrow(FVector2D(LX + 12.f * S, LY), 0.f, 10.f * S, FLinearColor(1.f, 0.95f, 0.75f));
	Row(TEXT("You"));
	DrawMapArrow(FVector2D(LX + 12.f * S, LY), 0.f, 7.f * S, FLinearColor(0.35f, 0.85f, 1.f));
	Row(TEXT("Survivor close by"));
	DrawDisc(FVector2D(LX + 12.f * S, LY), 9.5f * S, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	DrawDisc(FVector2D(LX + 12.f * S, LY), 8.f * S, FLinearColor(0.45f, 1.f, 0.5f));
	DrawCenteredText(TEXT("$"), LX + 12.f * S, LY, FLinearColor::Black, 8.f * S / 11.f);
	Row(TEXT("Trader and workbench"));
	DrawDisc(FVector2D(LX + 12.f * S, LY), 7.f * S, FLinearColor(1.f, 0.35f, 0.25f));
	Row(TEXT("Supply drop"));
	DrawDisc(FVector2D(LX + 12.f * S, LY), 5.f * S, FLinearColor(0.62f, 0.42f, 0.2f));
	Row(TEXT("Backpack (dropped gear)"));
	DrawDisc(FVector2D(LX + 12.f * S, LY), 3.f * S, FLinearColor(1.f, 0.18f, 0.12f));
	Row(TEXT("Infected (minimap only)"));

	const FString Hint = bTouchLayout ? FString(TEXT("The minimap in the corner opens this map too."))
		: bGamepad ? FString(TEXT("[LB/RB] inventory   [B] close"))
		: FString(TEXT("[I] inventory   [M] or [TAB] close"));
	DrawCenteredText(Hint, Box.GetCenter().X, Box.Max.Y + 26.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.05f * S);
}
