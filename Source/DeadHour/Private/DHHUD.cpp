#include "DHHUD.h"

#include "DHCharacter.h"
#include "DHGameState.h"
#include "DHInventoryComponent.h"
#include "DHLootContainer.h"
#include "DHPlayerController.h"
#include "DHPlayerState.h"
#include "DHSurvivalComponent.h"
#include "DHWorkbench.h"
#include "DHTrader.h"
#include "DHBuildable.h"
#include "EngineUtils.h"
#include "Camera/PlayerCameraManager.h"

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
	if (PC && PC->IsMainMenuOpen())
	{
		return; // the main menu covers the screen
	}

	// Damage vignette
	if (PC && Now - PC->DamageFlashTime < 0.6f)
	{
		const float A = (1.f - (Now - PC->DamageFlashTime) / 0.6f) * 0.45f * PC->DamageFlashAmount;
		DrawRect(FLinearColor(0.6f, 0.f, 0.f, A), 0.f, 0.f, W, H);
	}

	if (GS)
	{
		DrawTopBar(GS, W, S);
		DrawBossBar(GS, W, S);
	}
	if (C && !C->bDead && !C->IsWeaponEditorOpen() && !C->IsScoped())
	{
		DrawWorldMarkers(C, GS, W, H, S);
	}

	if (C && !C->bDead)
	{
		if (C->Survival->Health < 30.f)
		{
			const float Pulse = 0.15f + 0.1f * FMath::Sin(Now * 6.f);
			DrawRect(FLinearColor(0.5f, 0.f, 0.f, Pulse), 0.f, 0.f, W, H);
		}
		if (C->IsWeaponEditorOpen())
		{
			DrawVitals(C, W, H, S);
			DrawWeaponEditor(C, W, H, S);
		}
		else
		{
			EditorButtons.Reset();
			DrawCrosshair(C, W, H, S);
			DrawHitMarker(PC, W, H, S);
			DrawVitals(C, W, H, S);
			DrawWeaponInfo(C, W, H, S);
			DrawPrompts(C, W, H, S);
			DrawRewards(PC, W, H, S);
		}
		DrawProgress(C, PC, W, H, S);
	}
	else
	{
		EditorButtons.Reset();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, W, H);
		DrawCenteredText(TEXT("YOU DIED"), W * 0.5f, H * 0.42f, FLinearColor(0.9f, 0.1f, 0.1f), 3.f * S, true);
		DrawCenteredText(GetNetMode() == NM_Standalone ? TEXT("The run is over.") : TEXT("Your gear is in a bag where you fell. Respawning..."),
			W * 0.5f, H * 0.5f, FLinearColor::White, 1.4f * S);
	}

	if (PC)
	{
		DrawBanner(PC, W, H, S);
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
	if ((GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dusk) && GS->ReadyCount > 0)
	{
		Sub += FString::Printf(TEXT("    Ready %d/%d"), GS->ReadyCount, FMath::Max(1, GS->LivingPlayers));
	}
	DrawCenteredText(Sub, W * 0.5f, 66.f * S, FLinearColor::White, 1.1f * S);
	if (GS->NightEvent != EDHNightEvent::None)
	{
		const float Pulse = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 3.f);
		DrawCenteredText(DHData::NightEventName(GS->NightEvent), W * 0.5f, 96.f * S, FLinearColor(1.f, 0.25f, 0.15f, Pulse), 1.15f * S);
	}
}

