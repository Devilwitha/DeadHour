#include "DHHUD.h"

#include "DHCharacter.h"
#include "DHGameState.h"
#include "DHInventoryComponent.h"
#include "DHLootContainer.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"

namespace
{
	FString FormatClock(float Hours)
	{
		const int32 H = FMath::FloorToInt(Hours) % 24;
		const int32 M = FMath::FloorToInt(FMath::Frac(Hours) * 60.f);
		return FString::Printf(TEXT("%02d:%02d"), H, M);
	}

	FString FormatDuration(float Seconds)
	{
		const int32 T = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%d:%02d"), T / 60, T % 60);
	}
}

void ADHHUD::DrawCenteredText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bLarge)
{
	UFont* Font = bLarge ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	float TW = 0.f, TH = 0.f;
	GetTextSize(Text, TW, TH, Font, Scale);
	DrawText(Text, Color, X - TW * 0.5f, Y - TH * 0.5f, Font, Scale);
}

void ADHHUD::DrawBar(float X, float Y, float BW, float BH, float Pct, const FLinearColor& Color, const FString& Label, float S)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y, BW, BH);
	DrawRect(Color, X + 2.f, Y + 2.f, (BW - 4.f) * FMath::Clamp(Pct, 0.f, 1.f), BH - 4.f);
	DrawText(Label, FLinearColor::White, X + 6.f * S, Y + 1.f, GEngine->GetSmallFont(), 1.1f * S);
}

void ADHHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float S = H / 1080.f;

	ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwningPlayerController());
	ADHCharacter* C = Cast<ADHCharacter>(GetOwningPawn());
	ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const float Now = GetWorld()->GetTimeSeconds();

	// Damage vignette
	if (PC && Now - PC->DamageFlashTime < 0.6f)
	{
		const float A = (1.f - (Now - PC->DamageFlashTime) / 0.6f) * 0.45f * PC->DamageFlashAmount;
		DrawRect(FLinearColor(0.6f, 0.f, 0.f, A), 0.f, 0.f, W, H);
	}

	if (GS)
	{
		DrawTopBar(GS, W, S);
	}

	if (C && !C->bDead)
	{
		if (C->Survival->Health < 30.f)
		{
			const float Pulse = 0.15f + 0.1f * FMath::Sin(Now * 6.f);
			DrawRect(FLinearColor(0.5f, 0.f, 0.f, Pulse), 0.f, 0.f, W, H);
		}
		DrawCrosshair(C, W, H, S);
		DrawHitMarker(PC, W, H, S);
		DrawVitals(C, W, H, S);
		DrawWeaponInfo(C, W, H, S);
		DrawPrompts(C, W, H, S);
	}
	else
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, W, H);
		DrawCenteredText(TEXT("YOU DIED"), W * 0.5f, H * 0.42f, FLinearColor(0.9f, 0.1f, 0.1f), 3.f * S, true);
		DrawCenteredText(TEXT("Your gear is in a bag where you fell. Respawning..."), W * 0.5f, H * 0.5f, FLinearColor::White, 1.4f * S);
	}

	if (PC)
	{
		DrawMessages(PC, W, H, S);
		if (PC->ShouldShowTouchControls())
		{
			DrawTouchButtons(C, W, H, S);
		}
		else
		{
			TouchButtons.Reset();
		}
	}
}

void ADHHUD::DrawTopBar(ADHGameState* GS, float W, float S)
{
	FLinearColor PhaseColor = FLinearColor(1.f, 0.9f, 0.5f);
	FString Next;
	switch (GS->Phase)
	{
	case EDHPhase::Day:   PhaseColor = FLinearColor(1.f, 0.9f, 0.5f); Next = TEXT("Dusk in "); break;
	case EDHPhase::Dusk:  PhaseColor = FLinearColor(1.f, 0.5f, 0.2f); Next = TEXT("HORDE in "); break;
	case EDHPhase::Horde: PhaseColor = FLinearColor(1.f, 0.15f, 0.1f); Next = TEXT("Dawn in "); break;
	case EDHPhase::Dawn:  PhaseColor = FLinearColor(0.6f, 0.85f, 1.f); Next = TEXT("Day in "); break;
	}

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), W * 0.5f - 260.f * S, 10.f * S, 520.f * S, 74.f * S);
	DrawCenteredText(FString::Printf(TEXT("DAY %d   %s   %s"), GS->DayNumber, *FormatClock(GS->TimeOfDay), *DHData::PhaseName(GS->Phase)),
		W * 0.5f, 32.f * S, PhaseColor, 1.6f * S, true);
	FString Sub = Next + FormatDuration(GS->PhaseTimeRemaining);
	if (GS->Phase == EDHPhase::Horde)
	{
		Sub += FString::Printf(TEXT("    Infected: %d alive, %d incoming"), GS->ZombiesAlive, GS->HordeRemaining);
	}
	else if (GS->ZombiesAlive > 0)
	{
		Sub += FString::Printf(TEXT("    Infected nearby: %d"), GS->ZombiesAlive);
	}
	DrawCenteredText(Sub, W * 0.5f, 66.f * S, FLinearColor::White, 1.1f * S);
}

