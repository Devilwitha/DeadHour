#include "DHHUD.h"
#include "DHInputDevice.h"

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
#include "DHZombie.h"
#include "DHArena.h"
#include "EngineUtils.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"
#include "Camera/PlayerCameraManager.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "CanvasItem.h"
#include "Misc/App.h"
#include "GenericPlatform/GenericApplication.h"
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

	/** The touch buttons the layout editor moves, at their default place: X from the right edge (from the left for the
	 *  ones by the move stick), Y from the bottom, and the radius, in 1080-tall units. */
	struct FDHTouchSlot
	{
		const TCHAR* Action;
		const TCHAR* Label;
		float X;
		float Y;
		float R;
		bool bLeft;
		float Text;
	};
	const FDHTouchSlot GTouchSlots[] =
	{
		{ TEXT("Fire"),     TEXT("FIRE"),   250.f, 300.f, 105.f, false, 2.1f },
		{ TEXT("Aim"),      TEXT("ADS"),     95.f, 480.f,  60.f, false, 1.45f },
		{ TEXT("Reload"),   TEXT("RELOAD"), 430.f, 470.f,  52.f, false, 1.45f },
		{ TEXT("Jump"),     TEXT("JUMP"),    95.f, 150.f,  60.f, false, 1.45f },
		{ TEXT("Crouch"),   TEXT("CROUCH"), 430.f, 130.f,  54.f, false, 1.45f },
		{ TEXT("Melee"),    TEXT("MELEE"),  490.f, 300.f,  48.f, false, 1.45f },
		{ TEXT("Grenade"),  TEXT("NADE"),   250.f, 530.f,  48.f, false, 1.45f },
		{ TEXT("Swap"),     TEXT("SWAP"),    95.f, 660.f,  46.f, false, 1.45f },
		{ TEXT("Interact"), TEXT("USE"),    650.f, 330.f,  56.f, false, 1.45f },
		// build mode only: left of USE, above the item row (which wraps to two rows on 16:10 screens)
		{ TEXT("Piece"),    TEXT("NEXT"),   800.f, 440.f,  46.f, false, 1.45f },
		{ TEXT("Rotate"),   TEXT("ROT"),    800.f, 300.f,  46.f, false, 1.45f },
		// sprint toggle right of the move stick
		{ TEXT("Sprint"),   TEXT("RUN"),    640.f, 420.f,  50.f, true,  1.45f },
		{ TEXT("Stick"),    TEXT("MOVE"),   260.f, 260.f, 150.f, true,  1.45f },
	};
	const int32 GNumTouchSlots = UE_ARRAY_COUNT(GTouchSlots);

	int32 FindTouchSlot(FName Action)
	{
		for (int32 i = 0; i < GNumTouchSlots; ++i)
		{
			if (Action == GTouchSlots[i].Action)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	/** Where a button sits without the player's layout, in pixels. */
	FVector2D DefaultTouchPlace(const FDHTouchSlot& Slot, float W, float H, float U, float Right)
	{
		return FVector2D(Slot.bLeft ? Slot.X * U : W - Right - Slot.X * U, H - Slot.Y * U);
	}

	/** Keeps a button of radius R whole on screen (a layout made on the cover screen, used on the inner one). */
	FVector2D ClampTouchPlace(const FVector2D& At, float R, float W, float H, float Right)
	{
		const float M = FMath::Min(R, FMath::Min(W, H) * 0.45f);
		return FVector2D(FMath::Clamp(At.X, M, FMath::Max(M, W - Right - M)), FMath::Clamp(At.Y, M, FMath::Max(M, H - M)));
	}

	/** The item row between the move stick and the right cluster: centre of button Index of Count, and its half size. */
	FVector2D TouchRowPlace(int32 Index, int32 Count, float W, float H, float U, float Right, FVector2D& OutExtent)
	{
		const float BW = 104.f * U, BH = 68.f * U, Gap = 8.f * U;
		const float Left = 590.f * U, RightEnd = W - Right - 500.f * U; // the stick area ends at ~560, CROUCH starts ~485 from the right
		const int32 PerRow = FMath::Max(1, FMath::FloorToInt((RightEnd - Left + Gap) / (BW + Gap)));
		const int32 RowIndex = Index / PerRow, Col = Index % PerRow;
		const int32 InRow = FMath::Min(PerRow, Count - RowIndex * PerRow);
		const float RowWidth = InRow * BW + (InRow - 1) * Gap;
		const float X0 = (Left + RightEnd) * 0.5f - RowWidth * 0.5f;
		OutExtent = FVector2D(BW * 0.5f, BH * 0.5f);
		return FVector2D(X0 + Col * (BW + Gap) + BW * 0.5f, H - 16.f * U - BH * 0.5f - RowIndex * (BH + Gap));
	}
}

FVector2D ADHHUD::PlaceTouchButton(FName Action, float W, float H, float U, float Right, float& OutRadius)
{
	const int32 Index = FindTouchSlot(Action);
	if (Index == INDEX_NONE)
	{
		OutRadius = 50.f * U;
		return FVector2D(W * 0.5f, H * 0.5f);
	}
	const FDHTouchSlot& Slot = GTouchSlots[Index];
	const FVector3f Layout = FDHUserSettings::Get().GetTouchLayout(Action);
	OutRadius = Slot.R * U * FMath::Clamp(Layout.Z, 0.6f, 1.6f);
	return ClampTouchPlace(DefaultTouchPlace(Slot, W, H, U, Right) + FVector2D(Layout.X, Layout.Y) * U, OutRadius, W, H, Right);
}

FVector2D ADHHUD::StickGrabHalfSize(float W, float H, float U, float Right)
{
	float R = 0.f;
	const FVector2D C = PlaceTouchButton(TEXT("Stick"), W, H, U, Right, R);
	// a thumb anywhere bottom left grabs the stick (620 x 540 around it at the default size), but never the stick
	// itself less, and never over a button: the engine's joystick takes those touches before the buttons get them
	FVector2D Half = FVector2D(310.f, 270.f) * (R / 150.f);
	auto Keep = [&](const FBox2D& Box)
	{
		if (!FBox2D(C - Half, C + Half).Intersect(Box))
		{
			return;
		}
		const float GapX = Box.Min.X > C.X ? Box.Min.X - C.X : (Box.Max.X < C.X ? C.X - Box.Max.X : 0.f);
		const float GapY = Box.Min.Y > C.Y ? Box.Min.Y - C.Y : (Box.Max.Y < C.Y ? C.Y - Box.Max.Y : 0.f);
		const float NewX = FMath::Max(GapX, R), NewY = FMath::Max(GapY, R);
		// the box stays centred on the stick: give up width or height, whichever keeps more of it
		if (NewX * Half.Y >= Half.X * NewY)
		{
			Half.X = FMath::Min(Half.X, NewX);
		}
		else
		{
			Half.Y = FMath::Min(Half.Y, NewY);
		}
	};
	for (int32 i = 0; i < GNumTouchSlots; ++i)
	{
		if (FName(GTouchSlots[i].Action) != TEXT("Stick"))
		{
			float BR = 0.f;
			const FVector2D P = PlaceTouchButton(GTouchSlots[i].Action, W, H, U, Right, BR);
			Keep(FBox2D(P - FVector2D(BR, BR), P + FVector2D(BR, BR)));
		}
	}
	Keep(FBox2D(FVector2D(590.f * U, H - 160.f * U), FVector2D(FMath::Max(590.f * U, W - Right - 500.f * U), H))); // item row
	Keep(FBox2D(FVector2D(W - Right - 98.f * U, 22.f * U), FVector2D(W - Right - 22.f * U, 98.f * U)));         // pause
	return Half;
}

float ADHHUD::GetTouchUnit() const
{
	return UnitS0 * FDHUserSettings::Get().ButtonScale;
}

void ADHHUD::BeginLayoutEdit()
{
	bLayoutEdit = true;
	LayoutSelected = 0;
	LayoutFinger = -1;
}

void ADHHUD::EndLayoutEdit()
{
	bLayoutEdit = false;
	LayoutFinger = -1;
	LayoutTools.Reset();
}

bool ADHHUD::LayoutTouch(int32 Finger, ETouchType::Type Type, const FVector2D& Pos)
{
	if (!bLayoutEdit || LastW <= 0.f || LastH <= 0.f)
	{
		return false;
	}
	FDHUserSettings& Set = FDHUserSettings::Get();
	const float U = GetTouchUnit();
	if (Type == ETouchType::Began)
	{
		for (const FDHTouchButton& B : LayoutTools)
		{
			if (FMath::Abs(Pos.X - B.Center.X) <= B.Extent.X && FMath::Abs(Pos.Y - B.Center.Y) <= B.Extent.Y)
			{
				if (B.Action == TEXT("LayDone"))
				{
					return true;
				}
				if (B.Action == TEXT("LayReset"))
				{
					Set.TouchLayout.Reset();
				}
				else
				{
					const FName Action = GTouchSlots[LayoutSelected].Action;
					FVector3f Layout = Set.GetTouchLayout(Action);
					Layout.Z = FMath::Clamp(FMath::RoundToFloat((Layout.Z + (B.Action == TEXT("LayPlus") ? 0.1f : -0.1f)) * 10.f) / 10.f, 0.6f, 1.6f);
					Set.TouchLayout.Add(Action, Layout);
				}
				++Set.TouchLayoutStamp;
				return false;
			}
		}
		// the button the finger is closest to, measured in its own size (a small one next to the stick wins)
		int32 Best = INDEX_NONE;
		float BestScore = 1.25f;
		for (int32 i = 0; i < GNumTouchSlots; ++i)
		{
			float R = 0.f;
			const FVector2D P = PlaceTouchButton(GTouchSlots[i].Action, LastW, LastH, U, TouchRight, R);
			const float Score = FVector2D::Distance(Pos, P) / FMath::Max(R, 1.f);
			if (Score < BestScore)
			{
				BestScore = Score;
				Best = i;
			}
		}
		if (Best != INDEX_NONE)
		{
			float R = 0.f;
			LayoutSelected = Best;
			LayoutFinger = Finger;
			LayoutGrab = Pos - PlaceTouchButton(GTouchSlots[Best].Action, LastW, LastH, U, TouchRight, R);
		}
		return false;
	}
	if (Finger != LayoutFinger)
	{
		return false;
	}
	if (Type == ETouchType::Ended)
	{
		LayoutFinger = -1;
		return false;
	}
	// moved: the button follows the finger, stored against its default place in 1080-tall units
	const FDHTouchSlot& Slot = GTouchSlots[LayoutSelected];
	FVector3f Layout = Set.GetTouchLayout(Slot.Action);
	const float R = Slot.R * U * Layout.Z;
	const FVector2D Want = ClampTouchPlace(Pos - LayoutGrab, R, LastW, LastH, TouchRight);
	const FVector2D Offset = (Want - DefaultTouchPlace(Slot, LastW, LastH, U, TouchRight)) / FMath::Max(U, 0.01f);
	Layout.X = FMath::RoundToFloat(Offset.X);
	Layout.Y = FMath::RoundToFloat(Offset.Y);
	Set.TouchLayout.Add(Slot.Action, Layout);
	++Set.TouchLayoutStamp;
	return false;
}

void ADHHUD::DrawLayoutEditor(float W, float H, float S0)
{
	EditorButtons.Reset();
	TouchButtons.Reset();
	LayoutTools.Reset();
	const FDHUserSettings& Set = FDHUserSettings::Get();
	const float U = S0 * Set.ButtonScale;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, W, H);

	// what stays where it is, faint: the item row and the pause button
	const FLinearColor Faint(1.f, 1.f, 1.f, 0.3f);
	static const TCHAR* RowLabels[] = { TEXT("HEAL"), TEXT("EAT"), TEXT("DRINK"), TEXT("LIGHT"), TEXT("BUILD"), TEXT("SPARE"), TEXT("BAG"), TEXT("READY") };
	for (int32 i = 0; i < UE_ARRAY_COUNT(RowLabels); ++i)
	{
		FVector2D Ext;
		const FVector2D P = TouchRowPlace(i, UE_ARRAY_COUNT(RowLabels), W, H, U, TouchRight, Ext);
		DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.35f), P.X - Ext.X, P.Y - Ext.Y, Ext.X * 2.f, Ext.Y * 2.f);
		DrawFrame(P.X - Ext.X, P.Y - Ext.Y, Ext.X * 2.f, Ext.Y * 2.f, Faint, 1.f);
		DrawCenteredText(RowLabels[i], P.X, P.Y, Faint, 1.3f * U);
	}
	const FVector2D PauseAt(W - TouchRight - 60.f * U, 60.f * U);
	DrawFrame(PauseAt.X - 38.f * U, PauseAt.Y - 38.f * U, 76.f * U, 76.f * U, Faint, 1.f);
	DrawCenteredText(TEXT("II"), PauseAt.X, PauseAt.Y, Faint, 1.45f * U);

	// where a thumb grabs the move stick
	{
		float R = 0.f;
		const FVector2D P = PlaceTouchButton(TEXT("Stick"), W, H, U, TouchRight, R);
		const FVector2D Half = StickGrabHalfSize(W, H, U, TouchRight);
		const float X0 = FMath::Max(0.f, P.X - Half.X), Y0 = FMath::Max(0.f, P.Y - Half.Y);
		const float X1 = FMath::Min(W, P.X + Half.X), Y1 = FMath::Min(H, P.Y + Half.Y);
		DrawRect(FLinearColor(0.35f, 0.65f, 1.f, 0.07f), X0, Y0, X1 - X0, Y1 - Y0);
		DrawFrame(X0, Y0, X1 - X0, Y1 - Y0, FLinearColor(0.35f, 0.65f, 1.f, 0.35f), 1.f);
	}

	// the buttons, the marked one glowing and on top; a red rim where two overlap (a thumb would hit both)
	FVector2D Places[GNumTouchSlots];
	float Radii[GNumTouchSlots];
	for (int32 i = 0; i < GNumTouchSlots; ++i)
	{
		Places[i] = PlaceTouchButton(GTouchSlots[i].Action, W, H, U, TouchRight, Radii[i]);
	}
	for (int32 Pass = 0; Pass < GNumTouchSlots; ++Pass)
	{
		const int32 i = Pass == GNumTouchSlots - 1 ? LayoutSelected : (Pass >= LayoutSelected ? Pass + 1 : Pass);
		const FDHTouchSlot& Slot = GTouchSlots[i];
		const bool bStick = FName(Slot.Action) == TEXT("Stick");
		const bool bSelected = i == LayoutSelected;
		const FVector2D P = Places[i];
		const float R = Radii[i];
		bool bOverlap = false;
		for (int32 j = 0; j < GNumTouchSlots && !bStick; ++j)
		{
			bOverlap |= j != i && FName(GTouchSlots[j].Action) != TEXT("Stick") && FVector2D::Distance(P, Places[j]) < (R + Radii[j]) * 0.95f;
		}
		const float Size = Set.GetTouchLayout(Slot.Action).Z;
		const FLinearColor Fill = bSelected ? FLinearColor(0.95f, 0.5f, 0.12f, 0.3f + 0.2f * Pulse) : FLinearColor(0.02f, 0.025f, 0.035f, 0.55f);
		const FLinearColor Edge = bOverlap ? FLinearColor(1.f, 0.2f, 0.15f, 1.f) : bSelected ? FLinearColor(1.f, 0.72f, 0.3f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.7f);
		DrawDisc(P, R, Fill);
		if (bStick)
		{
			DrawRing(P, R * 0.4f, Edge, FMath::Max(1.5f, 2.f * U)); // the thumb
		}
		DrawRing(P, R, Edge, FMath::Max(1.5f, (bSelected ? 3.f : 2.f) * U));
		DrawCenteredText(Slot.Label, P.X, bStick ? P.Y + R * 0.68f : P.Y, FLinearColor::White, Slot.Text * FMath::Clamp(Size, 0.8f, 1.25f) * U);
	}

	// toolbar on top: what to do, the size of the marked button, back to the defaults, done
	const FDHTouchSlot& Marked = GTouchSlots[LayoutSelected];
	struct FTool { FName Action; FString Label; float Width; bool bAccent; };
	const FTool Tools[] =
	{
		{ TEXT("LayMinus"), TEXT("-"), 90.f, false },
		{ NAME_None, FString::Printf(TEXT("%s  %d %%"), Marked.Label, FMath::RoundToInt(Set.GetTouchLayout(Marked.Action).Z * 100.f)), 250.f, false },
		{ TEXT("LayPlus"), TEXT("+"), 90.f, false },
		{ TEXT("LayReset"), TEXT("STANDARD"), 210.f, false },
		{ TEXT("LayDone"), TEXT("FERTIG"), 200.f, true },
	};
	const float S = S0;
	const float Gap = 12.f * S, BH = 66.f * S;
	float Total = -Gap;
	for (const FTool& T : Tools)
	{
		Total += T.Width * S + Gap;
	}
	const float PanelW = Total + 40.f * S, PanelY = 14.f * S;
	DrawPanel((W - PanelW) * 0.5f, PanelY, PanelW, 172.f * S, S, FLinearColor(0.95f, 0.6f, 0.2f));
	DrawCenteredText(TEXT("BUTTONS ANORDNEN"), W * 0.5f, PanelY + 32.f * S, FLinearColor(1.f, 0.8f, 0.45f), 1.6f * S);
	DrawCenteredText(TEXT("Ziehe die Buttons an ihren Platz.  - / +  aendert den markierten."), W * 0.5f, PanelY + 66.f * S, FLinearColor(0.85f, 0.85f, 0.85f), 1.05f * S);
	float X = (W - Total) * 0.5f;
	const float Y = PanelY + 90.f * S;
	for (const FTool& T : Tools)
	{
		const float TW = T.Width * S;
		if (!T.Action.IsNone())
		{
			FDHTouchButton B;
			B.Action = T.Action;
			B.Center = FVector2D(X + TW * 0.5f, Y + BH * 0.5f);
			B.Extent = FVector2D(TW * 0.5f, BH * 0.5f);
			B.Radius = B.Extent.GetMax();
			LayoutTools.Add(B);
			DrawRect(T.bAccent ? FLinearColor(0.9f, 0.5f, 0.12f, 0.9f) : FLinearColor(1.f, 1.f, 1.f, 0.12f), X, Y, TW, BH);
			DrawFrame(X, Y, TW, BH, FLinearColor(1.f, 1.f, 1.f, 0.5f), FMath::Max(1.f, 1.5f * S));
		}
		const bool bSign = T.Label.Len() == 1;
		DrawCenteredText(T.Label, X + TW * 0.5f, Y + BH * 0.5f, FLinearColor::White, (bSign ? 1.3f : 1.35f) * S, bSign);
		X += TW + Gap;
	}
}