void ADHHUD::DrawCrosshair(ADHCharacter* C, float W, float H, float S)
{
	if (C->IsBuildMode())
	{
		DrawRect(FLinearColor::White, W * 0.5f - 2.f, H * 0.5f - 2.f, 4.f, 4.f);
		return;
	}
	const float Ads = C->GetAdsAlpha();
	if (C->IsScoped())
	{
		DrawScope(C, W, H, S);
		return;
	}
	if (Ads > 0.85f)
	{
		// real sights (iron sights / optics on the template guns) need no crosshair;
		// the placeholder gun and the optics without a reticle get a red dot
		const EDHMod Optic = C->GetInstalledMods().Optic;
		if (!C->HasRealSights() || Optic == EDHMod::RedDot || Optic == EDHMod::PrismScope)
		{
			DrawRect(FLinearColor(1.f, 0.1f, 0.1f, 0.95f), W * 0.5f - 1.5f * S, H * 0.5f - 1.5f * S, 3.f * S, 3.f * S);
		}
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

void ADHHUD::DrawScope(ADHCharacter* C, float W, float H, float S)
{
	// black mask around a round lens
	const float CX = W * 0.5f, CY = H * 0.5f;
	const float R = H * 0.46f;
	const FLinearColor Black(0.f, 0.f, 0.f, 1.f);
	DrawRect(Black, 0.f, 0.f, CX - R, H);
	DrawRect(Black, CX + R, 0.f, W - (CX + R), H);
	DrawRect(Black, CX - R, 0.f, 2.f * R, CY - R);
	DrawRect(Black, CX - R, CY + R, 2.f * R, H - (CY + R));
	const float Step = 2.f;
	for (float Y = CY - R; Y < CY + R; Y += Step)
	{
		const float DY = FMath::Abs(Y + Step * 0.5f - CY);
		const float Half = FMath::Sqrt(FMath::Max(0.f, R * R - DY * DY));
		DrawRect(Black, CX - R, Y, R - Half, Step);
		DrawRect(Black, CX + Half, Y, R - Half, Step);
	}
	// lens edge shading
	for (int32 Ring = 0; Ring < 6; ++Ring)
	{
		const float RR = R - Ring * 3.f * S;
		const FLinearColor Edge(0.f, 0.f, 0.f, 0.5f - Ring * 0.08f);
		FVector2D Prev(CX + RR, CY);
		for (int32 i = 1; i <= 64; ++i)
		{
			const float A = i * 2.f * PI / 64.f;
			const FVector2D P(CX + FMath::Cos(A) * RR, CY + FMath::Sin(A) * RR);
			DrawLine(Prev.X, Prev.Y, P.X, P.Y, Edge, 3.f * S);
			Prev = P;
		}
	}
	// reticle: thick outer posts, fine center cross with mil dots
	const FLinearColor Ret(0.f, 0.f, 0.f, 0.95f);
	const float Inner = R * 0.45f;
	DrawRect(Ret, CX - R, CY - 2.f * S, R - Inner, 4.f * S);
	DrawRect(Ret, CX + Inner, CY - 2.f * S, R - Inner, 4.f * S);
	DrawRect(Ret, CX - 2.f * S, CY + Inner, 4.f * S, R - Inner);
	DrawLine(CX - Inner, CY, CX + Inner, CY, Ret, 1.2f);
	DrawLine(CX, CY - R, CX, CY + Inner, Ret, 1.2f);
	for (int32 i = -4; i <= 4; ++i)
	{
		if (i == 0) continue;
		const float O = i * Inner / 5.f;
		DrawRect(Ret, CX + O - 1.5f * S, CY - 1.5f * S, 3.f * S, 3.f * S);
		DrawRect(Ret, CX - 1.5f * S, CY + O - 1.5f * S, 3.f * S, 3.f * S);
	}
	DrawRect(FLinearColor(1.f, 0.1f, 0.05f, 0.9f), CX - 1.5f * S, CY - 1.5f * S, 3.f * S, 3.f * S);

	// breath
	const float Breath = C->GetBreath();
	const FString Hint = C->IsHoldingBreath() ? TEXT("HOLDING BREATH") : (Breath < 1.f ? TEXT("Catching breath...") : TEXT("[Shift] Hold breath"));
	DrawCenteredText(Hint, CX, CY + R * 0.8f, FLinearColor(0.9f, 0.9f, 0.9f, 0.85f), 1.1f * S);
	if (Breath < 1.f)
	{
		const float BW = 160.f * S;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), CX - BW * 0.5f, CY + R * 0.8f + 16.f * S, BW, 5.f * S);
		DrawRect(FLinearColor(0.85f, 0.85f, 0.9f, 0.9f), CX - BW * 0.5f, CY + R * 0.8f + 16.f * S, BW * Breath, 5.f * S);
	}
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
	if (V->Armor > 0.f)
	{
		DrawBar(X, Y - 22.f * S, BW, 18.f * S, V->Armor / 100.f, FLinearColor(0.25f, 0.55f, 0.95f), FString::Printf(TEXT("ARMOR %d"), FMath::CeilToInt(V->Armor)), S * 0.85f);
	}
	DrawBar(X, Y, BW, BH, V->Health / FMath::Max(1.f, V->MaxHealthRep), FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S); Y += Pad;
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
	FString Deploy;
	if (Inv->GetCount(EDHItem::Claymore) > 0) Deploy += FString::Printf(TEXT("  Claymore %d"), Inv->GetCount(EDHItem::Claymore));
	if (Inv->GetCount(EDHItem::Turret) > 0)   Deploy += FString::Printf(TEXT("  Turret %d"), Inv->GetCount(EDHItem::Turret));
	if (!Deploy.IsEmpty())                    Deploy += TEXT("  [B]");
	DrawText(InvLine + Deploy, FLinearColor(0.9f, 0.9f, 0.9f), X, H - 36.f * S, GEngine->GetSmallFont(), 1.1f * S);

	if (const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>())
	{
		DrawText(FString::Printf(TEXT("Players killed %d   Infected killed %d   Nights survived %d"), PS->PlayerKills, PS->ZombieKills, PS->NightsSurvived),
			FLinearColor(0.8f, 0.8f, 0.8f), X, 150.f * S, GEngine->GetSmallFont(), 1.1f * S);
		// today's contracts
		if (PS->Contracts.Num() > 0)
		{
			float CY = 178.f * S;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), X - 10.f * S, CY - 4.f * S, 380.f * S, (24.f + 21.f * PS->Contracts.Num()) * S);
			DrawText(TEXT("CONTRACTS"), FLinearColor(1.f, 0.82f, 0.3f), X, CY, GEngine->GetSmallFont(), 1.1f * S);
			CY += 21.f * S;
			for (const FDHContract& Con : PS->Contracts)
			{
				const bool bDone = Con.IsDone();
				const FString Line = bDone
					? FString::Printf(TEXT("DONE  %s"), *DHData::ContractText(Con))
					: FString::Printf(TEXT("%s   %d/%d   +$%d"), *DHData::ContractText(Con), Con.Progress, Con.Goal, Con.RewardCash);
				DrawText(Line, bDone ? FLinearColor(0.45f, 1.f, 0.5f, 0.8f) : FLinearColor(0.92f, 0.92f, 0.92f), X, CY, GEngine->GetSmallFont(), 1.05f * S);
				CY += 21.f * S;
			}
		}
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
	const FDHWeaponMods& M = C->GetInstalledMods();
	const FString WeapName = M.Tier > 0 ? FString::Printf(TEXT("%s  %s"), *FString(Wpn.Name).ToUpper(), *DHData::TierName(M.Tier).ToUpper()) : FString(Wpn.Name).ToUpper();
	DrawText(WeapName, M.Tier > 0 ? FLinearColor(1.f, 0.85f, 0.35f) : FLinearColor::White, X, Y + 70.f * S, GEngine->GetMediumFont(), 1.3f * S);
	const int32 Nades = C->GrenadeCount();
	DrawText(FString::Printf(TEXT("[G] FRAG x%d"), Nades), Nades > 0 ? FLinearColor(0.75f, 0.95f, 0.6f) : FLinearColor(0.5f, 0.5f, 0.5f), X + 190.f * S, Y + 6.f * S, GEngine->GetSmallFont(), 1.1f * S);

	TArray<FString> Parts;
	for (int32 i = 0; i < (int32)EDHModSlot::Skin; ++i)
	{
		if (M.Get((EDHModSlot)i) != 0) Parts.Add(DHData::ModChoiceName((EDHModSlot)i, M.Get((EDHModSlot)i)));
	}
	if (Parts.Num() > 0)
	{
		DrawText(FString::Join(Parts, TEXT(" + ")), FLinearColor(0.95f, 0.7f, 0.3f), X, Y - 30.f * S, GEngine->GetSmallFont(), 1.0f * S);
	}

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
	if (C->GetFocusedBench())
	{
		DrawCenteredText(TEXT("[F] Weapon workbench - attachments and upgrades"), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.75f, 0.35f), 1.3f * S);
	}
	else if (const ADHBuildable* Turret = C->GetFocusedTurret())
	{
		DrawCenteredText(FString::Printf(TEXT("[F] Reload turret with 5.56 ammo   (%d/%d)"), Turret->Ammo, Turret->MaxAmmo), W * 0.5f, H * 0.5f + 90.f * S,
			Turret->Ammo > 0 ? FLinearColor(0.6f, 0.9f, 1.f) : FLinearColor(1.f, 0.45f, 0.35f), 1.3f * S);
	}
	else if (C->GetFocusedTrader())
	{
		DrawCenteredText(TEXT("[F] Trader - buy ammo, grenades, armor and guns"), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(0.45f, 1.f, 0.5f), 1.3f * S);
	}
	else if (ADHLootContainer* Loot = C->GetFocusedLoot())
	{
		DrawCenteredText(FString::Printf(TEXT("[F] Search %s"), *Loot->GetLabel()), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.9f, 0.5f), 1.3f * S);
	}
	// skip the wait
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	if (GS && PS && !C->IsBuildMode() && (GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dusk))
	{
		const FString Next = GS->Phase == EDHPhase::Day ? TEXT("dusk") : TEXT("the horde");
		const FString Line = PS->bReady
			? FString::Printf(TEXT("READY - waiting for others (%d/%d)   [N] cancel"), GS->ReadyCount, FMath::Max(1, GS->LivingPlayers))
			: FString::Printf(TEXT("[N] Ready - skip to %s"), *Next);
		DrawCenteredText(Line, W * 0.5f, H - 28.f * S, PS->bReady ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(0.85f, 0.85f, 0.85f, 0.8f), 1.1f * S);
	}
	if (C->IsBuildMode())
	{
		const FDHBuildDef& Def = DHData::GetBuild(C->GetBuildPiece());
		const FString Cost = Def.CostItem != EDHItem::None
			? FString::Printf(TEXT("you have %d - trader"), C->Inventory->GetCount(Def.CostItem))
			: FString::Printf(TEXT("Wood %d, Scrap %d"), Def.Wood, Def.Scrap);
		const FString Line = FString::Printf(TEXT("BUILD: %s  (%s)   [LMB] place  [E] next piece  [Q] rotate  [B] exit"), Def.Name, *Cost);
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
	if (C && C->IsWeaponEditorOpen())
	{
		return; // the editor panel has its own buttons
	}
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
	Add(TEXT("Interact"), TEXT("USE"),   0.16f, 0.40f, 48.f);
	Add(TEXT("Heal"),     TEXT("HEAL"),  0.06f, 0.24f, 40.f);
	Add(TEXT("Light"),    TEXT("LIGHT"), 0.16f, 0.24f, 40.f);
	Add(TEXT("Build"),    TEXT("BUILD"), 0.62f, 0.12f, 40.f);
	Add(TEXT("Grenade"),  TEXT("NADE"),  0.65f, 0.30f, 38.f);
	Add(TEXT("Ready"),    TEXT("READY"), 0.38f, 0.12f, 36.f);
	const ADHPlayerState* TPS = C ? C->GetPlayerState<ADHPlayerState>() : nullptr;
	if (TPS && TPS->PerkPoints > 0)
	{
		Add(TEXT("Perks"), TEXT("PERK"), 0.30f, 0.12f, 36.f);
	}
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
	for (const TArray<FDHTouchButton>* List : { &EditorButtons, &TouchButtons })
	{
		for (const FDHTouchButton& B : *List)
		{
			const FVector2D E = B.Extent.IsZero() ? FVector2D(B.Radius, B.Radius) : B.Extent;
			if (FMath::Abs(ScreenPos.X - B.Center.X) <= E.X && FMath::Abs(ScreenPos.Y - B.Center.Y) <= E.Y)
			{
				return B.Action;
			}
		}
	}
	return NAME_None;
}