void ADHHUD::DrawCrosshair(ADHCharacter* C, float W, float H, float S)
{
	if (C->IsBuildMode())
	{
		DrawRect(FLinearColor::White, W * 0.5f - 2.f, H * 0.5f - 2.f, 4.f, 4.f);
		return;
	}
	const float Ads = C->GetAdsAlpha();
	if (Ads > 0.85f)
	{
		// ADS: small red dot (sniper gets a mil-dot cross)
		if (C->CurrentWeapon().Id == EDHWeaponId::Sniper)
		{
			DrawLine(0.f, H * 0.5f, W, H * 0.5f, FLinearColor(0.f, 0.f, 0.f, 0.8f), 1.5f);
			DrawLine(W * 0.5f, 0.f, W * 0.5f, H, FLinearColor(0.f, 0.f, 0.f, 0.8f), 1.5f);
		}
		DrawRect(FLinearColor(1.f, 0.1f, 0.1f, 0.95f), W * 0.5f - 2.f * S, H * 0.5f - 2.f * S, 4.f * S, 4.f * S);
		return;
	}
	// Dynamic hip crosshair: gap scales with spread
	const float Spread = C->CurrentSpread();
	const float Gap = (8.f + Spread * 9.f) * S * (1.f - Ads);
	const float Len = 12.f * S;
	const FLinearColor Col(1.f, 1.f, 1.f, 0.9f * (1.f - Ads));
	const float CX = W * 0.5f, CY = H * 0.5f;
	DrawLine(CX - Gap - Len, CY, CX - Gap, CY, Col, 2.f);
	DrawLine(CX + Gap, CY, CX + Gap + Len, CY, Col, 2.f);
	DrawLine(CX, CY - Gap - Len, CX, CY - Gap, Col, 2.f);
	DrawLine(CX, CY + Gap, CX, CY + Gap + Len, Col, 2.f);
}

void ADHHUD::DrawHitMarker(ADHPlayerController* PC, float W, float H, float S)
{
	if (!PC)
	{
		return;
	}
	const float Age = GetWorld()->GetTimeSeconds() - PC->HitMarkerTime;
	if (Age > 0.25f)
	{
		return;
	}
	const float A = 1.f - Age / 0.25f;
	const FLinearColor Col = PC->bHitKill ? FLinearColor(1.f, 0.1f, 0.1f, A) : (PC->bHitHead ? FLinearColor(1.f, 0.85f, 0.1f, A) : FLinearColor(1.f, 1.f, 1.f, A));
	const float In = 7.f * S, Out = (PC->bHitKill ? 20.f : 15.f) * S;
	const float CX = W * 0.5f, CY = H * 0.5f;
	const float T = PC->bHitKill ? 3.f : 2.f;
	DrawLine(CX - Out, CY - Out, CX - In, CY - In, Col, T);
	DrawLine(CX + Out, CY - Out, CX + In, CY - In, Col, T);
	DrawLine(CX - Out, CY + Out, CX - In, CY + In, Col, T);
	DrawLine(CX + Out, CY + Out, CX + In, CY + In, Col, T);
}