void ADHHUD::DrawCenteredText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bLarge)
{
	UFont* Font = bLarge ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
	float TW = 0.f, TH = 0.f;
	GetTextSize(Text, TW, TH, Font, Scale);
	DrawText(Text, Color, X - TW * 0.5f, Y - TH * 0.5f, Font, Scale);
}

void ADHHUD::DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	if (Canvas && Canvas->DefaultTexture)
	{
		FCanvasNGonItem Disc(Center, FVector2D(Radius, Radius), 32, Canvas->DefaultTexture->GetResource(), Color);
		Disc.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Disc);
	}
}

void ADHHUD::DrawRing(const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness)
{
	const int32 Segments = 32;
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments, A1 = 2.f * PI * (i + 1) / Segments;
		DrawLine(Center.X + FMath::Cos(A0) * Radius, Center.Y + FMath::Sin(A0) * Radius, Center.X + FMath::Cos(A1) * Radius, Center.Y + FMath::Sin(A1) * Radius, Color, Thickness);
	}
}

void ADHHUD::DrawFrame(float X, float Y, float BW, float BH, const FLinearColor& Color, float Thickness)
{
	DrawLine(X, Y, X + BW, Y, Color, Thickness);
	DrawLine(X, Y + BH, X + BW, Y + BH, Color, Thickness);
	DrawLine(X, Y, X, Y + BH, Color, Thickness);
	DrawLine(X + BW, Y, X + BW, Y + BH, Color, Thickness);
}

FString ADHHUD::Key(const TCHAR* KeyName) const
{
	return bTouchLayout ? FString() : FString::Printf(TEXT("[%s] "), bGamepad ? DHInput::PadName(KeyName) : KeyName);
}

void ADHHUD::DrawFps(float W, float S)
{
	const float Delta = (float)FApp::GetDeltaTime();
	if (Delta > 0.f)
	{
		FpsAverage = FpsAverage <= 0.f ? 1.f / Delta : FMath::Lerp(FpsAverage, 1.f / Delta, 0.05f);
	}
	const FLinearColor Col = FpsAverage >= 50.f ? FLinearColor(0.5f, 1.f, 0.5f) : (FpsAverage >= 28.f ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor(1.f, 0.35f, 0.3f));
	DrawText(FString::Printf(TEXT("%d FPS"), FMath::RoundToInt(FpsAverage)), Col, W * 0.5f + 270.f * S, 14.f * S, GEngine->GetSmallFont(), 1.1f * S);
}

void ADHHUD::DrawBar(float X, float Y, float BW, float BH, float Pct, const FLinearColor& Color, const FString& Label, float S)
{
	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.65f), X, Y, BW, BH);
	const float Fill = (BW - 4.f) * FMath::Clamp(Pct, 0.f, 1.f);
	DrawRect(Color, X + 2.f, Y + 2.f, Fill, BH - 4.f);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.14f), X + 2.f, Y + 2.f, Fill, (BH - 4.f) * 0.4f); // sheen on the upper part
	DrawFrame(X, Y, BW, BH, FLinearColor(1.f, 1.f, 1.f, 0.1f), 1.f);
	DrawText(Label, FLinearColor::White, X + 6.f * S, Y + 1.f, GEngine->GetSmallFont(), 1.1f * S);
}

void ADHHUD::DrawPanel(float X, float Y, float BW, float BH, float S, const FLinearColor& Accent)
{
	DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.6f), X, Y, BW, BH);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.08f), X, Y, BW, 1.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), X, Y + BH - 1.f, BW, 1.f);
	if (Accent.A > 0.f)
	{
		DrawRect(Accent, X, Y, BW, FMath::Max(2.f, 3.f * S));
	}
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
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwningPlayerController());
	bTouchLayout = (PC && PC->ShouldShowTouchControls()) || bLayoutEdit;
	// layout is in 1080-tall units; the HUD size option (bigger by default on phones) scales text and panels.
	// Touch screens narrower than 16:10 (a foldable's inner display) shrink it so everything keeps apart.
	const float S0 = H / 1080.f * (bTouchLayout ? FDHUserSettings::LayoutFit(W, H) : 1.f);
	const float S = S0 * FDHUserSettings::Get().HudScale;
	UnitS0 = S0;
	bGamepad = !bTouchLayout && DHInput::IsUsingGamepad();
	// Touch: Android takes touches that start in a strip along the side edges for its back gesture (about 30 dp,
	// 78 px on a 1248 px tall phone), so nothing to tap sits there. Turned round, the camera cutout comes on top.
	TouchRight = 0.f;
	if (bTouchLayout)
	{
		const float RealNow = GetWorld()->GetRealTimeSeconds();
		if (RealNow - SafeCheckTime > 1.f || RealNow < SafeCheckTime)
		{
			SafeCheckTime = RealNow;
			FDisplayMetrics Metrics;
			FDisplayMetrics::RebuildDisplayMetrics(Metrics);
			SafeRightShare = Metrics.PrimaryDisplayWidth > 0 ? FMath::Clamp((float)Metrics.TitleSafePaddingSize.Z / Metrics.PrimaryDisplayWidth, 0.f, 0.15f) : 0.f;
		}
		TouchRight = 45.f * S0 + SafeRightShare * W;
	}
	ADHCharacter* C = Cast<ADHCharacter>(GetOwningPawn());
	ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const float Now = GetWorld()->GetTimeSeconds();
	MinimapRect = FBox2D(ForceInit);
	ScreenBottom = 0.f;
	LastW = W;
	LastH = H;
	if (bLayoutEdit)
	{
		DrawLayoutEditor(W, H, S0); // over the game or the main menu's city, the menu is hidden meanwhile
		return;
	}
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
	// where the last hit came from: a red wedge around the crosshair, pointing at the shooter
	if (PC && PC->GetPawn() && !PC->DamageFrom.IsZero() && Now - PC->DamageFromTime < 1.8f)
	{
		const float Fade = 1.f - (Now - PC->DamageFromTime) / 1.8f;
		const FVector ToSource = PC->DamageFrom - PC->GetPawn()->GetActorLocation();
		const float Angle = FMath::DegreesToRadians(ToSource.Rotation().Yaw - PC->GetControlRotation().Yaw);
		const FVector2D Dir(FMath::Sin(Angle), -FMath::Cos(Angle));
		const FVector2D Side(-Dir.Y, Dir.X);
		const FVector2D Center(W * 0.5f, H * 0.5f);
		const float Radius = 170.f * S0;
		auto Wedge = [&](float Grow, const FLinearColor& Col)
		{
			const FVector2D Tip = Center + Dir * (Radius + 46.f * S0 + Grow);
			const FVector2D BaseL = Center + Dir * (Radius - Grow) + Side * (42.f * S0 + Grow);
			const FVector2D BaseR = Center + Dir * (Radius - Grow) - Side * (42.f * S0 + Grow);
			const FVector2D Notch = Center + Dir * (Radius + 12.f * S0);
			for (const FVector2D& Base : { BaseL, BaseR })
			{
				FCanvasTriangleItem Tri(Tip, Base, Notch, Canvas->DefaultTexture->GetResource());
				Tri.SetColor(Col);
				Tri.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Tri);
			}
		};
		Wedge(3.f * S0, FLinearColor(0.f, 0.f, 0.f, 0.5f * Fade));
		Wedge(0.f, FLinearColor(0.95f, 0.08f, 0.05f, 0.85f * Fade));
	}

	if (GS)
	{
		DrawTopBar(GS, W, S);
		DrawBossBar(GS, W, S);
	}
	if (C && !C->bDead && !C->IsPanelOpen() && !C->IsScoped())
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
			DrawWeaponEditor(C, W, H, FMath::Min(S, S0 * 1.2f));
		}
		else if (!C->IsScreenOpen())
		{
			EditorButtons.Reset();
			DrawCrosshair(C, W, H, S);
			DrawHitMarker(PC, W, H, S);
			DrawDamageNumbers(PC, W, H, S);
			DrawVitals(C, W, H, S);
			DrawWeaponInfo(C, W, H, S);
			DrawPrompts(C, W, H, S);
			DrawDowned(C, W, H, S);
			DrawRewards(PC, W, H, S);
			if (!GS || (!GS->bWaves && !GS->bCampaign))
			{
				DrawTips(C, PC, GS, W, H, S); // they are about looting and the day
			}
			if (!C->IsScoped())
			{
				DrawMinimap(C, GS, W, H, S);
			}
		}
		DrawProgress(C, PC, W, H, S);
		if (C->IsScreenOpen())
		{
			// inventory / map on top of everything but the messages
			const float PS = FMath::Min(S, S0 * 1.2f);
			switch (C->GetScreen())
			{
			case ADHCharacter::EDHScreen::Map:   DrawMapScreen(C, GS, W, H, PS); break;
			case ADHCharacter::EDHScreen::Craft: DrawCraftScreen(C, W, H, PS); break;
			case ADHCharacter::EDHScreen::Chest: DrawChestScreen(C, W, H, PS); break;
			default:                             DrawInventoryScreen(C, W, H, PS); break;
			}
		}
	}
	else
	{
		EditorButtons.Reset();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), 0.f, 0.f, W, H);
		DrawCenteredText(TEXT("YOU DIED"), W * 0.5f, H * 0.42f, FLinearColor(0.9f, 0.1f, 0.1f), 3.f * S, true);
		const bool bWaveMode = GS && GS->bWaves;
		DrawCenteredText(GS && GS->bCampaign ? (GS->Stage == DHStage::Wiped ? TEXT("Alle gefallen - das Kapitel beginnt von vorn.") : TEXT("Du kommst gleich neben den anderen zurueck - wenn sie durchhalten."))
			: bWaveMode ? (GetNetMode() == NM_Standalone ? TEXT("Overrun.") : TEXT("You are back when the wave is over - if anyone holds out."))
			: GetNetMode() == NM_Standalone ? TEXT("The run is over.") : TEXT("Your gear is in a bag where you fell. Respawning..."),
			W * 0.5f, H * 0.5f, FLinearColor::White, 1.4f * S);
	}

	const bool bEscaped = GS && GS->bCampaign && GS->Stage == DHStage::Escaped;
	if (bEscaped)
	{
		DrawCampaignEnd(GS, W, H, S);
	}
	if (PC)
	{
		if (!bEscaped)
		{
			DrawBanner(PC, W, H, S);
		}
		DrawNightReport(PC, W, H, S);
		DrawMessages(PC, W, H, S);
		if (bTouchLayout)
		{
			DrawTouchButtons(C, W, H, S0); // buttons have their own size option
		}
		else
		{
			TouchButtons.Reset();
		}
	}
	// flashbang: everything goes white, then fades back
	if (C && !C->bDead)
	{
		const float Blind = C->GetBlindAlpha();
		if (Blind > 0.f)
		{
			DrawRect(FLinearColor(1.f, 1.f, 0.97f, Blind), 0.f, 0.f, W, H);
		}
	}
	if (FDHUserSettings::Get().bShowFps)
	{
		DrawFps(W, S);
	}
}

namespace
{
	// new tips go at the end: the bits players have already seen are saved (TipsSeen)
	enum EDHTip : int32 { TipLoot, TipVitals, TipBleed, TipBuild, TipDusk, TipHorde, TipTrader, TipPerk, TipAmmo, TipDark, TipInfect, TipAim, TipCount };
}