void ADHHUD::AddEditorButton(FName Action, float X, float Y, float BW, float BH)
{
	FDHTouchButton B;
	B.Action = Action;
	B.Center = FVector2D(X + BW * 0.5f, Y + BH * 0.5f);
	B.Extent = FVector2D(BW * 0.5f, BH * 0.5f);
	B.Radius = FMath::Max(B.Extent.X, B.Extent.Y);
	EditorButtons.Add(B);
}

void ADHHUD::DrawWeaponEditor(ADHCharacter* C, float W, float H, float S)
{
	EditorButtons.Reset();
	const EDHWeaponId Weapon = C->GetActiveWeaponId();
	const FDHWeaponMods& Installed = C->GetInstalledMods();
	const FDHWeaponMods& Preview = C->GetPreviewMods();
	const UDHInventoryComponent* Inv = C->Inventory;
	const int32 HaveScrap = Inv->GetCount(EDHItem::Scrap);
	const int32 HaveWood = Inv->GetCount(EDHItem::Wood);
	UFont* Small = GEngine->GetSmallFont();
	UFont* Medium = GEngine->GetMediumFont();

	const float PW = 640.f * S;
	const float PX = W - PW - 30.f * S;
	float Y = 110.f * S;
	const float PH = H - Y - 200.f * S;
	DrawRect(FLinearColor(0.02f, 0.02f, 0.025f, 0.82f), PX, Y, PW, PH);
	DrawRect(FLinearColor(0.85f, 0.55f, 0.15f, 1.f), PX, Y, PW, 4.f * S);

	const float L = PX + 24.f * S;
	Y += 18.f * S;
	DrawText(TEXT("WEAPON WORKBENCH"), FLinearColor(0.95f, 0.7f, 0.3f), L, Y, Medium, 1.5f * S);
	const FString Res = FString::Printf(TEXT("Scrap %d   Wood %d"), HaveScrap, HaveWood);
	float TW, TH;
	GetTextSize(Res, TW, TH, Medium, 1.2f * S);
	DrawText(Res, FLinearColor(0.85f, 0.85f, 0.85f), PX + PW - 24.f * S - TW, Y + 4.f * S, Medium, 1.2f * S);
	Y += 40.f * S;
	DrawText(FString(DHData::GetWeapon(Weapon).Name).ToUpper(), FLinearColor::White, L, Y, Medium, 1.8f * S);
	Y += 52.f * S;

	// ---- part rows ----
	const float RowH = 50.f * S;
	const float ArrowW = 44.f * S;
	const float ValueX = PX + 190.f * S;
	const float ValueW = 250.f * S;
	for (int32 i = 0; i < (int32)EDHModSlot::MAX; ++i)
	{
		const EDHModSlot Slot = (EDHModSlot)i;
		const bool bSelected = C->GetEditorSlot() == Slot;
		const uint8 Val = Preview.Get(Slot);
		const uint8 Inst = Installed.Get(Slot);
		const TArray<uint8> Choices = DHData::ModChoices(Weapon, Slot);

		DrawRect(bSelected ? FLinearColor(0.85f, 0.55f, 0.15f, 0.30f) : FLinearColor(1.f, 1.f, 1.f, 0.05f), PX + 12.f * S, Y, PW - 24.f * S, RowH - 6.f * S);
		AddEditorButton(*FString::Printf(TEXT("EdSlot%d"), i), PX + 12.f * S, Y, ValueX - PX - 12.f * S, RowH - 6.f * S);
		DrawText(DHData::ModSlotName(Slot), bSelected ? FLinearColor::White : FLinearColor(0.7f, 0.7f, 0.7f), L, Y + 10.f * S, Medium, 1.2f * S);

		const bool bCanChange = Choices.Num() > 1;
		const FLinearColor ArrowCol = bCanChange ? FLinearColor::White : FLinearColor(0.35f, 0.35f, 0.35f);
		DrawCenteredText(TEXT("<"), ValueX + ArrowW * 0.5f, Y + RowH * 0.45f, ArrowCol, 1.5f * S, true);
		DrawCenteredText(DHData::ModChoiceName(Slot, Val), ValueX + ValueW * 0.5f, Y + RowH * 0.45f, Val == 0 ? FLinearColor(0.6f, 0.6f, 0.6f) : FLinearColor(1.f, 0.95f, 0.8f), 1.2f * S);
		DrawCenteredText(TEXT(">"), ValueX + ValueW - ArrowW * 0.5f, Y + RowH * 0.45f, ArrowCol, 1.5f * S, true);
		if (bCanChange)
		{
			AddEditorButton(*FString::Printf(TEXT("EdPrev%d"), i), ValueX, Y, ArrowW, RowH - 6.f * S);
			AddEditorButton(*FString::Printf(TEXT("EdNext%d"), i), ValueX + ValueW - ArrowW, Y, ArrowW, RowH - 6.f * S);
		}

		// status: installed / cost / free removal / not available
		FString Status;
		FLinearColor StatusCol = FLinearColor(0.6f, 0.6f, 0.6f);
		if (!bCanChange)
		{
			Status = TEXT("n/a");
		}
		else if (Val == Inst)
		{
			Status = Val == 0 ? TEXT("") : TEXT("INSTALLED");
			StatusCol = FLinearColor(0.4f, 1.f, 0.4f);
		}
		else if (Val == 0)
		{
			Status = TEXT("remove");
			StatusCol = FLinearColor(0.9f, 0.9f, 0.9f);
		}
		else if (Slot == EDHModSlot::Tier && Val < Inst)
		{
			Status = TEXT("can't downgrade");
		}
		else
		{
			int32 Scrap, Wood;
			DHData::ModCostFrom(Slot, Inst, Val, Scrap, Wood);
			Status = Wood > 0 ? FString::Printf(TEXT("%d scrap %d wood"), Scrap, Wood) : FString::Printf(TEXT("%d scrap"), Scrap);
			StatusCol = (HaveScrap >= Scrap && HaveWood >= Wood) ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor(1.f, 0.35f, 0.3f);
		}
		DrawText(Status, StatusCol, ValueX + ValueW + 14.f * S, Y + 13.f * S, Small, 1.15f * S);
		Y += RowH;
	}

	// ---- selected part description ----
	{
		const EDHModSlot Slot = C->GetEditorSlot();
		const uint8 Val = Preview.Get(Slot);
		FString Effect;
		if (Slot == EDHModSlot::Skin)
		{
			Effect = Val == 0 ? TEXT("Factory finish") : TEXT("Cosmetic paint job");
		}
		else if (Slot == EDHModSlot::Tier)
		{
			static const TCHAR* TierFx[] = { TEXT("Stock weapon"), TEXT("+20% damage"), TEXT("+40% damage, +20% magazine"), TEXT("+60% damage, +20% magazine, +10% fire rate") };
			Effect = TierFx[FMath::Min<int32>(Val, 3)];
		}
		else
		{
			Effect = Val == 0 ? TEXT("Nothing mounted") : DHData::GetMod((EDHMod)Val).Effect;
		}
		Y += 6.f * S;
		DrawText(Effect, FLinearColor(0.8f, 0.8f, 0.75f), L, Y, Small, 1.15f * S);
		Y += 34.f * S;
	}

	// ---- stats: installed (grey) vs preview (green better / red worse) ----
	const FDHWeaponDef Base = DHData::GetWeapon(Weapon);
	const FDHWeaponDef Cur = DHData::ApplyMods(Base, Installed);
	const FDHWeaponDef New = DHData::ApplyMods(Base, Preview);
	struct FStat { const TCHAR* Name; float Cur; float New; };
	auto Acc = [](float Spread, float Max) { return 1.f - FMath::Clamp(Spread / Max, 0.f, 1.f); };
	const FStat Stats[] =
	{
		{ TEXT("Damage"),       Cur.Damage * Cur.Pellets / 100.f,   New.Damage * New.Pellets / 100.f },
		{ TEXT("Hip accuracy"), Acc(Cur.HipSpread, 9.f),            Acc(New.HipSpread, 9.f) },
		{ TEXT("ADS accuracy"), Acc(Cur.AdsSpread, 4.f),            Acc(New.AdsSpread, 4.f) },
		{ TEXT("Zoom"),         (90.f - Cur.AdsFov) / 72.f,         (90.f - New.AdsFov) / 72.f },
		{ TEXT("Aim speed"),    Acc(Cur.AdsTime, 0.6f),             Acc(New.AdsTime, 0.6f) },
		{ TEXT("Magazine"),     Cur.MagSize / 60.f,                 New.MagSize / 60.f },
		{ TEXT("Fire rate"),    Cur.RPM / 1200.f,                   New.RPM / 1200.f },
		{ TEXT("Stealth"),      Acc(Cur.NoiseRadius, 8500.f),       Acc(New.NoiseRadius, 8500.f) },
	};
	const float BarX = PX + 190.f * S;
	const float BarW = PW - 190.f * S - 40.f * S;
	const float BarH = 12.f * S;
	for (const FStat& St : Stats)
	{
		DrawText(St.Name, FLinearColor(0.75f, 0.75f, 0.75f), L, Y - 3.f * S, Small, 1.05f * S);
		const float A = FMath::Clamp(St.Cur, 0.f, 1.f), B = FMath::Clamp(St.New, 0.f, 1.f);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f), BarX, Y, BarW, BarH);
		DrawRect(FLinearColor(0.75f, 0.75f, 0.75f, 0.9f), BarX, Y, BarW * FMath::Min(A, B), BarH);
		if (B > A + 0.001f)      DrawRect(FLinearColor(0.3f, 0.95f, 0.3f), BarX + BarW * A, Y, BarW * (B - A), BarH);
		else if (A > B + 0.001f) DrawRect(FLinearColor(0.95f, 0.25f, 0.2f), BarX + BarW * B, Y, BarW * (A - B), BarH);
		Y += 26.f * S;
	}

	// ---- buttons ----
	const float BY = FMath::Max(Y + 12.f * S, 110.f * S + PH - 70.f * S);
	const float BW = (PW - 60.f * S) * 0.5f, BH = 48.f * S;
	const EDHModSlot Sel = C->GetEditorSlot();
	const bool bChanged = Preview.Get(Sel) != Installed.Get(Sel);
	int32 NeedScrap = 0, NeedWood = 0;
	DHData::ModCostFrom(Sel, Installed.Get(Sel), Preview.Get(Sel), NeedScrap, NeedWood);
	const bool bAfford = HaveScrap >= NeedScrap && HaveWood >= NeedWood && !(Sel == EDHModSlot::Tier && Preview.Tier < Installed.Tier);
	const FLinearColor InstallCol = !bChanged ? FLinearColor(0.25f, 0.25f, 0.25f, 0.8f) : (bAfford ? FLinearColor(0.2f, 0.55f, 0.2f, 0.95f) : FLinearColor(0.5f, 0.15f, 0.12f, 0.95f));
	DrawRect(InstallCol, L, BY, BW, BH);
	DrawCenteredText(Preview.Get(Sel) == 0 && bChanged ? TEXT("[F] REMOVE") : TEXT("[F] INSTALL"), L + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
	AddEditorButton(TEXT("EdInstall"), L, BY, BW, BH);
	DrawRect(FLinearColor(0.3f, 0.3f, 0.32f, 0.95f), L + BW + 12.f * S, BY, BW, BH);
	DrawCenteredText(TEXT("[TAB] CLOSE"), L + BW + 12.f * S + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
	AddEditorButton(TEXT("EdClose"), L + BW + 12.f * S, BY, BW, BH);

	DrawCenteredText(TEXT("[W/S] part   [A/D] option   [F] install   [1/2] other weapon   or click"),
		PX + PW * 0.5f, 110.f * S + PH + 22.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.1f * S);

	// touch: up/down for the part list (left/right are the row arrows)
	APlayerController* PC = GetOwningPlayerController();
	const ADHPlayerController* DPC = Cast<ADHPlayerController>(PC);
	if (DPC && DPC->ShouldShowTouchControls())
	{
		const float TS = 90.f * S;
		const float TX = PX - TS - 20.f * S;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), TX, H * 0.35f, TS, TS);
		DrawCenteredText(TEXT("UP"), TX + TS * 0.5f, H * 0.35f + TS * 0.5f, FLinearColor::White, 1.3f * S);
		AddEditorButton(TEXT("EdUp"), TX, H * 0.35f, TS, TS);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), TX, H * 0.35f + TS + 16.f * S, TS, TS);
		DrawCenteredText(TEXT("DOWN"), TX + TS * 0.5f, H * 0.35f + TS * 1.5f + 16.f * S, FLinearColor::White, 1.3f * S);
		AddEditorButton(TEXT("EdDown"), TX, H * 0.35f + TS + 16.f * S, TS, TS);
	}
}