void ADHHUD::DrawVitals(ADHCharacter* C, float W, float H, float S)
{
	const UDHSurvivalComponent* V = C->Survival;
	const float X = 24.f * S;
	float Y = H - 170.f * S;
	const float BW = 300.f * S, BH = 26.f * S, Pad = 32.f * S;
	DrawBar(X, Y, BW, BH, V->Health / V->MaxHealth, FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d"), FMath::CeilToInt(V->Health)), S); Y += Pad;
	DrawBar(X, Y, BW, BH, V->Hunger / 100.f, FLinearColor(0.75f, 0.5f, 0.1f), TEXT("FOOD"), S); Y += Pad;
	DrawBar(X, Y, BW, BH, V->Thirst / 100.f, FLinearColor(0.15f, 0.45f, 0.85f), TEXT("WATER"), S); Y += Pad;
	DrawBar(X, Y, BW, BH * 0.6f, V->Stamina / 100.f, FLinearColor(0.85f, 0.85f, 0.85f), TEXT(""), S);

	float SX = X + BW + 14.f * S;
	if (V->bBleeding)
	{
		DrawText(TEXT("BLEEDING [5]"), FLinearColor(1.f, 0.15f, 0.15f), SX, H - 170.f * S, GEngine->GetMediumFont(), 1.2f * S);
	}
	if (V->bInfected)
	{
		DrawText(TEXT("INFECTED [7]"), FLinearColor(0.5f, 1.f, 0.2f), SX, H - 140.f * S, GEngine->GetMediumFont(), 1.2f * S);
	}

	// Compact inventory line
	const UDHInventoryComponent* Inv = C->Inventory;
	const FString InvLine = FString::Printf(TEXT("Food %d [3]  Water %d [4]  Bandage %d [5]  Medkit %d [6]  Antibiotics %d [7]  Wood %d  Scrap %d"),
		Inv->GetCount(EDHItem::Food), Inv->GetCount(EDHItem::Water), Inv->GetCount(EDHItem::Bandage), Inv->GetCount(EDHItem::Medkit),
		Inv->GetCount(EDHItem::Antibiotics), Inv->GetCount(EDHItem::Wood), Inv->GetCount(EDHItem::Scrap));
	DrawText(InvLine, FLinearColor(0.9f, 0.9f, 0.9f), X, H - 36.f * S, GEngine->GetSmallFont(), 1.1f * S);

	if (const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>())
	{
		DrawText(FString::Printf(TEXT("Players killed %d   Infected killed %d   Nights survived %d"), PS->PlayerKills, PS->ZombieKills, PS->NightsSurvived),
			FLinearColor(0.8f, 0.8f, 0.8f), X, 100.f * S, GEngine->GetSmallFont(), 1.1f * S);
	}
}

void ADHHUD::DrawWeaponInfo(ADHCharacter* C, float W, float H, float S)
{
	const FDHWeaponDef& Wpn = C->CurrentWeapon();
	const float X = W - 330.f * S;
	const float Y = H - 150.f * S;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - 10.f * S, Y - 10.f * S, 320.f * S, 130.f * S);
	if (Wpn.Id == EDHWeaponId::None)
	{
		DrawText(TEXT("UNARMED  [V] melee"), FLinearColor::White, X, Y, GEngine->GetMediumFont(), 1.4f * S);
		return;
	}
	const int32 Mag = C->CurrentMag();
	const FLinearColor MagCol = Mag == 0 ? FLinearColor(1.f, 0.2f, 0.2f) : (Mag <= Wpn.MagSize / 4 ? FLinearColor(1.f, 0.7f, 0.2f) : FLinearColor::White);
	DrawText(FString::Printf(TEXT("%d"), Mag), MagCol, X, Y, GEngine->GetLargeFont(), 2.4f * S);
	DrawText(FString::Printf(TEXT("/ %d"), C->ReserveAmmo()), FLinearColor(0.8f, 0.8f, 0.8f), X + 110.f * S, Y + 22.f * S, GEngine->GetMediumFont(), 1.5f * S);
	DrawText(FString(Wpn.Name).ToUpper(), FLinearColor::White, X, Y + 70.f * S, GEngine->GetMediumFont(), 1.3f * S);

	const FString SlotLine = FString::Printf(TEXT("[1] %s   [2] %s"),
		DHData::GetWeapon(C->Slots[0]).Name, DHData::GetWeapon(C->Slots[1]).Name);
	DrawText(SlotLine, FLinearColor(0.7f, 0.7f, 0.7f), X, Y + 98.f * S, GEngine->GetSmallFont(), 1.0f * S);

	if (C->bReloading)
	{
		const float P = C->GetReloadProgress();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), W * 0.5f - 80.f * S, H * 0.5f + 40.f * S, 160.f * S, 8.f * S);
		DrawRect(FLinearColor::White, W * 0.5f - 80.f * S, H * 0.5f + 40.f * S, 160.f * S * P, 8.f * S);
		DrawCenteredText(TEXT("RELOADING"), W * 0.5f, H * 0.5f + 60.f * S, FLinearColor::White, 1.1f * S);
	}
	else if (Mag == 0)
	{
		DrawCenteredText(C->ReserveAmmo() > 0 ? TEXT("[R] RELOAD") : TEXT("NO AMMO"), W * 0.5f, H * 0.5f + 50.f * S, FLinearColor(1.f, 0.3f, 0.3f), 1.2f * S);
	}
}

void ADHHUD::DrawPrompts(ADHCharacter* C, float W, float H, float S)
{
	if (ADHLootContainer* Loot = C->GetFocusedLoot())
	{
		DrawCenteredText(FString::Printf(TEXT("[F] Search %s"), *Loot->GetLabel()), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.9f, 0.5f), 1.3f * S);
	}
	if (C->IsBuildMode())
	{
		const FDHBuildDef& Def = DHData::GetBuild(C->GetBuildPiece());
		const FString Line = FString::Printf(TEXT("BUILD: %s  (Wood %d, Scrap %d)   [LMB] place  [E] next piece  [Q] rotate  [B] exit"),
			Def.Name, Def.Wood, Def.Scrap);
		DrawCenteredText(Line, W * 0.5f, H - 210.f * S, C->IsBuildPlacementValid() ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.5f, 0.4f), 1.2f * S);
	}
}