int32 ADHHUD::PickTip(ADHCharacter* C, ADHPlayerController* PC, ADHGameState* GS, float Now)
{
	const int32 Seen = FDHUserSettings::Get().TipsSeen;
	auto Fresh = [Seen](int32 Tip) { return (Seen & (1 << Tip)) == 0; };
	if (TipPawn.Get() != C)
	{
		TipPawn = C;
		TipPawnSince = Now;
	}
	const float Alive = Now - TipPawnSince;
	if (Alive < 4.f)
	{
		return -1; // let the player look around first
	}
	const UDHSurvivalComponent* V = C->Survival;
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	const float T = GS->TimeOfDay;
	// the trader is looked up once a second
	if (Fresh(TipTrader) && Now >= TipTraderCheck)
	{
		TipTraderCheck = Now + 1.f;
		bTipNearTrader = false;
		for (TActorIterator<ADHTrader> It(GetWorld()); It; ++It)
		{
			bTipNearTrader |= FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation()) < FMath::Square(1200.f);
		}
	}
	// the urgent ones first
	if (Fresh(TipBleed) && V->bBleeding) return TipBleed;
	if (Fresh(TipInfect) && V->bInfected) return TipInfect;
	if (Fresh(TipHorde) && GS->Phase == EDHPhase::Horde) return TipHorde;
	if (Fresh(TipDusk) && GS->Phase == EDHPhase::Dusk) return TipDusk;
	if (Fresh(TipVitals) && (V->Hunger < 45.f || V->Thirst < 45.f)) return TipVitals;
	if (Fresh(TipAmmo) && C->CurrentWeapon().MagSize > 0 && C->ReserveAmmo() == 0 && C->CurrentMag() <= C->CurrentWeapon().MagSize / 3) return TipAmmo;
	if (Fresh(TipPerk) && PS && PS->PerkPoints > 0) return TipPerk;
	// touch: after the first few kills, how to aim while firing
	if (Fresh(TipAim) && bTouchLayout && PS && PS->ZombieKills >= 3) return TipAim;
	if (Fresh(TipDark) && (T >= 20.f || T < 5.f) && !C->bFlashlightOn) return TipDark;
	if (Fresh(TipTrader) && bTipNearTrader) return TipTrader;
	if (Fresh(TipLoot)) return TipLoot;
	if (Fresh(TipBuild) && !Fresh(TipLoot) && Alive > 70.f && GS->Phase == EDHPhase::Day
		&& (C->Inventory->GetCount(EDHItem::Wood) >= 2 || C->Inventory->GetCount(EDHItem::Scrap) >= 2)) return TipBuild;
	return -1;
}

void ADHHUD::DrawTips(ADHCharacter* C, ADHPlayerController* PC, ADHGameState* GS, float W, float H, float S)
{
	FDHUserSettings& Settings = FDHUserSettings::Get();
	if (!Settings.bTips || !C || !PC || !GS || C->IsBuildMode())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (TipShowing < 0)
	{
		const int32 Tip = Now >= TipNextAllowed ? PickTip(C, PC, GS, Now) : -1;
		if (Tip < 0)
		{
			return;
		}
		TipShowing = Tip;
		TipShownAt = Now;
		Settings.TipsSeen |= 1 << Tip;
		Settings.Save();
	}
	const float Age = Now - TipShownAt;
	const float Duration = 9.f;
	if (Age > Duration)
	{
		TipShowing = -1;
		TipNextAllowed = Now + 25.f;
		return;
	}

	// the right button names for the device in use (rebuilt every frame, the player may switch)
	auto Btn = [this](const TCHAR* Pc, const TCHAR* Pad, const TCHAR* Touch) -> FString
	{
		return bTouchLayout ? FString(Touch) : bGamepad ? FString(Pad) : FString(Pc);
	};
	FString Title, Body, Keys;
	switch (TipShowing)
	{
	case TipLoot:
		Title = TEXT("LOOT TO LIVE");
		Body = TEXT("Search houses, cars and crates for food, water and ammo.");
		Keys = Btn(TEXT("[F] search   [I] inventory   [M] map"), TEXT("[Y] search   [View] inventory and map"), TEXT("USE searches, BAG opens your pack, tap the minimap for the map"));
		break;
	case TipVitals:
		Title = TEXT("HUNGER AND THIRST");
		Body = TEXT("Both bars drop over time. When one runs empty you lose health.");
		Keys = Btn(TEXT("[3] eat   [4] drink"), TEXT("D-pad left uses what you need most"), TEXT("Tap EAT or DRINK"));
		break;
	case TipBleed:
		Title = TEXT("BLEEDING");
		Body = TEXT("You keep losing health until the wound is bandaged.");
		Keys = Btn(TEXT("[5] bandage   [6] medkit"), TEXT("D-pad left"), TEXT("Tap HEAL"));
		break;
	case TipBuild:
		Title = TEXT("BUILD DEFENSES");
		Body = TEXT("Wood and scrap make barricades, spikes and walls. Block the doors before midnight.");
		Keys = Btn(TEXT("[B] build mode   [E] next piece   [Q] rotate"), TEXT("D-pad up: build mode"), TEXT("Tap BUILD"));
		break;
	case TipDusk:
		Title = TEXT("DUSK");
		Body = TEXT("The horde comes at midnight. Pick a building, block the ways in, stock up on ammo.");
		break;
	case TipHorde:
		Title = TEXT("THE HORDE");
		Body = TEXT("Hold out until dawn. If they break through, fall back and keep moving.");
		break;
	case TipTrader:
		Title = TEXT("TRADER");
		Body = TEXT("Sell what you do not need, buy weapons, ammo and gear.");
		Keys = Btn(TEXT("[F] trade"), TEXT("[Y] trade"), TEXT("Tap USE to trade"));
		break;
	case TipPerk:
		Title = TEXT("LEVEL UP");
		Body = TEXT("Pick a perk to get stronger.");
		Keys = Btn(TEXT("[U] perks"), TEXT("[Y] perks"), TEXT("Tap PERK"));
		break;
	case TipAmmo:
		Title = TEXT("LOW ON AMMO");
		Body = TEXT("Police lockers, gun stores and the ammo boxes at checkpoints have more.");
		Keys = Btn(TEXT("[V] melee   [2] other weapon"), TEXT("[R3] melee   [RB] other weapon"), TEXT("MELEE and SWAP save bullets"));
		break;
	case TipInfect:
		Title = TEXT("INFECTED");
		Body = TEXT("A bite got infected. You slowly lose health and get hungry faster until you take antibiotics.");
		Keys = Btn(TEXT("[7] antibiotics"), TEXT("D-pad left uses what you need most"), TEXT("Tap CURE"));
		break;
	case TipAim:
		Title = TEXT("SHOOT AND AIM");
		Body = TEXT("Keep FIRE held and aim with a second finger, or drag FIRE itself.");
		Keys = TEXT("Auto-fire: Settings > Touch");
		break;
	case TipDark:
		Title = TEXT("NIGHT");
		Body = TEXT("In the dark the infected spot you later, but you see less too.");
		Keys = Btn(TEXT("[L] flashlight"), TEXT("D-pad down: flashlight"), TEXT("Tap LIGHT for the flashlight"));
		break;
	default:
		TipShowing = -1;
		return;
	}

	// PC: slides in from the right under the minimap. Phones: under the left column, clear of the thumb buttons
	const float In = FMath::Clamp(Age / 0.3f, 0.f, 1.f) * FMath::Clamp((Duration - Age) / 0.3f, 0.f, 1.f);
	const float Slide = (1.f - FMath::InterpEaseOut(0.f, 1.f, In, 2.f)) * 60.f * S;
	const float BW = (bTouchLayout ? 380.f : 470.f) * S;
	float X, Top;
	if (bTouchLayout)
	{
		X = 14.f * S - Slide;
		Top = FMath::Max(TouchColumnBottom, 200.f * S) + 10.f * S;
	}
	else
	{
		X = (MinimapRect.bIsValid ? MinimapRect.Max.X + 3.f * S : W - 21.f * S) - BW + Slide;
		Top = MinimapRect.bIsValid ? MinimapRect.Max.Y + 62.f * S : 330.f * S;
	}
	UFont* Small = GEngine->GetSmallFont();
	// wrap to the panel width
	auto Wrap = [this, Small, BW, S](const FString& Text, float Scale)
	{
		TArray<FString> Out, Words;
		Text.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			float TW = 0.f, TH = 0.f;
			GetTextSize(Try, TW, TH, Small, Scale);
			if (TW > BW - 28.f * S && !Line.IsEmpty())
			{
				Out.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Try;
			}
		}
		if (!Line.IsEmpty())
		{
			Out.Add(Line);
		}
		return Out;
	};
	const TArray<FString> Lines = Wrap(Body, 1.15f * S);
	const TArray<FString> KeyLines = Wrap(Keys, 1.1f * S);
	const float LineH = 22.f * S;
	const float BH = 44.f * S + (Lines.Num() + KeyLines.Num()) * LineH + (KeyLines.Num() > 0 ? 6.f * S : 0.f) + 6.f * S;
	DrawPanel(X, Top, BW, BH, S, FLinearColor(1.f, 0.78f, 0.3f, 0.9f * In));
	const float A = In;
	DrawText(TEXT("TIP  ") + Title, FLinearColor(1.f, 0.82f, 0.4f, A), X + 14.f * S, Top + 12.f * S, Small, 1.2f * S);
	float Y = Top + 40.f * S;
	for (const FString& Line : Lines)
	{
		DrawText(Line, FLinearColor(0.92f, 0.92f, 0.92f, A), X + 14.f * S, Y, Small, 1.15f * S);
		Y += LineH;
	}
	Y += 6.f * S;
	for (const FString& Line : KeyLines)
	{
		DrawText(Line, FLinearColor(0.6f, 0.9f, 1.f, A), X + 14.f * S, Y, Small, 1.1f * S);
		Y += LineH;
	}
	// a thin bar runs down while it shows
	DrawRect(FLinearColor(1.f, 0.78f, 0.3f, 0.6f * A), X, Top + BH - 2.f * S, BW * (1.f - Age / Duration), 2.f * S);
}