// ============================================================================
// Progression, rewards, banners, markers
// ============================================================================

void ADHHUD::DrawProgress(ADHCharacter* C, ADHPlayerController* PC, float W, float H, float S)
{
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	if (!PS)
	{
		return;
	}
	const float X = 24.f * S;
	float Y = 18.f * S;
	UFont* Large = GEngine->GetLargeFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - 10.f * S, Y - 6.f * S, 300.f * S, 120.f * S);
	DrawText(FString::Printf(TEXT("$%d"), PS->Cash), FLinearColor(1.f, 0.82f, 0.3f), X, Y, Large, 1.5f * S);
	Y += 46.f * S;

	// level + XP bar
	DrawText(FString::Printf(TEXT("LV %d"), PS->Level), FLinearColor::White, X, Y, Medium, 1.2f * S);
	const float BX = X + 70.f * S, BW = 200.f * S, BH = 10.f * S;
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BX, Y + 8.f * S, BW, BH);
	DrawRect(FLinearColor(0.35f, 0.75f, 1.f), BX, Y + 8.f * S, BW * PS->XPProgress(), BH);
	DrawText(FString::Printf(TEXT("%d / %d XP"), PS->XP, DHData::XPForLevel(PS->Level)), FLinearColor(0.75f, 0.75f, 0.75f), BX, Y + 20.f * S, Small, 0.95f * S);
	Y += 42.f * S;

	// perk tags
	FString PerkTags;
	for (int32 i = 0; i < (int32)EDHPerk::MAX; ++i)
	{
		const int32 L = PS->GetPerk((EDHPerk)i);
		if (L > 0)
		{
			const FDHPerkDef& Def = DHData::GetPerk((EDHPerk)i);
			PerkTags += Def.MaxLevel > 1 ? FString::Printf(TEXT("%s%d "), Def.Tag, L) : FString::Printf(TEXT("%s "), Def.Tag);
		}
	}
	if (PS->PerkPoints > 0)
	{
		const float Blink = 0.6f + 0.4f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6.f);
		DrawText(FString::Printf(TEXT("[U] LEVEL UP - PICK A PERK (%d)"), PS->PerkPoints), FLinearColor(1.f, 0.8f, 0.25f, Blink), X, Y, Small, 1.15f * S);
	}
	else if (!PerkTags.IsEmpty())
	{
		DrawText(PerkTags, FLinearColor(0.6f, 0.9f, 1.f), X, Y, Small, 1.1f * S);
	}
}