void ADHHUD::DrawMessages(ADHPlayerController* PC, float W, float H, float S)
{
	const float Now = GetWorld()->GetTimeSeconds();
	float Y = H * 0.3f;
	for (const FDHMessage& Msg : PC->Messages)
	{
		const float Age = Now - Msg.Time;
		if (Age > 8.f)
		{
			continue;
		}
		FLinearColor Col = Msg.Color;
		Col.A = FMath::Clamp(8.f - Age, 0.f, 1.f);
		DrawText(Msg.Text, Col, 24.f * S, Y, GEngine->GetMediumFont(), 1.2f * S);
		Y += 30.f * S;
	}
}

void ADHHUD::DrawTouchButtons(ADHCharacter* C, float W, float H, float S)
{
	TouchButtons.Reset();
	auto Add = [this, W, H, S](FName Action, const TCHAR* Label, float NX, float NY, float R)
	{
		FDHTouchButton B;
		B.Action = Action;
		B.Label = Label;
		B.Center = FVector2D(W * NX, H * NY);
		B.Radius = R * S;
		TouchButtons.Add(B);
	};

	// Right side (above the right look stick of the default virtual joystick)
	Add(TEXT("Fire"),   TEXT("FIRE"),   0.86f, 0.42f, 85.f);
	Add(TEXT("Aim"),    TEXT("ADS"),    0.74f, 0.36f, 60.f);
	Add(TEXT("Reload"), TEXT("R"),      0.95f, 0.26f, 45.f);
	Add(TEXT("Jump"),   TEXT("JUMP"),   0.95f, 0.56f, 50.f);
	Add(TEXT("Crouch"), TEXT("CROUCH"), 0.74f, 0.54f, 48.f);
	Add(TEXT("Swap"),   TEXT("SWAP"),   0.84f, 0.20f, 42.f);
	Add(TEXT("Melee"),  TEXT("MELEE"),  0.65f, 0.46f, 40.f);
	// Left/top utility column
	Add(TEXT("Sprint"),   TEXT("RUN"),   0.06f, 0.40f, 48.f);
	Add(TEXT("Interact"), TEXT("LOOT"),  0.16f, 0.40f, 48.f);
	Add(TEXT("Heal"),     TEXT("HEAL"),  0.06f, 0.24f, 40.f);
	Add(TEXT("Light"),    TEXT("LIGHT"), 0.16f, 0.24f, 40.f);
	Add(TEXT("Build"),    TEXT("BUILD"), 0.62f, 0.12f, 40.f);
	if (C && C->IsBuildMode())
	{
		Add(TEXT("Piece"),  TEXT("NEXT"),  0.70f, 0.12f, 36.f);
		Add(TEXT("Rotate"), TEXT("ROT"),   0.54f, 0.12f, 36.f);
	}

	for (const FDHTouchButton& B : TouchButtons)
	{
		const float R = B.Radius;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), B.Center.X - R, B.Center.Y - R, R * 2.f, R * 2.f);
		DrawLine(B.Center.X - R, B.Center.Y - R, B.Center.X + R, B.Center.Y - R, FLinearColor(1.f, 1.f, 1.f, 0.5f), 2.f);
		DrawLine(B.Center.X - R, B.Center.Y + R, B.Center.X + R, B.Center.Y + R, FLinearColor(1.f, 1.f, 1.f, 0.5f), 2.f);
		DrawLine(B.Center.X - R, B.Center.Y - R, B.Center.X - R, B.Center.Y + R, FLinearColor(1.f, 1.f, 1.f, 0.5f), 2.f);
		DrawLine(B.Center.X + R, B.Center.Y - R, B.Center.X + R, B.Center.Y + R, FLinearColor(1.f, 1.f, 1.f, 0.5f), 2.f);
		DrawCenteredText(B.Label, B.Center.X, B.Center.Y, FLinearColor(1.f, 1.f, 1.f, 0.85f), 1.1f * S);
	}
}

FName ADHHUD::HitTestTouchButton(const FVector2D& ScreenPos) const
{
	for (const FDHTouchButton& B : TouchButtons)
	{
		if (FMath::Abs(ScreenPos.X - B.Center.X) <= B.Radius && FMath::Abs(ScreenPos.Y - B.Center.Y) <= B.Radius)
		{
			return B.Action;
		}
	}
	return NAME_None;
}