void ADHHUD::DrawTopBar(ADHGameState* GS, float W, float S)
{
	if (GS->bCampaign)
	{
		DrawCampaignBar(GS, W, S);
		return;
	}
	if (GS->bWaves)
	{
		// Last Stand: the wave, and what is left of it (or the break before the next)
		const FLinearColor Red(1.f, 0.18f, 0.12f);
		DrawPanel(W * 0.5f - 220.f * S, 10.f * S, 440.f * S, 74.f * S, S, FLinearColor(Red.R, Red.G, Red.B, 0.85f));
		DrawCenteredText(GS->Wave > 0 ? FString::Printf(TEXT("WAVE %d"), GS->Wave) : TEXT("LAST STAND"), W * 0.5f, 32.f * S, Red, 1.6f * S, true);
		const FString Sub = GS->WaveBreak > 0.f || GS->Wave == 0
			? FString::Printf(TEXT("Next wave in %d s"), FMath::CeilToInt(GS->WaveBreak))
			: FString::Printf(TEXT("Infected left: %d"), GS->WaveLeft);
		DrawCenteredText(Sub, W * 0.5f, 66.f * S, FLinearColor::White, 1.1f * S);
		// the power-ups that last, with their seconds
		float Y = 100.f * S;
		FString On;
		if (GS->DoubleScoreLeft() > 0.f)
		{
			On += FString::Printf(TEXT("DOUBLE SCORE %d"), FMath::CeilToInt(GS->DoubleScoreLeft()));
		}
		if (GS->KillshotLeft() > 0.f)
		{
			On += FString::Printf(TEXT("%sKILLSHOT %d"), On.IsEmpty() ? TEXT("") : TEXT("      "), FMath::CeilToInt(GS->KillshotLeft()));
		}
		if (!On.IsEmpty())
		{
			const float Pulse = 0.8f + 0.2f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f);
			DrawCenteredText(On, W * 0.5f, Y, FLinearColor(1.f, 0.85f, 0.3f, Pulse), 1.3f * S, true);
			Y += 36.f * S;
		}
		DrawWaveTeam(GS, W, Y, S);
		return;
	}
	FLinearColor PhaseColor = FLinearColor(1.f, 0.9f, 0.5f);
	FString Next;
	switch (GS->Phase)
	{
	case EDHPhase::Day:   PhaseColor = FLinearColor(1.f, 0.9f, 0.5f); Next = TEXT("Dusk in "); break;
	case EDHPhase::Dusk:
		PhaseColor = FLinearColor(1.f, 0.5f, 0.2f);
		Next = GS->HordeYaws.Num() > 0 ? FString::Printf(TEXT("HORDE from %s in "), *GS->HordeFromText(true)) : TEXT("HORDE in ");
		break;
	case EDHPhase::Horde: PhaseColor = FLinearColor(1.f, 0.15f, 0.1f); Next = TEXT("Dawn in "); break;
	case EDHPhase::Dawn:  PhaseColor = FLinearColor(0.6f, 0.85f, 1.f); Next = TEXT("Day in "); break;
	}

	DrawPanel(W * 0.5f - 260.f * S, 10.f * S, 520.f * S, 74.f * S, S, FLinearColor(PhaseColor.R, PhaseColor.G, PhaseColor.B, 0.85f));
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
	if (GS->Weather != EDHWeather::Clear)
	{
		Sub += TEXT("    ") + DHData::WeatherName(GS->Weather);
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

const FString& ADHHUD::GetLanAddress()
{
	if (!bLanAddressRead)
	{
		bLanAddressRead = true;
		// the first private IPv4 address, home networks (192.168) first: a PC with VPN or virtual adapters has several
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		TArray<TSharedPtr<FInternetAddr>> Addresses;
		if (Sockets && Sockets->GetLocalAdapterAddresses(Addresses))
		{
			int32 BestRank = 0;
			for (const TSharedPtr<FInternetAddr>& Addr : Addresses)
			{
				if (!Addr.IsValid() || Addr->GetProtocolType() != FNetworkProtocolTypes::IPv4)
				{
					continue;
				}
				const FString Ip = Addr->ToString(false);
				TArray<FString> Parts;
				Ip.ParseIntoArray(Parts, TEXT("."));
				const int32 B = Parts.Num() == 4 ? FCString::Atoi(*Parts[1]) : -1;
				const int32 Rank = Ip.StartsWith(TEXT("192.168.")) ? 3 : Ip.StartsWith(TEXT("10.")) ? 2 : Ip.StartsWith(TEXT("172.")) && B >= 16 && B <= 31 ? 1 : 0;
				if (Rank > BestRank)
				{
					BestRank = Rank;
					LanAddress = Ip;
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("HUD: LAN address %s"), LanAddress.IsEmpty() ? TEXT("(none)") : *LanAddress);
	}
	return LanAddress;
}

void ADHHUD::DrawCampaignEnd(ADHGameState* GS, float W, float H, float S)
{
	const FLinearColor Green(0.45f, 1.f, 0.55f), Gold(1.f, 0.8f, 0.35f);
	DrawRect(FLinearColor(0.01f, 0.015f, 0.02f, 0.86f), 0.f, 0.f, W, H);
	DrawCenteredText(TEXT("ENTKOMMEN"), W * 0.5f, H * 0.22f, Green, 3.f * S, true);
	DrawCenteredText(FString::Printf(TEXT("%s  -  GESCHAFFT"), *DHCampaign::Name(GS->CampaignId)), W * 0.5f, H * 0.32f, Gold, 1.5f * S, true);
	DrawCenteredText(DHCampaign::RescueKind(GS->CampaignId) == 0 ? TEXT("Der Hubschrauber bringt euch raus aus der Stadt.")
		: TEXT("Der Panzerwagen bringt euch raus aus der Stadt."), W * 0.5f, H * 0.39f, FLinearColor(0.85f, 0.85f, 0.85f), 1.1f * S);
	// everyone who made it, with the infected they took down
	float Y = H * 0.48f;
	int32 Total = 0;
	for (const APlayerState* Each : GS->PlayerArray)
	{
		const ADHPlayerState* PS = Cast<ADHPlayerState>(Each);
		if (!PS)
		{
			continue;
		}
		Total += PS->ZombieKills;
		const ADHCharacter* Pawn = Cast<ADHCharacter>(PS->GetPawn());
		const bool bAlive = Pawn && !Pawn->bDead;
		DrawCenteredText(FString::Printf(TEXT("%s   -   %d Infizierte%s"), *PS->GetPlayerName().Left(16), PS->ZombieKills, bAlive ? TEXT("") : TEXT("   (gefallen)")),
			W * 0.5f, Y, bAlive ? FLinearColor(0.6f, 0.9f, 1.f) : FLinearColor(0.6f, 0.6f, 0.6f), 1.15f * S);
		Y += 30.f * S;
	}
	DrawCenteredText(FString::Printf(TEXT("Zusammen: %d Infizierte"), Total), W * 0.5f, Y + 10.f * S, Gold, 1.15f * S);
	DrawCenteredText(FString::Printf(TEXT("Zurueck zum Hauptmenue in %d s"), FMath::CeilToInt(GS->StageTimer)), W * 0.5f, H * 0.86f, FLinearColor(0.7f, 0.7f, 0.7f), 1.f * S);
}

void ADHHUD::DrawCampaignBar(ADHGameState* GS, float W, float S)
{
	const DHCampaign::FChapter& Def = DHCampaign::GetChapter(GS->CampaignId, GS->ChapterId);
	const bool bFinale = DHCampaign::IsFinale(GS->ChapterId);
	const FLinearColor Gold(1.f, 0.8f, 0.35f);
	const bool bUrgent = GS->Stage == DHStage::Alarm || GS->Stage == DHStage::Holdout || GS->Stage == DHStage::Rescue || GS->Stage == DHStage::Wiped;
	const FLinearColor Accent = bUrgent ? FLinearColor(1.f, 0.2f, 0.12f) : Gold;
	DrawPanel(W * 0.5f - 280.f * S, 10.f * S, 560.f * S, 96.f * S, S, FLinearColor(Accent.R, Accent.G, Accent.B, 0.85f));
	DrawCenteredText(FString::Printf(TEXT("%s  -  KAPITEL %d: %s"), *DHCampaign::Name(GS->CampaignId), GS->ChapterId + 1, Def.Title), W * 0.5f, 30.f * S, Gold, 1.25f * S, true);
	FString Line = DHStage::Objective(GS->Stage, bFinale);
	if (GS->StageTimer > 0.5f && (bUrgent || GS->Stage == DHStage::ChapterDone || GS->Stage == DHStage::Escaped))
	{
		Line += FString::Printf(TEXT("   %d s"), FMath::CeilToInt(GS->StageTimer));
	}
	const float Pulse = bUrgent ? 0.75f + 0.25f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f) : 1.f;
	DrawCenteredText(Line, W * 0.5f, 58.f * S, FLinearColor(1.f, 1.f, 1.f, Pulse), 1.1f * S);
	// how far along the way: a bar with a tick for the gate
	const float BX = W * 0.5f - 240.f * S, BW = 480.f * S, BY = 82.f * S, BH = 8.f * S;
	const float Len = FMath::Max(1.f, GS->RouteLength);
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BX, BY, BW, BH);
	DrawRect(FLinearColor(Accent.R, Accent.G, Accent.B, 0.9f), BX, BY, BW * FMath::Clamp(GS->RouteProgress / Len, 0.f, 1.f), BH);
	DrawText(FString::Printf(TEXT("%d m"), FMath::RoundToInt(FMath::Max(0.f, Len - GS->RouteProgress) / 100.f)), FLinearColor(0.85f, 0.85f, 0.85f), BX + BW + 8.f * S, BY - 6.f * S, GEngine->GetSmallFont(), 0.95f * S);

	// the team: everyone's health, the ones down in red with what is left of them
	struct FEntry { FString Text; FLinearColor Color; float Width; };
	TArray<FEntry> Entries;
	float Total = 0.f;
	UFont* Font = GEngine->GetMediumFont();
	const float Scale = 0.95f * S, Gap = 24.f * S;
	const APlayerState* Mine = PlayerOwner ? PlayerOwner->PlayerState.Get() : nullptr;
	for (const APlayerState* Each : GS->PlayerArray)
	{
		const ADHPlayerState* PS = Cast<ADHPlayerState>(Each);
		if (!PS || Entries.Num() >= 4 || PS == Mine)
		{
			continue;
		}
		const ADHCharacter* Pawn = Cast<ADHCharacter>(PS->GetPawn());
		const bool bDead = !Pawn || Pawn->bDead;
		const bool bDown = Pawn && Pawn->bDowned;
		FEntry E;
		E.Text = bDead ? FString::Printf(TEXT("%s  TOT"), *PS->GetPlayerName().Left(10))
			: bDown ? FString::Printf(TEXT("%s  AM BODEN %d"), *PS->GetPlayerName().Left(10), FMath::CeilToInt(Pawn->DownHealth / ADHCharacter::DownMax * 100.f))
			: FString::Printf(TEXT("%s  %d"), *PS->GetPlayerName().Left(10), FMath::CeilToInt(Pawn->Survival->Health));
		E.Color = bDead ? FLinearColor(0.6f, 0.6f, 0.6f) : bDown ? FLinearColor(1.f, 0.3f, 0.25f) : Pawn->Survival->Health < 40.f ? FLinearColor(1.f, 0.7f, 0.3f) : FLinearColor(0.6f, 0.9f, 1.f);
		float TH = 0.f;
		GetTextSize(E.Text, E.Width, TH, Font, Scale);
		Total += E.Width + (Entries.Num() > 0 ? Gap : 0.f);
		Entries.Add(E);
	}
	float Y = 126.f * S;
	if (Entries.Num() > 0)
	{
		DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.55f), W * 0.5f - Total * 0.5f - 12.f * S, Y - 13.f * S, Total + 24.f * S, 26.f * S);
		float X = W * 0.5f - Total * 0.5f;
		for (const FEntry& E : Entries)
		{
			DrawText(E.Text, E.Color, X, Y - 10.f * S, Font, Scale);
			X += E.Width + Gap;
		}
		Y += 30.f * S;
	}
	// the host's address while still in the start room
	if (GetNetMode() == NM_ListenServer && GS->Stage == DHStage::SafeRoom)
	{
		const FString& Ip = GetLanAddress();
		DrawCenteredText(Ip.IsEmpty() ? FString(TEXT("Hosting - no network address found (Wi-Fi on?)"))
			: FString::Printf(TEXT("Hosting on %s  -  friends: BEITRETEN, then this address"), *Ip),
			W * 0.5f, Y, FLinearColor(0.55f, 1.f, 0.6f), 0.95f * S);
	}
}

void ADHHUD::DrawDowned(ADHCharacter* C, float W, float H, float S)
{
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	// once the chapter is over (everybody fell, or it is won) its own banner says it
	if (!GS || !GS->bCampaign || GS->Stage == DHStage::Wiped || GS->Stage == DHStage::ChapterDone || GS->Stage == DHStage::Escaped)
	{
		return;
	}
	const FLinearColor Red(1.f, 0.25f, 0.2f);
	auto Bar = [this, W, S](float Y, float Pct, const FLinearColor& Color, const FString& Label)
	{
		const float BW = 360.f * S, BH = 14.f * S;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), W * 0.5f - BW * 0.5f - 3.f * S, Y - 3.f * S, BW + 6.f * S, BH + 6.f * S);
		DrawRect(Color, W * 0.5f - BW * 0.5f, Y, BW * FMath::Clamp(Pct, 0.f, 1.f), BH);
		DrawCenteredText(Label, W * 0.5f, Y - 16.f * S, FLinearColor::White, 1.05f * S);
	};
	if (C->bDowned)
	{
		// the world goes red and dim at the edges, the life bleeds away under the crosshair
		const float Pulse = 0.18f + 0.06f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 3.f);
		DrawRect(FLinearColor(0.35f, 0.f, 0.f, Pulse), 0.f, 0.f, W, H);
		DrawCenteredText(TEXT("AM BODEN"), W * 0.5f, H * 0.3f, Red, 2.2f * S, true);
		const float Alpha = C->GetReviveAlpha();
		if (Alpha > 0.f)
		{
			const bool bSelf = C->Reviver == C;
			const FString Who = !bSelf && C->Reviver && C->Reviver->GetPlayerState() ? C->Reviver->GetPlayerState()->GetPlayerName() : FString();
			Bar(H * 0.3f + 50.f * S, Alpha, FLinearColor(0.4f, 1.f, 0.5f), bSelf ? TEXT("Du verbindest dich...") : FString::Printf(TEXT("%s hilft dir auf..."), *Who));
		}
		else
		{
			const bool bMedkit = C->Inventory->GetCount(EDHItem::Medkit) > 0;
			Bar(H * 0.3f + 50.f * S, C->DownHealth / ADHCharacter::DownMax, Red,
				bMedkit ? (bTouchLayout ? TEXT("Warte auf Hilfe - oder HEAL: Medkit") : Key(TEXT("6")) + TEXT("Medkit - oder warte auf Hilfe")) : TEXT("Warte auf Hilfe - du verblutest"));
		}
		return;
	}
	// the last time down was the second: one more and it is over
	if (C->DownCount >= 2 && !C->bDead)
	{
		DrawCenteredText(TEXT("Noch einmal am Boden, und du bist tot - ein Medkit hilft"), W * 0.5f, H - 210.f * S, FLinearColor(1.f, 0.5f, 0.4f, 0.85f), 1.f * S);
	}
	// helping someone up
	for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
	{
		if (It->bDowned && It->Reviver == C)
		{
			Bar(H * 0.5f + 140.f * S, It->GetReviveAlpha(), FLinearColor(0.4f, 1.f, 0.5f),
				FString::Printf(TEXT("Du hilfst %s auf - bleib bei ihm"), It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName() : TEXT("ihm")));
			break;
		}
	}
}

void ADHHUD::DrawWaveTeam(ADHGameState* GS, float W, float Y, float S)
{
	if (GetNetMode() == NM_Standalone)
	{
		return;
	}
	// everyone's points side by side, the fallen in red ("you" for this player)
	if (GS->PlayerArray.Num() > 1)
	{
		struct FEntry { FString Text; FLinearColor Color; float Width; };
		TArray<FEntry> Entries;
		float Total = 0.f;
		UFont* Font = GEngine->GetMediumFont();
		const float Scale = 1.0f * S, Gap = 26.f * S;
		const APlayerState* Mine = PlayerOwner ? PlayerOwner->PlayerState.Get() : nullptr;
		for (const APlayerState* Each : GS->PlayerArray)
		{
			const ADHPlayerState* PS = Cast<ADHPlayerState>(Each);
			if (!PS || Entries.Num() >= 6)
			{
				continue;
			}
			const ADHCharacter* Pawn = Cast<ADHCharacter>(PS->GetPawn());
			const bool bDown = !Pawn || Pawn->bDead;
			const FString Name = PS == Mine ? FString(TEXT("YOU")) : PS->GetPlayerName().Left(10);
			FEntry E{ FString::Printf(TEXT("%s  %d%s"), *Name, PS->Cash, bDown ? TEXT("  DOWN") : TEXT("")),
				bDown ? FLinearColor(1.f, 0.3f, 0.25f) : PS == Mine ? FLinearColor(1.f, 0.82f, 0.3f) : FLinearColor(0.6f, 0.9f, 1.f), 0.f };
			float TH = 0.f;
			GetTextSize(E.Text, E.Width, TH, Font, Scale);
			Total += E.Width + (Entries.Num() > 0 ? Gap : 0.f);
			Entries.Add(E);
		}
		DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.55f), W * 0.5f - Total * 0.5f - 12.f * S, Y - 13.f * S, Total + 24.f * S, 26.f * S);
		float X = W * 0.5f - Total * 0.5f;
		for (const FEntry& E : Entries)
		{
			DrawText(E.Text, E.Color, X, Y - 10.f * S, Font, Scale);
			X += E.Width + Gap;
		}
		Y += 30.f * S;
	}
	// the host's address, while friends may still come: before a wave, and as long as nobody joined
	if (GetNetMode() == NM_ListenServer && (GS->PlayerArray.Num() <= 1 || GS->WaveBreak > 0.f || GS->Wave == 0))
	{
		const FString& Ip = GetLanAddress();
		DrawCenteredText(Ip.IsEmpty() ? FString(TEXT("Hosting - no network address found (Wi-Fi on?)"))
			: FString::Printf(TEXT("Hosting on %s  -  friends: BEITRETEN, then this address"), *Ip),
			W * 0.5f, Y, FLinearColor(0.55f, 1.f, 0.6f), 0.95f * S);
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
	// red while auto-fire has an infected in its sights, so the player sees why the gun goes off
	const FLinearColor Col = C->IsAutoFireOnTarget() ? FLinearColor(1.f, 0.22f, 0.15f, 0.95f * (1.f - Ads)) : FLinearColor(1.f, 1.f, 1.f, 0.9f * (1.f - Ads));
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

void ADHHUD::WarnVitals(ADHCharacter* C)
{
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwningPlayerController());
	if (!PC || C->bDead)
	{
		return;
	}
	auto Check = [PC](float Value, uint8& Warned, const TCHAR* Low, const TCHAR* Empty)
	{
		if (Value > 30.f)
		{
			Warned = 0;
		}
		else if (Value <= 0.f && Warned < 2)
		{
			Warned = 2;
			PC->PushMessage(Empty, FLinearColor(1.f, 0.3f, 0.2f));
		}
		else if (Value < 20.f && Warned < 1)
		{
			Warned = 1;
			PC->PushMessage(Low, FLinearColor(1.f, 0.75f, 0.3f));
		}
	};
	Check(C->Survival->Hunger, HungerWarned, TEXT("You are getting hungry"), TEXT("You are starving - eat or lose health"));
	Check(C->Survival->Thirst, ThirstWarned, TEXT("You are getting thirsty"), TEXT("You are dehydrated - drink or lose health"));
}

void ADHHUD::DrawLowFrame(float X, float Y, float BW, float BH, float Value)
{
	if (Value < 20.f)
	{
		// faster and brighter once it is empty and eating into your health
		const float Speed = Value <= 0.f ? 9.f : 5.f;
		const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * Speed);
		DrawFrame(X - 1.f, Y - 1.f, BW + 2.f, BH + 2.f, FLinearColor(1.f, 0.15f, 0.1f, (Value <= 0.f ? 0.55f : 0.3f) + 0.45f * Pulse), 2.f);
	}
}