void ADHHUD::DrawRewards(ADHPlayerController* PC, float W, float H, float S)
{
	if (!PC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	float Y = H * 0.5f - 30.f * S;
	for (int32 i = PC->Pops.Num() - 1; i >= 0; --i)
	{
		const FDHRewardPop& Pop = PC->Pops[i];
		const float Age = Now - Pop.Time;
		if (Age > 1.6f || Age < 0.f)
		{
			continue;
		}
		FLinearColor Col = Pop.Color;
		Col.A = FMath::Clamp((1.6f - Age) / 0.5f, 0.f, 1.f);
		DrawText(Pop.Text, Col, W * 0.5f + 46.f * S, Y - Age * 30.f * S, GEngine->GetMediumFont(), 1.1f * S);
		Y -= 26.f * S;
	}
	const float StreakAge = Now - PC->StreakTime;
	if (StreakAge >= 0.f && StreakAge < 2.f && !PC->StreakText.IsEmpty())
	{
		const float Pop = 1.f + 0.35f * FMath::Max(0.f, 1.f - StreakAge * 5.f);
		const float A = FMath::Clamp((2.f - StreakAge) / 0.5f, 0.f, 1.f);
		DrawCenteredText(PC->StreakText, W * 0.5f, H * 0.36f, FLinearColor(1.f, 0.35f, 0.15f, A), 2.f * S * Pop, true);
	}
}

void ADHHUD::DrawBanner(ADHPlayerController* PC, float W, float H, float S)
{
	const float Age = GetWorld()->GetTimeSeconds() - PC->BannerTime;
	const float Life = 4.5f;
	if (Age < 0.f || Age > Life || PC->BannerTitle.IsEmpty())
	{
		return;
	}
	const float A = FMath::Min(FMath::Clamp(Age / 0.25f, 0.f, 1.f), FMath::Clamp((Life - Age) / 0.8f, 0.f, 1.f));
	const float CY = H * 0.24f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * A), 0.f, CY - 48.f * S, W, 104.f * S);
	FLinearColor Col = PC->BannerColor;
	Col.A = A;
	const float Grow = 1.f + 0.15f * FMath::Max(0.f, 1.f - Age * 4.f);
	DrawCenteredText(PC->BannerTitle, W * 0.5f, CY - 8.f * S, Col, 2.6f * S * Grow, true);
	if (!PC->BannerSub.IsEmpty())
	{
		DrawCenteredText(PC->BannerSub, W * 0.5f, CY + 34.f * S, FLinearColor(1.f, 1.f, 1.f, A * 0.9f), 1.3f * S);
	}
}