void ADHHUD::DrawVitals(ADHCharacter* C, float W, float H, float S)
{
	const UDHSurvivalComponent* V = C->Survival;
	const ADHPlayerState* CPS = C->GetPlayerState<ADHPlayerState>();
	WarnVitals(C);
	auto DrawContracts = [this, CPS, S](float CX, float CY)
	{
		if (!CPS || CPS->Contracts.Num() == 0)
		{
			return;
		}
		DrawPanel(CX - 10.f * S, CY - 4.f * S, 380.f * S, (24.f + 21.f * CPS->Contracts.Num()) * S, S);
		DrawText(TEXT("CONTRACTS"), FLinearColor(1.f, 0.82f, 0.3f), CX, CY, GEngine->GetSmallFont(), 1.1f * S);
		CY += 21.f * S;
		for (const FDHContract& Con : CPS->Contracts)
		{
			const bool bDone = Con.IsDone();
			const FString Line = bDone
				? FString::Printf(TEXT("DONE  %s"), *DHData::ContractText(Con))
				: FString::Printf(TEXT("%s   %d/%d   +$%d"), *DHData::ContractText(Con), Con.Progress, Con.Goal, Con.RewardCash);
			DrawText(Line, bDone ? FLinearColor(0.45f, 1.f, 0.5f, 0.8f) : FLinearColor(0.92f, 0.92f, 0.92f), CX, CY, GEngine->GetSmallFont(), 1.05f * S);
			CY += 21.f * S;
		}
	};

	const ADHGameState* VitalsGS = GetWorld()->GetGameState<ADHGameState>();
	if (VitalsGS && VitalsGS->bCampaign)
	{
		// the campaign: health and stamina, and the medkits, bandages and throwables you carry
		const float X = 24.f * S;
		float Y = bTouchLayout ? 138.f * S : H - 150.f * S;
		const float BW = (bTouchLayout ? 290.f : 300.f) * S;
		if (C->bDowned)
		{
			DrawBar(X, Y, BW, 26.f * S, C->DownHealth / ADHCharacter::DownMax, FLinearColor(0.9f, 0.15f, 0.1f), TEXT("AM BODEN"), S);
		}
		else
		{
			const bool bLast = C->DownCount >= 2;
			DrawBar(X, Y, BW, 26.f * S, V->Health / FMath::Max(1.f, V->MaxHealthRep), bLast ? FLinearColor(0.75f, 0.75f, 0.75f) : FLinearColor(0.75f, 0.1f, 0.1f),
				FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S);
		}
		Y += 30.f * S;
		DrawBar(X, Y, BW, 10.f * S, V->Stamina / 100.f, FLinearColor(0.85f, 0.85f, 0.85f), TEXT(""), S);
		Y += 18.f * S;
		FString Kit;
		const TPair<EDHItem, const TCHAR*> Shown[] = { { EDHItem::Medkit, TEXT("MEDKIT") }, { EDHItem::Bandage, TEXT("BANDAGE") }, { EDHItem::Grenade, TEXT("GRANATE") },
			{ EDHItem::Molotov, TEXT("MOLOTOV") }, { EDHItem::Flashbang, TEXT("BLEND") }, { EDHItem::SmokeGrenade, TEXT("RAUCH") } };
		for (const TPair<EDHItem, const TCHAR*>& It : Shown)
		{
			const int32 N = C->Inventory->GetCount(It.Key);
			if (N > 0)
			{
				Kit += FString::Printf(TEXT("%s %d   "), It.Value, N);
			}
		}
		if (!Kit.IsEmpty())
		{
			DrawText(Kit, FLinearColor(0.55f, 0.85f, 1.f), X, Y, GEngine->GetSmallFont(), 1.1f * S);
			Y += 22.f * S;
		}
		TouchColumnBottom = Y;
		return;
	}
	if (VitalsGS && VitalsGS->bWaves)
	{
		// Last Stand: no hunger, no thirst, no loot - health, stamina and the boosts you bought
		const float X = 24.f * S;
		float Y = bTouchLayout ? 138.f * S : H - 150.f * S;
		const float BW = (bTouchLayout ? 290.f : 300.f) * S;
		if (V->Armor > 0.f)
		{
			DrawBar(X, Y - 22.f * S, BW, 18.f * S, V->Armor / 100.f, FLinearColor(0.25f, 0.55f, 0.95f), FString::Printf(TEXT("ARMOR %d"), FMath::CeilToInt(V->Armor)), S * 0.85f);
		}
		DrawBar(X, Y, BW, 26.f * S, V->Health / FMath::Max(1.f, V->MaxHealthRep), FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S);
		Y += 30.f * S;
		DrawBar(X, Y, BW, 10.f * S, V->Stamina / 100.f, FLinearColor(0.85f, 0.85f, 0.85f), TEXT(""), S);
		Y += 18.f * S;
		FString Boosts;
		for (int32 i = 0; i < (int32)EDHBoost::MAX; ++i)
		{
			if (C->HasBoost((EDHBoost)i))
			{
				Boosts += ADHArenaStation::BoostName((EDHBoost)i).ToUpper() + TEXT("   ");
			}
		}
		if (!Boosts.IsEmpty())
		{
			DrawText(Boosts, FLinearColor(0.55f, 0.85f, 1.f), X, Y, GEngine->GetSmallFont(), 1.1f * S);
			Y += 22.f * S;
		}
		if (CPS && !bTouchLayout)
		{
			DrawText(FString::Printf(TEXT("Infected killed %d   Headshots %d   Waves survived %d"), CPS->ZombieKills, CPS->Headshots, CPS->NightsSurvived),
				FLinearColor(0.8f, 0.8f, 0.8f), X, 150.f * S, GEngine->GetSmallFont(), 1.1f * S);
		}
		TouchColumnBottom = Y;
		return;
	}

	if (bTouchLayout)
	{
		// phones: a compact column under money and level, the move stick needs the bottom left
		const float X = 24.f * S;
		float Y = 138.f * S;
		const float BW = 290.f * S;
		if (V->Armor > 0.f)
		{
			DrawBar(X, Y, BW, 16.f * S, V->Armor / 100.f, FLinearColor(0.25f, 0.55f, 0.95f), FString::Printf(TEXT("ARMOR %d"), FMath::CeilToInt(V->Armor)), S * 0.8f);
			Y += 19.f * S;
		}
		DrawBar(X, Y, BW, 24.f * S, V->Health / FMath::Max(1.f, V->MaxHealthRep), FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S);
		Y += 27.f * S;
		const float Half = (BW - 6.f * S) * 0.5f;
		DrawBar(X, Y, Half, 18.f * S, V->Hunger / 100.f, FLinearColor(0.75f, 0.5f, 0.1f), TEXT("FOOD"), S * 0.85f);
		DrawBar(X + Half + 6.f * S, Y, Half, 18.f * S, V->Thirst / 100.f, FLinearColor(0.15f, 0.45f, 0.85f), TEXT("WATER"), S * 0.85f);
		DrawLowFrame(X, Y, Half, 18.f * S, V->Hunger);
		DrawLowFrame(X + Half + 6.f * S, Y, Half, 18.f * S, V->Thirst);
		Y += 21.f * S;
		DrawBar(X, Y, BW, 8.f * S, V->Stamina / 100.f, FLinearColor(0.85f, 0.85f, 0.85f), TEXT(""), S);
		Y += 14.f * S;
		FString Status;
		if (V->bBleeding) Status += TEXT("BLEEDING - HEAL   ");
		if (V->bInfected) Status += TEXT("INFECTED - CURE   ");
		if (V->Hunger <= 0.f) Status += TEXT("STARVING - EAT   ");
		if (V->Thirst <= 0.f) Status += TEXT("DEHYDRATED - DRINK");
		if (!Status.IsEmpty())
		{
			DrawText(Status, FLinearColor(1.f, 0.3f, 0.2f), X, Y, GEngine->GetSmallFont(), 1.05f * S);
			Y += 20.f * S;
		}
		const UDHInventoryComponent* Inv = C->Inventory;
		FString Stock = FString::Printf(TEXT("Wood %d   Scrap %d"), Inv->GetCount(EDHItem::Wood), Inv->GetCount(EDHItem::Scrap));
		if (Inv->GetCount(EDHItem::Claymore) > 0) Stock += FString::Printf(TEXT("   Claymore %d"), Inv->GetCount(EDHItem::Claymore));
		if (Inv->GetCount(EDHItem::Turret) > 0)   Stock += FString::Printf(TEXT("   Turret %d"), Inv->GetCount(EDHItem::Turret));
		DrawText(Stock, FLinearColor(0.85f, 0.85f, 0.85f), X, Y, GEngine->GetSmallFont(), 1.f * S);
		Y += 26.f * S;
		DrawContracts(X, Y);
		TouchColumnBottom = Y + (CPS && CPS->Contracts.Num() > 0 ? (20.f + 21.f * CPS->Contracts.Num()) * S : 0.f);
		return;
	}

	const float X = 24.f * S;
	float Y = H - 170.f * S;
	const float BW = 300.f * S, BH = 26.f * S, Pad = 32.f * S;
	if (V->Armor > 0.f)
	{
		DrawBar(X, Y - 22.f * S, BW, 18.f * S, V->Armor / 100.f, FLinearColor(0.25f, 0.55f, 0.95f), FString::Printf(TEXT("ARMOR %d"), FMath::CeilToInt(V->Armor)), S * 0.85f);
	}
	DrawBar(X, Y, BW, BH, V->Health / FMath::Max(1.f, V->MaxHealthRep), FLinearColor(0.75f, 0.1f, 0.1f), FString::Printf(TEXT("HEALTH %d / %d"), FMath::CeilToInt(V->Health), FMath::RoundToInt(V->MaxHealthRep)), S); Y += Pad;
	DrawBar(X, Y, BW, BH, V->Hunger / 100.f, FLinearColor(0.75f, 0.5f, 0.1f), TEXT("FOOD"), S); DrawLowFrame(X, Y, BW, BH, V->Hunger); Y += Pad;
	DrawBar(X, Y, BW, BH, V->Thirst / 100.f, FLinearColor(0.15f, 0.45f, 0.85f), TEXT("WATER"), S); DrawLowFrame(X, Y, BW, BH, V->Thirst); Y += Pad;
	DrawBar(X, Y, BW, BH * 0.6f, V->Stamina / 100.f, FLinearColor(0.85f, 0.85f, 0.85f), TEXT(""), S);

	// what is eating your health, one line each beside the bars
	float SX = X + BW + 14.f * S;
	float SY = H - 170.f * S;
	auto Status = [&](const FString& Text, const FLinearColor& Color)
	{
		DrawText(Text, Color, SX, SY, GEngine->GetMediumFont(), 1.2f * S);
		SY += 30.f * S;
	};
	if (V->bBleeding)     Status(TEXT("BLEEDING ") + Key(TEXT("5")), FLinearColor(1.f, 0.15f, 0.15f));
	if (V->bInfected)     Status(TEXT("INFECTED ") + Key(TEXT("7")), FLinearColor(0.5f, 1.f, 0.2f));
	if (V->Hunger <= 0.f) Status(TEXT("STARVING ") + Key(TEXT("3")), FLinearColor(1.f, 0.6f, 0.15f));
	if (V->Thirst <= 0.f) Status(TEXT("DEHYDRATED ") + Key(TEXT("4")), FLinearColor(0.35f, 0.65f, 1.f));

	// Compact inventory line
	const UDHInventoryComponent* Inv = C->Inventory;
	const int32 NFood = Inv->GetCount(EDHItem::Food), NWater = Inv->GetCount(EDHItem::Water), NBandage = Inv->GetCount(EDHItem::Bandage);
	const int32 NMedkit = Inv->GetCount(EDHItem::Medkit), NPills = Inv->GetCount(EDHItem::Antibiotics), NWood = Inv->GetCount(EDHItem::Wood), NScrap = Inv->GetCount(EDHItem::Scrap);
	const FString InvLine = bGamepad
		? FString::Printf(TEXT("Food %d  Water %d  Bandage %d  Medkit %d  Antibiotics %d  Wood %d  Scrap %d   [D-LEFT] use what you need"), NFood, NWater, NBandage, NMedkit, NPills, NWood, NScrap)
		: FString::Printf(TEXT("Food %d [3]  Water %d [4]  Bandage %d [5]  Medkit %d [6]  Antibiotics %d [7]  Wood %d  Scrap %d"), NFood, NWater, NBandage, NMedkit, NPills, NWood, NScrap);
	FString Deploy;
	if (Inv->GetCount(EDHItem::Claymore) > 0) Deploy += FString::Printf(TEXT("  Claymore %d"), Inv->GetCount(EDHItem::Claymore));
	if (Inv->GetCount(EDHItem::Turret) > 0)   Deploy += FString::Printf(TEXT("  Turret %d"), Inv->GetCount(EDHItem::Turret));
	if (!Deploy.IsEmpty())                    Deploy += TEXT("  ") + Key(TEXT("B"));
	DrawText(InvLine + Deploy, FLinearColor(0.9f, 0.9f, 0.9f), X, H - 36.f * S, GEngine->GetSmallFont(), 1.1f * S);

	if (CPS)
	{
		DrawText(FString::Printf(TEXT("Players killed %d   Infected killed %d   Nights survived %d"), CPS->PlayerKills, CPS->ZombieKills, CPS->NightsSurvived),
			FLinearColor(0.8f, 0.8f, 0.8f), X, 150.f * S, GEngine->GetSmallFont(), 1.1f * S);
		DrawContracts(X, 178.f * S); // today's contracts
	}
}

void ADHHUD::DrawWeaponInfo(ADHCharacter* C, float W, float H, float S)
{
	const FDHWeaponDef& Wpn = C->CurrentWeapon();
	const int32 Mag = C->CurrentMag();
	const FLinearColor MagCol = Mag == 0 ? FLinearColor(1.f, 0.2f, 0.2f) : (Mag <= Wpn.MagSize / 4 ? FLinearColor(1.f, 0.7f, 0.2f) : FLinearColor::White);
	const FDHWeaponMods& M = C->GetInstalledMods();
	const FString WeapName = M.Tier > 0 ? FString::Printf(TEXT("%s  %s"), *FString(Wpn.Name).ToUpper(), *DHData::TierName(M.Tier).ToUpper()) : FString(Wpn.Name).ToUpper();
	const int32 Nades = C->GrenadeCount();
	// the KA-5C GL's grenade key fires the underbarrel launcher instead of throwing a frag
	const bool bGL = Wpn.Id == EDHWeaponId::GL;
	const int32 Throwables = bGL ? C->LauncherAmmo() : Nades;
	const EDHItem Throwable = C->GetThrowable();
	const TCHAR* NadeName = bGL ? TEXT("40MM") : Throwable == EDHItem::Molotov ? TEXT("MOLOTOV") : Throwable == EDHItem::Flashbang ? TEXT("FLASH")
		: Throwable == EDHItem::SmokeGrenade ? TEXT("SMOKE") : TEXT("FRAG");
	const EDHItem MeleeItem = C->GetMeleeItem();
	const FLinearColor NadeCol = Throwables > 0 ? (bGL ? FLinearColor(1.f, 0.7f, 0.3f) : FLinearColor(0.75f, 0.95f, 0.6f)) : FLinearColor(0.5f, 0.5f, 0.5f);

	if (bTouchLayout)
	{
		// phones: compact box top right, left of the pause button
		const float BoxW = 250.f * S, BoxH = 96.f * S;
		const float X = W - TouchRight - BoxW - 112.f * UnitS0 * FDHUserSettings::Get().ButtonScale;
		const float Y = 12.f * S;
		DrawPanel(X, Y, BoxW, BoxH, S, FLinearColor(0.85f, 0.85f, 0.85f, 0.45f));
		if (Wpn.Id == EDHWeaponId::None)
		{
			DrawText(TEXT("UNARMED"), FLinearColor::White, X + 10.f * S, Y + 30.f * S, GEngine->GetMediumFont(), 1.3f * S);
			return;
		}
		DrawText(FString::Printf(TEXT("%d"), Mag), MagCol, X + 10.f * S, Y + 2.f * S, GEngine->GetLargeFont(), 2.f * S);
		DrawText(FString::Printf(TEXT("/ %d"), C->ReserveAmmo()), FLinearColor(0.8f, 0.8f, 0.8f), X + 96.f * S, Y + 18.f * S, GEngine->GetMediumFont(), 1.3f * S);
		DrawText(FString::Printf(TEXT("%s x%d"), NadeName, Throwables), NadeCol, X + 170.f * S, Y + 8.f * S, GEngine->GetSmallFont(), 1.f * S);
		DrawText(WeapName, M.Tier > 0 ? FLinearColor(1.f, 0.85f, 0.35f) : FLinearColor::White, X + 10.f * S, Y + 64.f * S, GEngine->GetMediumFont(), 1.1f * S);
	}
	else
	{
		const float X = W - 330.f * S;
		const float Y = H - 150.f * S;
		DrawPanel(X - 10.f * S, Y - 10.f * S, 320.f * S, 130.f * S, S, FLinearColor(0.85f, 0.85f, 0.85f, 0.45f));
		if (Wpn.Id == EDHWeaponId::None)
		{
			DrawText(TEXT("UNARMED  ") + Key(TEXT("V")) + TEXT("melee"), FLinearColor::White, X, Y, GEngine->GetMediumFont(), 1.4f * S);
			return;
		}
		DrawText(FString::Printf(TEXT("%d"), Mag), MagCol, X, Y, GEngine->GetLargeFont(), 2.4f * S);
		DrawText(FString::Printf(TEXT("/ %d"), C->ReserveAmmo()), FLinearColor(0.8f, 0.8f, 0.8f), X + 110.f * S, Y + 22.f * S, GEngine->GetMediumFont(), 1.5f * S);
		DrawText(WeapName, M.Tier > 0 ? FLinearColor(1.f, 0.85f, 0.35f) : FLinearColor::White, X, Y + 70.f * S, GEngine->GetMediumFont(), 1.3f * S);
		DrawText(FString::Printf(TEXT("%s%s x%d"), *Key(TEXT("G")), NadeName, Throwables), NadeCol, X + 190.f * S, Y + 6.f * S, GEngine->GetSmallFont(), 1.1f * S);
		if (!bGamepad && !bGL)
		{
			DrawText(TEXT("[H] next"), FLinearColor(0.6f, 0.6f, 0.6f), X + 190.f * S, Y + 26.f * S, GEngine->GetSmallFont(), 0.9f * S);
		}
		if (MeleeItem != EDHItem::None)
		{
			DrawText(FString::Printf(TEXT("%s%s"), *Key(bGamepad ? TEXT("R3") : TEXT("V")), *DHData::ItemName(MeleeItem).ToUpper()), FLinearColor(0.85f, 0.8f, 0.7f), X + 190.f * S, Y + 46.f * S, GEngine->GetSmallFont(), 1.0f * S);
		}

		TArray<FString> Parts;
		for (int32 i = 0; i < (int32)EDHModSlot::Skin; ++i)
		{
			if (M.Get((EDHModSlot)i) != 0) Parts.Add(DHData::ModChoiceName((EDHModSlot)i, M.Get((EDHModSlot)i)));
		}
		if (Parts.Num() > 0)
		{
			DrawText(FString::Join(Parts, TEXT(" + ")), FLinearColor(0.95f, 0.7f, 0.3f), X, Y - 30.f * S, GEngine->GetSmallFont(), 1.0f * S);
		}

		const TCHAR* Slot0 = DHData::GetWeapon(C->Slots[0]).Name;
		const TCHAR* Slot1 = DHData::GetWeapon(C->Slots[1]).Name;
		const FString SlotLine = bGamepad ? FString::Printf(TEXT("[RB] %s / %s"), Slot0, Slot1) : FString::Printf(TEXT("[1] %s   [2] %s"), Slot0, Slot1);
		DrawText(SlotLine, FLinearColor(0.7f, 0.7f, 0.7f), X, Y + 98.f * S, GEngine->GetSmallFont(), 1.0f * S);
	}

	if (C->bReloading)
	{
		const float P = C->GetReloadProgress();
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), W * 0.5f - 80.f * S, H * 0.5f + 40.f * S, 160.f * S, 8.f * S);
		DrawRect(FLinearColor::White, W * 0.5f - 80.f * S, H * 0.5f + 40.f * S, 160.f * S * P, 8.f * S);
		DrawCenteredText(TEXT("RELOADING"), W * 0.5f, H * 0.5f + 60.f * S, FLinearColor::White, 1.1f * S);
	}
	else if (Mag == 0)
	{
		DrawCenteredText(C->ReserveAmmo() > 0 ? Key(TEXT("R")) + TEXT("RELOAD") : FString(TEXT("NO AMMO")), W * 0.5f, H * 0.5f + 50.f * S, FLinearColor(1.f, 0.3f, 0.3f), 1.2f * S);
	}
}

void ADHHUD::DrawPromptText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale)
{
	// a dark plate behind it: prompts sit on bright walls and snow-white concrete
	UFont* Font = GEngine->GetMediumFont();
	float TW = 0.f, TH = 0.f;
	GetTextSize(Text, TW, TH, Font, Scale);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - TW * 0.5f - 10.f * Scale, Y - TH * 0.5f - 3.f * Scale, TW + 20.f * Scale, TH + 6.f * Scale);
	DrawText(Text, Color, X - TW * 0.5f, Y - TH * 0.5f, Font, Scale);
}

void ADHHUD::DrawPrompts(ADHCharacter* C, float W, float H, float S)
{
	if (const ADHCharacter* Downed = C->GetFocusedDowned())
	{
		DrawPromptText(Key(TEXT("F")) + FString::Printf(TEXT("%s aufhelfen"), Downed->GetPlayerState() ? *Downed->GetPlayerState()->GetPlayerName() : TEXT("Ueberlebendem")),
			W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(0.45f, 1.f, 0.55f), 1.3f * S);
	}
	else if (const ADHArenaStation* Station = C->GetFocusedStation())
	{
		DrawPromptText(Key(TEXT("F")) + Station->GetPrompt(C), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.8f, 0.35f), 1.3f * S);
	}
	else if (const ADHArenaBreach* Breach = C->GetFocusedBreach())
	{
		DrawPromptText(Key(TEXT("F")) + FString::Printf(TEXT("Nail a board back on  (%d/%d)  +10"), Breach->Boards, ADHArenaBreach::MaxBoards),
			W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(0.6f, 0.9f, 1.f), 1.3f * S);
	}
	else if (C->GetFocusedBench())
	{
		DrawPromptText(Key(TEXT("F")) + TEXT("Weapon workbench - attachments and upgrades"), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.75f, 0.35f), 1.3f * S);
	}
	else if (const ADHBuildable* Piece = C->GetFocusedPiece())
	{
		const FDHBuildDef& Def = DHData::GetBuild(Piece->Piece);
		const FString Use = Piece->GetUsePrompt(C);
		const FString Info = Piece->GetInfoLine();
		const bool bWarn = Info.StartsWith(TEXT("NO POWER")) || Info.EndsWith(TEXT("NEEDS WATER")) || (Piece->IsTurret() && Piece->Ammo <= 0);
		float Y = H * 0.5f + 90.f * S;
		DrawPromptText(Use.IsEmpty() ? FString(Def.Name).ToUpper() : Key(TEXT("F")) + Use, W * 0.5f, Y, Use.IsEmpty() ? FLinearColor(0.85f, 0.85f, 0.85f) : FLinearColor(0.6f, 0.9f, 1.f), 1.3f * S);
		if (!Info.IsEmpty())
		{
			Y += 26.f * S;
			DrawPromptText(Info, W * 0.5f, Y, bWarn ? FLinearColor(1.f, 0.5f, 0.35f) : FLinearColor(0.8f, 0.85f, 0.8f), 1.05f * S);
		}
		// health of what you built
		const float HP = Piece->Health / FMath::Max(1.f, Piece->MaxHealth);
		if (HP < 0.999f)
		{
			Y += 20.f * S;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), W * 0.5f - 60.f * S, Y, 120.f * S, 6.f * S);
			DrawRect(FLinearColor(0.3f, 0.9f, 0.4f), W * 0.5f - 60.f * S, Y, 120.f * S * FMath::Clamp(HP, 0.f, 1.f), 6.f * S);
		}
	}
	else if (C->GetFocusedTrader())
	{
		DrawPromptText(Key(TEXT("F")) + TEXT("Trader - buy ammo, grenades, armor and guns"), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(0.45f, 1.f, 0.5f), 1.3f * S);
	}
	else if (ADHLootContainer* Loot = C->GetFocusedLoot())
	{
		DrawPromptText(Key(TEXT("F")) + FString::Printf(TEXT("Search %s"), *Loot->GetLabel()), W * 0.5f, H * 0.5f + 90.f * S, FLinearColor(1.f, 0.9f, 0.5f), 1.3f * S);
	}
	// skip the wait
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	if (GS && PS && !C->IsBuildMode() && (GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dusk) && (!bTouchLayout || PS->bReady))
	{
		const FString Next = GS->Phase == EDHPhase::Day ? TEXT("dusk") : TEXT("the horde");
		const FString Line = PS->bReady
			? FString::Printf(TEXT("READY - waiting for others (%d/%d)"), GS->ReadyCount, FMath::Max(1, GS->LivingPlayers)) + (bTouchLayout ? FString() : TEXT("   ") + Key(TEXT("N")) + TEXT("cancel"))
			: Key(TEXT("N")) + FString::Printf(TEXT("Ready - skip to %s"), *Next);
		DrawCenteredText(Line, W * 0.5f, bTouchLayout ? H - 140.f * UnitS0 : H - 66.f * S, PS->bReady ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(0.85f, 0.85f, 0.85f, 0.8f), 1.1f * S);
	}
	if (C->IsBuildMode())
	{
		const FDHBuildDef& Def = DHData::GetBuild(C->GetBuildPiece());
		const UDHInventoryComponent* Inv = C->Inventory;
		FString Cost;
		if (Def.CostItem != EDHItem::None)
		{
			Cost = FString::Printf(TEXT("you have %d - trader or craft"), Inv->GetCount(Def.CostItem));
		}
		else
		{
			TArray<FString> Parts;
			if (Def.Wood > 0) Parts.Add(FString::Printf(TEXT("Wood %d/%d"), Inv->GetCount(EDHItem::Wood), Def.Wood));
			if (Def.Scrap > 0) Parts.Add(FString::Printf(TEXT("Scrap %d/%d"), Inv->GetCount(EDHItem::Scrap), Def.Scrap));
			if (Def.Electronics > 0) Parts.Add(FString::Printf(TEXT("Electronics %d/%d"), Inv->GetCount(EDHItem::Electronics), Def.Electronics));
			Cost = FString::Join(Parts, TEXT(", "));
		}
		const float LineY = bTouchLayout ? H - 250.f * UnitS0 : H - 210.f * S;
		// the page: its pieces in a strip, the one in your hands lit
		const EDHBuildCategory Cat = C->GetBuildCategory();
		const TArray<EDHBuildPiece> Page = ADHCharacter::PiecesIn(Cat);
		TArray<FString> Names;
		for (EDHBuildPiece P : Page)
		{
			Names.Add(P == C->GetBuildPiece() ? FString::Printf(TEXT("[ %s ]"), DHData::GetBuild(P).Name) : FString(DHData::GetBuild(P).Name));
		}
		const FString PageKey = bTouchLayout ? FString() : bGamepad ? FString(TEXT("[RB] ")) : Key(TEXT("X"));
		DrawCenteredText(PageKey + DHData::BuildCategoryName(Cat) + TEXT(":  ") + FString::Join(Names, TEXT("   ")), W * 0.5f, LineY - 30.f * S, FLinearColor(0.95f, 0.75f, 0.4f), 1.0f * S);
		const FString Line = bTouchLayout
			? FString::Printf(TEXT("BUILD: %s  (%s)   PLACE / NEXT / ROT, BUILD to exit"), Def.Name, *Cost)
			: bGamepad
			? FString::Printf(TEXT("BUILD: %s  (%s)   [RT] place  [LB] next  [D-LEFT] rotate  [D-UP] exit"), Def.Name, *Cost)
			: FString::Printf(TEXT("BUILD: %s  (%s)   [LMB] place  [E]/wheel next  [Q] rotate  [B] exit"), Def.Name, *Cost);
		DrawCenteredText(Line, W * 0.5f, LineY, C->IsBuildPlacementValid() ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.5f, 0.4f), 1.2f * S);
		if (Def.Power != 0.f || Def.Category == EDHBuildCategory::Farm || C->GetBuildPiece() == EDHBuildPiece::Chest || C->GetBuildPiece() == EDHBuildPiece::Bed)
		{
			const TCHAR* Hint = TEXT("");
			switch (C->GetBuildPiece())
			{
			case EDHBuildPiece::Generator:    Hint = TEXT("120 W while it has fuel - loud, the infected hear it"); break;
			case EDHBuildPiece::SolarPanel:   Hint = TEXT("Up to 60 W in the sun, nothing at night"); break;
			case EDHBuildPiece::WindTurbine:  Hint = TEXT("15 to 45 W, more in a storm"); break;
			case EDHBuildPiece::Lamp:         Hint = TEXT("Draws 10 W - power within 12 m"); break;
			case EDHBuildPiece::Flamethrower: Hint = TEXT("Draws 40 W, burns what walks in front of it"); break;
			case EDHBuildPiece::ShockFence:   Hint = TEXT("Draws 30 W, zaps what touches it"); break;
			case EDHBuildPiece::Sprinkler:    Hint = TEXT("Draws 10 W, waters the planters within 5 m"); break;
			case EDHBuildPiece::Planter:      Hint = bTouchLayout ? TEXT("One crop - plant seeds with USE, keep it watered") : bGamepad ? TEXT("One crop - plant seeds with [Y], keep it watered") : TEXT("One crop - plant seeds with [F], keep it watered"); break;
			case EDHBuildPiece::BigPlanter:   Hint = bTouchLayout ? TEXT("Four crops - plant seeds with USE, keep them watered") : bGamepad ? TEXT("Four crops - plant seeds with [Y], keep them watered") : TEXT("Four crops - plant seeds with [F], keep them watered"); break;
			case EDHBuildPiece::Chest:        Hint = TEXT("Stash shared by everyone"); break;
			case EDHBuildPiece::Bed:          Hint = TEXT("Sleep in it once: you respawn here"); break;
			default: break;
			}
			if (FCString::Strlen(Hint) == 0 && C->GetBuildPiece() == EDHBuildPiece::Battery)
			{
				Hint = TEXT("Stores what the grid does not use");
			}
			DrawCenteredText(Hint, W * 0.5f, LineY + 28.f * S, FLinearColor(0.8f, 0.8f, 0.8f), 1.0f * S);
		}
	}
}