void ADHHUD::DrawBossBar(ADHGameState* GS, float W, float S)
{
	if (!GS->bBossAlive)
	{
		return;
	}
	const float BW = 640.f * S, BH = 18.f * S;
	const float X = W * 0.5f - BW * 0.5f, Y = 122.f * S;
	const bool bMatriarch = GS->BossType == EDHZombieType::Matriarch;
	DrawCenteredText(bMatriarch ? TEXT("THE MATRIARCH") : TEXT("THE BEHEMOTH"), W * 0.5f, Y - 4.f * S, bMatriarch ? FLinearColor(0.8f, 0.4f, 1.f) : FLinearColor(1.f, 0.3f, 0.2f), 1.3f * S, true);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), X, Y + 14.f * S, BW, BH);
	DrawRect(bMatriarch ? FLinearColor(0.5f, 0.12f, 0.75f) : FLinearColor(0.75f, 0.08f, 0.05f), X + 2.f, Y + 14.f * S + 2.f, (BW - 4.f) * FMath::Clamp(GS->BossHealth, 0.f, 1.f), BH - 4.f);
}

void ADHHUD::DrawMarker(const FVector& World, const FString& Label, const FLinearColor& Color, float W, float H, float S)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator CamRot = PC->PlayerCameraManager->GetCameraRotation();
	const FVector Local = CamRot.UnrotateVector(World - CamLoc);
	const float Dist = FVector::Dist(World, CamLoc) / 100.f;
	const FString Text = FString::Printf(TEXT("%s  %dm"), *Label, FMath::RoundToInt(Dist));
	const float Margin = 60.f * S;

	FVector2D P = FVector2D::ZeroVector;
	bool bOnScreen = false;
	if (Local.X > 1.f)
	{
		const FVector Proj = Project(World, false);
		P = FVector2D(Proj.X, Proj.Y);
		bOnScreen = P.X > Margin && P.X < W - Margin && P.Y > Margin && P.Y < H - Margin;
	}
	if (bOnScreen)
	{
		const float D = 9.f * S;
		DrawLine(P.X, P.Y - D, P.X + D, P.Y, Color, 3.f);
		DrawLine(P.X + D, P.Y, P.X, P.Y + D, Color, 3.f);
		DrawLine(P.X, P.Y + D, P.X - D, P.Y, Color, 3.f);
		DrawLine(P.X - D, P.Y, P.X, P.Y - D, Color, 3.f);
		DrawCenteredText(Text, P.X, P.Y - 24.f * S, Color, 1.0f * S);
		return;
	}
	// off screen: on the edge, pointing the way
	FVector2D Dir(Local.Y, -Local.Z);
	if (Local.X <= 1.f && Dir.IsNearlyZero())
	{
		Dir = FVector2D(1.f, 0.f);
	}
	Dir.Normalize();
	const FVector2D C(W * 0.5f, H * 0.5f);
	const float HalfW = W * 0.5f - Margin, HalfH = H * 0.5f - Margin;
	const float T = FMath::Min(HalfW / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Dir.X)), HalfH / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Dir.Y)));
	P = C + Dir * T;
	const FVector2D Side(-Dir.Y, Dir.X);
	const FVector2D Tip = P + Dir * 14.f * S;
	const FVector2D A = P + Side * 9.f * S;
	const FVector2D B = P - Side * 9.f * S;
	DrawLine(Tip.X, Tip.Y, A.X, A.Y, Color, 3.f);
	DrawLine(Tip.X, Tip.Y, B.X, B.Y, Color, 3.f);
	DrawLine(A.X, A.Y, B.X, B.Y, Color, 3.f);
	DrawCenteredText(Text, P.X - Dir.X * 40.f * S, P.Y - Dir.Y * 26.f * S, Color, 0.95f * S);
}