void ADHHUD::DrawMessages(ADHPlayerController* PC, float W, float H, float S)
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (ScreenBottom > 0.f)
	{
		// the inventory / map panel is open: the newest two, centered under it
		float SY = ScreenBottom + 8.f * S;
		for (int32 i = FMath::Max(0, PC->Messages.Num() - 2); i < PC->Messages.Num(); ++i)
		{
			const FDHMessage& Msg = PC->Messages[i];
			const float Age = Now - Msg.Time;
			if (Age <= 8.f)
			{
				FLinearColor Col = Msg.Color;
				Col.A = FMath::Clamp(8.f - Age, 0.f, 1.f);
				float TW = 0.f, TH = 0.f;
				GetTextSize(Msg.Text, TW, TH, GEngine->GetMediumFont(), 1.1f * S);
				DrawText(Msg.Text, Col, W * 0.5f - TW * 0.5f, SY, GEngine->GetMediumFont(), 1.1f * S);
				SY += 26.f * S;
			}
		}
		return;
	}
	float Y = bTouchLayout ? H * 0.47f : H * 0.3f;
	const int32 First = bTouchLayout ? FMath::Max(0, PC->Messages.Num() - 4) : 0; // phones: the newest four
	for (int32 i = First; i < PC->Messages.Num(); ++i)
	{
		const FDHMessage& Msg = PC->Messages[i];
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

bool ADHHUD::FindTouchButton(FName Action, FVector2D& OutCenter) const
{
	for (const FDHTouchButton& B : TouchButtons)
	{
		if (B.Action == Action)
		{
			OutCenter = B.Center;
			return true;
		}
	}
	return false;
}

void ADHHUD::DrawTouchButtons(ADHCharacter* C, float W, float H, float S0)
{
	TouchButtons.Reset();
	if (!C || C->bDead || C->IsPanelOpen())
	{
		return; // the editor panel and the inventory / map screen have their own buttons
	}
	const FDHUserSettings& Set = FDHUserSettings::Get();
	const float U = S0 * Set.ButtonScale;
	ADHPlayerController* PC = Cast<ADHPlayerController>(GetOwningPlayerController());
	auto Round = [this](FName Action, const FString& Label, float X, float Y, float R, bool bHot)
	{
		FDHTouchButton B;
		B.Action = Action;
		B.Label = Label;
		B.Center = FVector2D(X, Y);
		B.Radius = R;
		B.bHot = bHot;
		TouchButtons.Add(B);
	};
	// right thumb cluster and the sprint toggle: where the layout editor put them (default: GTouchSlots)
	auto Thumb = [&](FName Action, const FString& Label, bool bHot = false)
	{
		float R = 0.f;
		const FVector2D At = PlaceTouchButton(Action, W, H, U, TouchRight, R);
		Round(Action, Label, At.X, At.Y, R, bHot);
		const int32 Slot = FindTouchSlot(Action);
		TouchButtons.Last().TextScale = (Slot != INDEX_NONE ? GTouchSlots[Slot].Text : 1.45f) * FMath::Clamp(FDHUserSettings::Get().GetTouchLayout(Action).Z, 0.8f, 1.25f) * U;
	};
	const bool bBuild = C->IsBuildMode();
	Thumb(TEXT("Fire"), bBuild ? TEXT("PLACE") : TEXT("FIRE"));
	Thumb(TEXT("Aim"), TEXT("ADS"), C->bAiming);
	Thumb(TEXT("Reload"), TEXT("RELOAD"), C->CurrentMag() == 0 && C->ReserveAmmo() > 0);
	Thumb(TEXT("Jump"), TEXT("JUMP"));
	Thumb(TEXT("Crouch"), C->bSprinting ? TEXT("SLIDE") : TEXT("CROUCH"), C->bIsCrouched);
	Thumb(TEXT("Melee"), TEXT("MELEE"));
	Thumb(TEXT("Grenade"), C->CurrentWeapon().Id == EDHWeaponId::GL && C->LauncherAmmo() > 0
		? FString::Printf(TEXT("GL %d"), C->LauncherAmmo())
		: FString::Printf(TEXT("%s %d"), C->GetThrowable() == EDHItem::Molotov ? TEXT("FIRE") : C->GetThrowable() == EDHItem::Flashbang ? TEXT("FLASH")
			: C->GetThrowable() == EDHItem::SmokeGrenade ? TEXT("SMOKE") : TEXT("NADE"), C->GrenadeCount()));
	Thumb(TEXT("Swap"), TEXT("SWAP"));
	const bool bCanUse = C->GetFocusedBench() || C->GetFocusedPiece() || C->GetFocusedTrader() || C->GetFocusedLoot() || C->GetFocusedStation() || C->GetFocusedBreach();
	Thumb(TEXT("Interact"), TEXT("USE"), bCanUse);
	if (bBuild)
	{
		Thumb(TEXT("Piece"), TEXT("NEXT"));
		Thumb(TEXT("Rotate"), TEXT("ROT"));
	}
	// holds your breath in a sniper scope
	Thumb(TEXT("Sprint"), C->IsScoped() ? TEXT("BREATH") : TEXT("RUN"), C->bSprinting || C->IsHoldingBreath());

	// pause, top right corner
	{
		FDHTouchButton B;
		B.Action = TEXT("Pause");
		B.Label = TEXT("II");
		B.Center = FVector2D(W - TouchRight - 60.f * U, 60.f * U);
		B.Radius = 38.f * U;
		B.Extent = FVector2D(38.f * U, 38.f * U);
		TouchButtons.Add(B);
	}

	// bottom row between the move stick and the right cluster: items and phase actions
	struct FRowButton { FName Action; FString Label; bool bHot; };
	TArray<FRowButton> Row;
	const UDHInventoryComponent* Inv = C->Inventory;
	const UDHSurvivalComponent* V = C->Survival;
	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const bool bWaveRow = GS && (GS->bWaves || GS->bCampaign); // Last Stand: nothing to eat, heal, build or carry
	if (GS && GS->bCampaign)
	{
		// the campaign: medkits and bandages (a medkit also gets you up when you are down)
		Row.Add({ TEXT("Heal"), FString::Printf(TEXT("HEAL %d"), Inv->GetCount(EDHItem::Bandage) + Inv->GetCount(EDHItem::Medkit)), C->bDowned || V->Health < 40.f });
	}
	if (!bWaveRow)
	{
		Row.Add({ TEXT("Heal"), FString::Printf(TEXT("HEAL %d"), Inv->GetCount(EDHItem::Bandage) + Inv->GetCount(EDHItem::Medkit)), V->bBleeding || V->Health < 40.f });
		Row.Add({ TEXT("Eat"), FString::Printf(TEXT("EAT %d"), Inv->GetCount(EDHItem::Food)), V->Hunger < 25.f });
		Row.Add({ TEXT("Drink"), FString::Printf(TEXT("DRINK %d"), Inv->GetCount(EDHItem::Water)), V->Thirst < 25.f });
		if (V->bInfected || Inv->GetCount(EDHItem::Antibiotics) > 0)
		{
			Row.Add({ TEXT("Cure"), FString::Printf(TEXT("CURE %d"), Inv->GetCount(EDHItem::Antibiotics)), V->bInfected });
		}
	}
	Row.Add({ TEXT("Light"), TEXT("LIGHT"), C->bFlashlightOn });
	if (!bWaveRow)
	{
		Row.Add({ TEXT("Build"), TEXT("BUILD"), bBuild });
		Row.Add({ TEXT("Spare"), TEXT("SPARE"), false });
		Row.Add({ TEXT("Bag"), TEXT("BAG"), false });
	}
	const ADHPlayerState* PS = C->GetPlayerState<ADHPlayerState>();
	if (GS && PS && (GS->Phase == EDHPhase::Day || GS->Phase == EDHPhase::Dusk))
	{
		Row.Add({ TEXT("Ready"), PS->bReady ? TEXT("READY!") : TEXT("READY"), PS->bReady });
	}
	if (PS && PS->PerkPoints > 0)
	{
		Row.Add({ TEXT("Perks"), FString::Printf(TEXT("PERK %d"), PS->PerkPoints), true });
	}
	for (int32 i = 0; i < Row.Num(); ++i)
	{
		FDHTouchButton B;
		B.Action = Row[i].Action;
		B.Label = Row[i].Label;
		B.bHot = Row[i].bHot;
		B.Center = TouchRowPlace(i, Row.Num(), W, H, U, TouchRight, B.Extent);
		B.Radius = B.Extent.X;
		TouchButtons.Add(B);
	}

	// tapping the minimap opens the full map
	if (MinimapRect.bIsValid)
	{
		FDHTouchButton B;
		B.Action = TEXT("Map");
		B.Center = MinimapRect.GetCenter();
		B.Extent = MinimapRect.GetExtent();
		B.Radius = B.Extent.GetMax();
		B.bHidden = true;
		TouchButtons.Add(B);
	}

	const float Alpha = Set.ButtonOpacity;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6.f);
	for (const FDHTouchButton& B : TouchButtons)
	{
		if (B.bHidden)
		{
			continue;
		}
		const bool bHeld = PC && PC->IsTouchActionHeld(B.Action);
		// dark glass with a light rim and a faint inner bevel; FIRE has a red rim, lit buttons glow amber
		const FLinearColor Fill = bHeld ? FLinearColor(1.f, 1.f, 1.f, 0.25f + 0.3f * Alpha)
			: (B.bHot ? FLinearColor(0.95f, 0.5f, 0.12f, (0.35f + 0.3f * Pulse) * Alpha + 0.1f) : FLinearColor(0.02f, 0.025f, 0.035f, 0.1f + 0.45f * Alpha));
		const bool bFire = B.Action == TEXT("Fire");
		const FLinearColor Edge = bFire ? FLinearColor(1.f, 0.35f, 0.25f, FMath::Clamp(0.35f + 0.6f * Alpha, 0.f, 1.f))
			: FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(0.2f + 0.5f * Alpha, 0.f, 1.f));
		const FLinearColor Bevel(1.f, 1.f, 1.f, 0.12f * Alpha);
		const float Rim = FMath::Max(1.5f, (bFire ? 3.f : 2.f) * U);
		if (B.Extent.IsZero())
		{
			DrawDisc(B.Center, B.Radius, Fill);
			DrawRing(B.Center, B.Radius - 4.f * U, Bevel, 1.f);
			DrawRing(B.Center, B.Radius, Edge, Rim);
		}
		else
		{
			const float X0 = B.Center.X - B.Extent.X, Y0 = B.Center.Y - B.Extent.Y;
			DrawRect(Fill, X0, Y0, B.Extent.X * 2.f, B.Extent.Y * 2.f);
			DrawRect(Bevel, X0, Y0, B.Extent.X * 2.f, B.Extent.Y * 0.5f);
			DrawFrame(X0, Y0, B.Extent.X * 2.f, B.Extent.Y * 2.f, Edge, Rim);
		}
		const float TextScale = B.TextScale > 0.f ? B.TextScale : (B.Extent.IsZero() && B.Radius > 80.f * U ? 2.1f : 1.45f) * U;
		DrawCenteredText(B.Label, B.Center.X, B.Center.Y, FLinearColor(1.f, 1.f, 1.f, FMath::Clamp(Alpha + 0.35f, 0.f, 1.f)), TextScale);
	}
}

FName ADHHUD::HitTestTouchButton(const FVector2D& ScreenPos) const
{
	// panels (weapon editor, inventory, map): exact boxes, first one wins
	for (const FDHTouchButton& B : EditorButtons)
	{
		if (FMath::Abs(ScreenPos.X - B.Center.X) <= B.Extent.X && FMath::Abs(ScreenPos.Y - B.Center.Y) <= B.Extent.Y)
		{
			return B.Action;
		}
	}
	// play buttons: the one the thumb is closest to, measured in its own size. Round ones also take a near miss
	// (a quarter larger than drawn): a thumb that lands just off JUMP or MELEE should not turn the camera instead
	FName Best;
	float BestScore = TNumericLimits<float>::Max();
	for (const FDHTouchButton& B : TouchButtons)
	{
		float Score;
		if (B.Extent.IsZero())
		{
			Score = FVector2D::Distance(ScreenPos, B.Center) / FMath::Max(B.Radius, 1.f);
			if (Score > 1.25f)
			{
				continue;
			}
		}
		else
		{
			Score = FMath::Max(FMath::Abs(ScreenPos.X - B.Center.X) / FMath::Max(B.Extent.X, 1.f),
				FMath::Abs(ScreenPos.Y - B.Center.Y) / FMath::Max(B.Extent.Y, 1.f));
			if (Score > 1.f)
			{
				continue;
			}
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = B.Action;
		}
	}
	return Best;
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
	const float PX = W - TouchRight - PW - 30.f * S;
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
	DrawCenteredText(Key(TEXT("F")) + (Preview.Get(Sel) == 0 && bChanged ? TEXT("REMOVE") : TEXT("INSTALL")), L + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
	AddEditorButton(TEXT("EdInstall"), L, BY, BW, BH);
	DrawRect(FLinearColor(0.3f, 0.3f, 0.32f, 0.95f), L + BW + 12.f * S, BY, BW, BH);
	DrawCenteredText(Key(TEXT("TAB")) + TEXT("CLOSE"), L + BW + 12.f * S + BW * 0.5f, BY + BH * 0.5f, FLinearColor::White, 1.3f * S);
	AddEditorButton(TEXT("EdClose"), L + BW + 12.f * S, BY, BW, BH);

	DrawCenteredText(bTouchLayout ? TEXT("Tap a part, < > picks an option, INSTALL fits it")
		: bGamepad ? TEXT("[L-STICK] part / option   [Y] install   [RB] other weapon   [B] close")
		: TEXT("[W/S] part   [A/D] option   [F] install   [1/2] other weapon   or click"),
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

	DrawPanel(X - 10.f * S, Y - 6.f * S, 300.f * S, 120.f * S, S, FLinearColor(1.f, 0.82f, 0.3f, 0.8f));
	const ADHGameState* PointsGS = GetWorld()->GetGameState<ADHGameState>();
	DrawText(PointsGS && PointsGS->bCampaign ? FString::Printf(TEXT("%d KILLS"), PS->ZombieKills) : PointsGS && PointsGS->bWaves ? FString::Printf(TEXT("%d PTS"), PS->Cash) : FString::Printf(TEXT("$%d"), PS->Cash), FLinearColor(1.f, 0.82f, 0.3f), X, Y, Large, 1.5f * S);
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
		DrawText(bTouchLayout ? FString::Printf(TEXT("LEVEL UP - TAP PERK (%d)"), PS->PerkPoints) : Key(TEXT("U")) + FString::Printf(TEXT("LEVEL UP - PICK A PERK (%d)"), PS->PerkPoints), FLinearColor(1.f, 0.8f, 0.25f, Blink), X, Y, Small, 1.15f * S);
	}
	else if (!PerkTags.IsEmpty())
	{
		DrawText(PerkTags, FLinearColor(0.6f, 0.9f, 1.f), X, Y, Small, 1.1f * S);
	}
}

void ADHHUD::DrawDamageNumbers(ADHPlayerController* PC, float W, float H, float S)
{
	if (!PC || !PC->PlayerCameraManager || PC->DamageNumbers.Num() == 0 || !Canvas)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const float Life = 0.9f;
	PC->DamageNumbers.RemoveAll([Now, Life](const ADHPlayerController::FDHDamageNumber& N) { return Now - N.Time > Life || Now < N.Time; });
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FVector CamFwd = PC->PlayerCameraManager->GetCameraRotation().Vector();
	UFont* Font = GEngine->GetMediumFont();
	for (const ADHPlayerController::FDHDamageNumber& N : PC->DamageNumbers)
	{
		if (FVector::DotProduct(N.At - CamLoc, CamFwd) <= 10.f)
		{
			continue; // behind the camera
		}
		const FVector Screen = Canvas->Project(N.At);
		const float Age = Now - N.Time;
		const float Pop = 1.f + 0.5f * FMath::Max(0.f, 1.f - Age * 8.f);   // pops in, then settles
		const float A = FMath::Clamp((Life - Age) / 0.35f, 0.f, 1.f);
		const FLinearColor Col = N.bKill ? FLinearColor(1.f, 0.32f, 0.22f, A) : N.bHead ? FLinearColor(1.f, 0.85f, 0.25f, A) : FLinearColor(1.f, 1.f, 1.f, A);
		const float Scale = (N.bKill ? 1.45f : N.bHead ? 1.3f : 1.1f) * S * Pop;
		const FString Text = FString::FromInt(FMath::Max(1, FMath::RoundToInt(N.Amount)));
		float TW = 0.f, TH = 0.f;
		GetTextSize(Text, TW, TH, Font, Scale);
		const float X = Screen.X + N.Nudge * S - TW * 0.5f;
		const float Y = Screen.Y - 30.f * S - Age * 70.f * S - TH * 0.5f;
		// a dark copy one pixel down and right keeps it readable on snow and sky
		DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.7f * A), X + FMath::Max(1.f, 1.5f * S), Y + FMath::Max(1.f, 1.5f * S), Font, Scale);
		DrawText(Text, Col, X, Y, Font, Scale);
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

void ADHHUD::DrawNightReport(ADHPlayerController* PC, float W, float H, float S)
{
	const float Age = GetWorld()->GetTimeSeconds() - PC->NightReportTime;
	const float Life = 9.f;
	if (Age < 0.f || Age > Life)
	{
		return;
	}
	const ADHPlayerController::FDHNightReport& R = PC->NightReport;
	struct FTile { FString Value; const TCHAR* Caption; FLinearColor Color; };
	TArray<FTile> Tiles;
	Tiles.Add({ FString::FromInt(R.Kills), TEXT("KILLS"), FLinearColor::White });
	Tiles.Add({ R.Kills > 0 ? FString::Printf(TEXT("%d  (%d%%)"), R.Headshots, FMath::RoundToInt(100.f * R.Headshots / R.Kills)) : FString(TEXT("0")), TEXT("HEADSHOTS"), FLinearColor(1.f, 0.85f, 0.4f) });
	if (R.Bosses > 0)
	{
		Tiles.Add({ FString::FromInt(R.Bosses), R.Bosses == 1 ? TEXT("BOSS") : TEXT("BOSSES"), FLinearColor(1.f, 0.4f, 0.3f) });
	}
	Tiles.Add({ FString::FromInt(R.Damage), TEXT("DAMAGE TAKEN"), R.Damage == 0 ? FLinearColor(0.5f, 1.f, 0.5f) : FLinearColor(1.f, 0.6f, 0.55f) });
	Tiles.Add({ FString::Printf(TEXT("%s$%d"), R.Cash >= 0 ? TEXT("+") : TEXT("-"), FMath::Abs(R.Cash)), TEXT("CASH"), FLinearColor(0.55f, 1.f, 0.55f) });
	Tiles.Add({ FString::Printf(TEXT("+%d"), R.Score), TEXT("SCORE"), FLinearColor(0.6f, 0.85f, 1.f) });

	const float TW = 150.f * S, TH = 80.f * S, Gap = 10.f * S;
	const float Total = Tiles.Num() * TW + (Tiles.Num() - 1) * Gap;
	const float Y = H * 0.24f + 70.f * S;
	const float FadeOut = FMath::Clamp((Life - Age) / 0.8f, 0.f, 1.f);
	UFont* Small = GEngine->GetSmallFont();
	for (int32 i = 0; i < Tiles.Num(); ++i)
	{
		// one after another, each sliding up a little
		const float T = FMath::Clamp((Age - 0.12f * i) / 0.3f, 0.f, 1.f);
		const float A = T * FadeOut;
		if (A <= 0.f)
		{
			continue;
		}
		const float X = (W - Total) * 0.5f + i * (TW + Gap);
		const float TY = Y + (1.f - T) * 14.f * S;
		DrawRect(FLinearColor(0.02f, 0.025f, 0.035f, 0.72f * A), X, TY, TW, TH);
		FLinearColor Accent = Tiles[i].Color;
		Accent.A = A;
		DrawRect(Accent, X, TY, TW, FMath::Max(2.f, 3.f * S));
		FLinearColor ValueCol = Tiles[i].Color;
		ValueCol.A = A;
		DrawCenteredText(Tiles[i].Value, X + TW * 0.5f, TY + 33.f * S, ValueCol, 1.6f * S);
		float CW = 0.f, CH = 0.f;
		GetTextSize(Tiles[i].Caption, CW, CH, Small, 0.95f * S);
		DrawText(Tiles[i].Caption, FLinearColor(0.75f, 0.75f, 0.75f, A), X + (TW - CW) * 0.5f, TY + TH - CH - 8.f * S, Small, 0.95f * S);
		if (i == 0 && R.bBest)
		{
			// a gold tag over the kills: the most in any night so far
			const float Pulse = 0.75f + 0.25f * FMath::Sin(Age * 6.f);
			DrawCenteredText(TEXT("NEW BEST"), X + TW * 0.5f, TY - 14.f * S, FLinearColor(1.f, 0.8f, 0.25f, A * Pulse), 1.05f * S);
		}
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
	float T = FMath::Min(HalfW / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Dir.X)), HalfH / FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(Dir.Y)));
	const FVector2D LabelOffset(-Dir.X * 40.f * S, -Dir.Y * 26.f * S);
	// phones: the edges are lined with touch buttons, drawn over the markers. One that would land under a button
	// (or its label would) moves in along its own direction until it is clear, so it still points the right way.
	// TouchButtons is last frame's (the buttons are drawn after the markers) and empty without the touch layout.
	if (TouchButtons.Num() > 0)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Text, TW, TH, GEngine->GetMediumFont(), 0.95f * S);
		const float Pad = 6.f * S;
		auto Blocked = [&](const FVector2D& At)
		{
			const FVector2D LabelAt = At + LabelOffset;
			const FBox2D Boxes[] = { FBox2D(At - FVector2D(16.f * S), At + FVector2D(16.f * S)).ExpandBy(Pad),
				FBox2D(LabelAt - FVector2D(TW, TH) * 0.5f, LabelAt + FVector2D(TW, TH) * 0.5f).ExpandBy(Pad) };
			for (const FDHTouchButton& B : TouchButtons)
			{
				for (const FBox2D& Box : Boxes)
				{
					if (B.Extent.IsZero() ? Box.ComputeSquaredDistanceToPoint(B.Center) < FMath::Square(B.Radius)
						: Box.Intersect(FBox2D(B.Center - B.Extent, B.Center + B.Extent)))
					{
						return true;
					}
				}
			}
			return false;
		};
		// not closer to the crosshair than a third of the way; if nothing is free by then, the edge it is
		const float MinT = FMath::Min(HalfW, HalfH) * 0.35f;
		float Try = T;
		while (Try > MinT && Blocked(C + Dir * Try))
		{
			Try -= 8.f * S;
		}
		if (Try > MinT)
		{
			T = Try;
		}
	}
	P = C + Dir * T;
	const FVector2D Side(-Dir.Y, Dir.X);
	const FVector2D Tip = P + Dir * 14.f * S;
	const FVector2D A = P + Side * 9.f * S;
	const FVector2D B = P - Side * 9.f * S;
	DrawLine(Tip.X, Tip.Y, A.X, A.Y, Color, 3.f);
	DrawLine(Tip.X, Tip.Y, B.X, B.Y, Color, 3.f);
	DrawLine(A.X, A.Y, B.X, B.Y, Color, 3.f);
	DrawCenteredText(Text, P.X + LabelOffset.X, P.Y + LabelOffset.Y, Color, 0.95f * S);
}

void ADHHUD::FindBase()
{
	struct FPiece { FVector At; bool bBed; };
	TArray<FPiece> Pieces;
	for (TActorIterator<ADHBuildable> It(GetWorld()); It; ++It)
	{
		if (It->Health > 0.f && It->Piece != EDHBuildPiece::Claymore)
		{
			Pieces.Add({ It->GetActorLocation(), It->Piece == EDHBuildPiece::Bed });
		}
	}
	// the piece with the most others within 12 m (a bed counts five extra) is the heart of the base
	int32 BestScore = 0;
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		int32 Score = Pieces[i].bBed ? 5 : 0;
		for (int32 j = 0; j < Pieces.Num(); ++j)
		{
			Score += FVector::DistSquared2D(Pieces[i].At, Pieces[j].At) < FMath::Square(1200.f) ? 1 : 0;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	// three pieces make a base (or a bed on its own)
	bHasBase = Best != INDEX_NONE && BestScore >= 3;
	if (bHasBase)
	{
		FVector Sum = FVector::ZeroVector;
		int32 Num = 0;
		for (const FPiece& P : Pieces)
		{
			if (FVector::DistSquared2D(Pieces[Best].At, P.At) < FMath::Square(1200.f))
			{
				Sum += P.At;
				++Num;
			}
		}
		BaseSpot = Sum / FMath::Max(1, Num);
	}
}

void ADHHUD::DrawWorldMarkers(ADHCharacter* C, ADHGameState* GS, float W, float H, float S)
{
	// the campaign: where to go, and teammates who are down
	if (GS && GS->bCampaign)
	{
		const FVector Obj = GS->Objective;
		if (!Obj.IsNearlyZero() && GS->Stage != DHStage::ChapterDone && GS->Stage != DHStage::Escaped && GS->Stage != DHStage::Wiped
			&& FVector::DistSquared2D(Obj, C->GetActorLocation()) > FMath::Square(350.f))
		{
			const bool bFinale = DHCampaign::IsFinale(GS->ChapterId);
			const TCHAR* Label = GS->Stage == DHStage::Rescue ? TEXT("RETTUNG") : GS->Stage == DHStage::SafeRoom ? TEXT("TUER")
				: GS->Stage == DHStage::Alarm ? TEXT("TOR") : (bFinale ? TEXT("FUNKGERAET") : TEXT("SCHUTZRAUM"));
			DrawMarker(Obj + FVector(0.f, 0.f, 200.f), Label, FLinearColor(1.f, 0.8f, 0.35f, 0.85f), W, H, S);
		}
		for (TActorIterator<ADHCharacter> It(GetWorld()); It; ++It)
		{
			if (*It != C && It->bDowned && !It->bDead)
			{
				const float Blink = 0.7f + 0.3f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6.f);
				DrawMarker(It->GetActorLocation() + FVector(0.f, 0.f, 80.f), FString::Printf(TEXT("%s - HILFE"), It->GetPlayerState() ? *It->GetPlayerState()->GetPlayerName().Left(10) : TEXT("?")),
					FLinearColor(1.f, 0.3f, 0.25f, Blink), W, H, S);
			}
		}
	}
	// at dusk and in the horde: the way home, once you are more than 40 m out
	if (GS && (GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde))
	{
		const float Now = GetWorld()->GetRealTimeSeconds();
		if (Now >= NextBaseScan)
		{
			NextBaseScan = Now + 2.f;
			FindBase();
		}
		if (bHasBase && FVector::DistSquared2D(BaseSpot, C->GetActorLocation()) > FMath::Square(4000.f))
		{
			DrawMarker(BaseSpot + FVector(0.f, 0.f, 250.f), TEXT("BASE"), FLinearColor(0.55f, 0.8f, 1.f, 0.85f), W, H, S);
		}
	}
	else
	{
		NextBaseScan = 0.f;
	}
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
	// a boss more than 20 m off: where it is, through walls too (it is coming for you anyway)
	if (GS && GS->bBossAlive)
	{
		const float Pulse = 0.7f + 0.3f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4.f);
		for (TActorIterator<ADHZombie> It(GetWorld()); It; ++It)
		{
			if (It->IsBoss() && !It->bDead && FVector::DistSquared(It->GetActorLocation(), C->GetActorLocation()) > FMath::Square(2000.f))
			{
				const bool bMatriarch = It->Type == EDHZombieType::Matriarch;
				DrawMarker(It->GetActorLocation() + FVector(0.f, 0.f, bMatriarch ? 260.f : 380.f), bMatriarch ? TEXT("MATRIARCH") : TEXT("BEHEMOTH"),
					bMatriarch ? FLinearColor(0.8f, 0.4f, 1.f, Pulse) : FLinearColor(1.f, 0.3f, 0.2f, Pulse), W, H, S);
			}
		}
	}
	// your turrets: belt and health over them
	APlayerController* OwnerPC = GetOwningPlayerController();
	const FVector CamLoc = OwnerPC && OwnerPC->PlayerCameraManager ? OwnerPC->PlayerCameraManager->GetCameraLocation() : C->GetActorLocation();
	const FVector CamFwd = OwnerPC && OwnerPC->PlayerCameraManager ? OwnerPC->PlayerCameraManager->GetCameraRotation().Vector() : C->GetActorForwardVector();
	// the horde tearing at the base somewhere you are not: up to two spots, the freshest first
	if (GS && GS->Phase == EDHPhase::Horde)
	{
		const float Now = GetWorld()->GetTimeSeconds();
		TArray<const ADHBuildable*, TInlineAllocator<8>> Hit;
		for (TActorIterator<ADHBuildable> It(GetWorld()); It; ++It)
		{
			if (Now - It->LastHitTime < 2.5f && It->Piece != EDHBuildPiece::Claymore
				&& FVector::DistSquared2D(It->GetActorLocation(), C->GetActorLocation()) > FMath::Square(1200.f))
			{
				Hit.Add(*It);
			}
		}
		Hit.Sort([](const ADHBuildable& A, const ADHBuildable& B) { return A.LastHitTime > B.LastHitTime; });
		TArray<FVector, TInlineAllocator<2>> Spots;
		for (const ADHBuildable* B : Hit)
		{
			const FVector At = B->GetActorLocation();
			if (Spots.Num() < 2 && !Spots.ContainsByPredicate([&At](const FVector& S2) { return FVector::DistSquared2D(S2, At) < FMath::Square(900.f); }))
			{
				Spots.Add(At);
			}
		}
		const float Pulse = 0.65f + 0.35f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6.f);
		for (const FVector& At : Spots)
		{
			DrawMarker(At + FVector(0.f, 0.f, 160.f), TEXT("UNDER ATTACK"), FLinearColor(1.f, 0.55f, 0.15f, Pulse), W, H, S);
		}
		if (Spots.Num() > 0 && Now - LastBaseAlert > 20.f)
		{
			LastBaseAlert = Now;
			if (ADHPlayerController* AlertPC = Cast<ADHPlayerController>(OwnerPC))
			{
				AlertPC->PushMessage(TEXT("Your base is under attack!"), FLinearColor(1.f, 0.55f, 0.15f));
			}
		}
	}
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
		const FString Label = bEmpty ? TEXT("TURRET EMPTY - ") + Key(TEXT("F")) + TEXT("5.56") : FString::Printf(TEXT("TURRET %d"), It->Ammo);
		DrawCenteredText(Label, P.X, P.Y, bEmpty ? FLinearColor(1.f, 0.4f, 0.3f, 0.9f) : FLinearColor(0.6f, 0.9f, 1.f, 0.85f), 0.9f * S);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), P.X - 30.f * S, P.Y + 11.f * S, 60.f * S, 5.f * S);
		DrawRect(FLinearColor(0.3f, 0.9f, 0.4f), P.X - 30.f * S, P.Y + 11.f * S, 60.f * S * FMath::Clamp(HP, 0.f, 1.f), 5.f * S);
	}
}