void ADHHUD::DrawWorldMarkers(ADHCharacter* C, ADHGameState* GS, float W, float H, float S)
{
	if (GS && GS->bAirdropActive)
	{
		const float Blink = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f);
		DrawMarker(FVector(GS->AirdropLocation) + FVector(0.f, 0.f, 150.f), TEXT("SUPPLY DROP"), FLinearColor(1.f, 0.35f, 0.25f, Blink), W, H, S);
	}
	// nearest trader, when it is a walk away
	const ADHTrader* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<ADHTrader> It(GetWorld()); It; ++It)
	{
		const float D = FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation());
		if (D < BestDist)
		{
			BestDist = D;
			Best = *It;
		}
	}
	if (Best && BestDist > FMath::Square(900.f) && GS && GS->Phase != EDHPhase::Horde)
	{
		DrawMarker(Best->GetActorLocation() + FVector(0.f, 0.f, 200.f), TEXT("$ TRADER"), FLinearColor(0.45f, 1.f, 0.5f, 0.75f), W, H, S);
	}
	// your turrets: belt and health over them
	APlayerController* OwnerPC = GetOwningPlayerController();
	const FVector CamLoc = OwnerPC && OwnerPC->PlayerCameraManager ? OwnerPC->PlayerCameraManager->GetCameraLocation() : C->GetActorLocation();
	const FVector CamFwd = OwnerPC && OwnerPC->PlayerCameraManager ? OwnerPC->PlayerCameraManager->GetCameraRotation().Vector() : C->GetActorForwardVector();
	for (TActorIterator<ADHBuildable> It(GetWorld()); It; ++It)
	{
		if (!It->IsTurret())
		{
			continue;
		}
		const FVector At = It->GetActorLocation() + FVector(0.f, 0.f, 110.f);
		if (FVector::DistSquared(At, CamLoc) > FMath::Square(2500.f) || FVector::DotProduct(At - CamLoc, CamFwd) <= 0.f)
		{
			continue;
		}
		const FVector P = Project(At, false);
		const bool bEmpty = It->Ammo <= 0;
		const float HP = It->Health / FMath::Max(1.f, It->MaxHealth);
		const FString Label = bEmpty ? TEXT("TURRET EMPTY - [F] 5.56") : FString::Printf(TEXT("TURRET %d"), It->Ammo);
		DrawCenteredText(Label, P.X, P.Y, bEmpty ? FLinearColor(1.f, 0.4f, 0.3f, 0.9f) : FLinearColor(0.6f, 0.9f, 1.f, 0.85f), 0.9f * S);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), P.X - 30.f * S, P.Y + 11.f * S, 60.f * S, 5.f * S);
		DrawRect(FLinearColor(0.3f, 0.9f, 0.4f), P.X - 30.f * S, P.Y + 11.f * S, 60.f * S * FMath::Clamp(HP, 0.f, 1.f), 5.f * S);
	}
}
