#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "InputCoreTypes.h"
#include "DHTypes.h"
#include "DHHUD.generated.h"

class ADHCharacter;
class ADHCityGenerator;
class ADHGameState;
class ADHPlayerController;
class UFont;

struct FDHTouchButton
{
	FName Action;
	FString Label;
	FVector2D Center;
	float Radius;
	/** Half size for rectangular buttons (editor panel, item row); zero = circle of Radius. */
	FVector2D Extent = FVector2D::ZeroVector;
	/** Pulses: something to do here (heal when bleeding, reload when empty, use when looking at a crate). */
	bool bHot = false;
	/** Touch area over something drawn elsewhere (the minimap), not drawn as a button. */
	bool bHidden = false;
	/** Label size; 0 = by the button's size. */
	float TextScale = 0.f;
};

/** Canvas HUD (no UMG assets needed): crosshair, hit markers, vitals, clock, horde counter, touch buttons. */
UCLASS()
class DEADHOUR_API ADHHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	/** Returns the action name of the touch button under ScreenPos, or NAME_None. */
	FName HitTestTouchButton(const FVector2D& ScreenPos) const;
	/** Where a touch button is on screen (tests). */
	bool FindTouchButton(FName Action, FVector2D& OutCenter) const;
	/** Touch screens: pixels kept free at the right edge this frame (Android's back-gesture strip, the camera cutout
	 *  when the phone is turned round). Everything the thumb taps on the right sits further in by this much. */
	float GetTouchRightInset() const { return TouchRight; }

	/** Touch layout editor (Settings > Touch): the play buttons and the move stick on a dimmed screen, dragged into
	 *  place one by one, each with its own size. The menu steps aside meanwhile; DONE brings it back. */
	void BeginLayoutEdit();
	void EndLayoutEdit();
	bool IsLayoutEditing() const { return bLayoutEdit; }
	/** A finger in the layout editor (began, moved, ended); true when it tapped DONE. */
	bool LayoutTouch(int32 Finger, ETouchType::Type Type, const FVector2D& Pos);
	/** Where a play button ("Fire", "Jump", ...) or the move stick ("Stick") sits with the player's layout: the centre
	 *  in pixels, the radius in OutRadius. U = one 1080-tall unit times the button size option, Right = the right inset. */
	static FVector2D PlaceTouchButton(FName Action, float W, float H, float U, float Right, float& OutRadius);
	/** Half size of the box around the move stick that grabs touches (the engine centres it on the stick). Shrunk where
	 *  a button, the item row or the pause button would fall inside, so they stay reachable. */
	static FVector2D StickGrabHalfSize(float W, float H, float U, float Right);
	/** Last frame's canvas size and touch unit, for touches that come between frames. */
	FVector2D GetLastCanvasSize() const { return FVector2D(LastW, LastH); }
	float GetTouchUnit() const;

protected:
	void DrawTopBar(ADHGameState* GS, float W, float S);
	/** Last Stand together: everyone's points under the wave, and the host's LAN address for friends to join. */
	void DrawWaveTeam(ADHGameState* GS, float W, float Y, float S);
	/** Campaign: the chapter, what to do and how far it is, the team with their health. */
	void DrawCampaignBar(ADHGameState* GS, float W, float S);
	/** The campaign is won: the whole screen says so, with everyone's kills, until the menu comes. */
	void DrawCampaignEnd(ADHGameState* GS, float W, float H, float S);
	/** Campaign: down on the ground (bleeding out, being helped up), or helping someone up. */
	void DrawDowned(ADHCharacter* C, float W, float H, float S);
	/** This machine's address in the home network (192.168..., 10..., 172.16-31...), read once; empty if none. */
	const FString& GetLanAddress();
	FString LanAddress;
	bool bLanAddressRead = false;
	void DrawScope(ADHCharacter* C, float W, float H, float S);
	void DrawCrosshair(ADHCharacter* C, float W, float H, float S);
	void DrawHitMarker(ADHPlayerController* PC, float W, float H, float S);
	/** Damage numbers over what you hit, rising and fading in under a second. */
	void DrawDamageNumbers(ADHPlayerController* PC, float W, float H, float S);
	void DrawVitals(ADHCharacter* C, float W, float H, float S);
	void DrawWeaponInfo(ADHCharacter* C, float W, float H, float S);
	void DrawPrompts(ADHCharacter* C, float W, float H, float S);
	void DrawMessages(ADHPlayerController* PC, float W, float H, float S);
	void DrawTouchButtons(ADHCharacter* C, float W, float H, float S);
	void DrawLayoutEditor(float W, float H, float S0);
	void DrawWeaponEditor(ADHCharacter* C, float W, float H, float S);
	void AddEditorButton(FName Action, float X, float Y, float BW, float BH);
	void DrawProgress(ADHCharacter* C, ADHPlayerController* PC, float W, float H, float S);
	void DrawRewards(ADHPlayerController* PC, float W, float H, float S);
	/** First-run tips under the minimap, each shown once (FDHUserSettings::TipsSeen). */
	void DrawTips(ADHCharacter* C, ADHPlayerController* PC, ADHGameState* GS, float W, float H, float S);
	int32 PickTip(ADHCharacter* C, ADHPlayerController* PC, ADHGameState* GS, float Now);
	void DrawBanner(ADHPlayerController* PC, float W, float H, float S);
	/** Dawn: a row of tiles under the banner with the night's kills, headshots, bosses, damage taken, cash and score. */
	void DrawNightReport(ADHPlayerController* PC, float W, float H, float S);
	void DrawBossBar(ADHGameState* GS, float W, float S);
	void DrawWorldMarkers(ADHCharacter* C, ADHGameState* GS, float W, float H, float S);
	/** Marker at a world location; off screen it sits on the screen edge with an arrow. */
	void DrawMarker(const FVector& World, const FString& Label, const FLinearColor& Color, float W, float H, float S);
	void DrawBar(float X, float Y, float BW, float BH, float Pct, const FLinearColor& Color, const FString& Label, float S);
	void DrawCenteredText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bLarge = false);
	/** Centered text on a dark plate (interaction prompts). */
	void DrawPromptText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale);
	void DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color);
	void DrawRing(const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness);
	void DrawFrame(float X, float Y, float BW, float BH, const FLinearColor& Color, float Thickness);
	/** The HUD's panel look: dark glass with a hairline, and a coloured stripe on top when Accent is not transparent. */
	void DrawPanel(float X, float Y, float BW, float BH, float S, const FLinearColor& Accent = FLinearColor::Transparent);
	void DrawFps(float W, float S);
	/** "[F] " with a keyboard, "[Y] " with a gamepad, nothing on touch (the buttons are labelled). */
	FString Key(const TCHAR* KeyName) const;

	// ---- inventory / map screen and minimap (DHHUDScreens.cpp) ----
	/** Dims the game, draws the panel with its tabs and close button; OutContent is the area below the tabs. */
	void DrawScreenFrame(ADHCharacter* C, float W, float H, float S, FBox2D& OutContent);
	void DrawInventoryScreen(ADHCharacter* C, float W, float H, float S);
	void DrawCraftScreen(ADHCharacter* C, float W, float H, float S);
	void DrawChestScreen(ADHCharacter* C, float W, float H, float S);
	/** Rows of icon, name and count; the selected one framed. Returns the first row shown. */
	void DrawStackColumn(const TArray<FDHItemStack>& List, int32 Selected, bool bActive, const TCHAR* ButtonPrefix, float X, float Y, float CW, float Bottom, float S, int32& Scroll);
	void DrawMapScreen(ADHCharacter* C, ADHGameState* GS, float W, float H, float S);
	void DrawMinimap(ADHCharacter* C, ADHGameState* GS, float W, float H, float S);
	/** A small vector picture of an item, centered, Size wide. */
	void DrawItemIcon(EDHItem Item, float CX, float CY, float Size);
	/** The city into a square: north up for the map, turned with the view and clipped for the minimap. */
	void DrawCityMap(const FVector2D& Center, float HalfSize, const FVector2D& WorldCenter, float WorldHalf, float Yaw, bool bClip);
	/** Traders, supply drop, survivors close by, you (and infected nearby on the minimap, backpacks on the map). */
	void DrawMapMarkers(ADHCharacter* C, ADHGameState* GS, float S, bool bMinimap);
	/** World to screen with the transform of the last DrawCityMap. */
	FVector2D MapToScreen(const FVector& World) const;
	void DrawMapArrow(const FVector2D& At, float WorldYaw, float Size, const FLinearColor& Color);
	void AddMapPoly(const FVector2D* Points, int32 Num, const FLinearColor& Color);
	void AddMapTri(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color);
	void FlushMap();
	TArray<FString> WrapText(const FString& Text, UFont* Font, float Scale, float MaxWidth);
	ADHCityGenerator* GetCity();

	TWeakObjectPtr<ADHCityGenerator> CachedCity;
	TArray<FCanvasUVTri> MapTris;
	FBox2D MapClip = FBox2D(ForceInit);
	bool bMapClip = false;
	FVector2D MapCenter = FVector2D::ZeroVector;
	FVector2D MapWorldCenter = FVector2D::ZeroVector;
	float MapScale = 1.f;
	float MapYaw = 0.f;
	float MapCos = 1.f;
	float MapSin = 0.f;
	/** Where the minimap is this frame (touch opens the map there); invalid when it is hidden. */
	FBox2D MinimapRect = FBox2D(ForceInit);
	/** Bottom of the open screen panel (messages go below it), 0 when none is open. */
	float ScreenBottom = 0.f;
	/** First visible row of the inventory grid. */
	int32 InvScroll = 0;
	int32 CraftScroll = 0;
	int32 BagScroll = 0;
	int32 BoxScroll = 0;

	/** Touch layout this frame: the move stick takes the bottom left, info moves up. */
	bool bTouchLayout = false;
	/** See GetTouchRightInset; 0 without the touch layout. */
	float TouchRight = 0.f;
	/** This frame's layout unit: one 1080-tall unit, smaller on narrow touch screens (FDHUserSettings::LayoutFit). */
	float UnitS0 = 1.f;
	/** Camera cutout on the right, as a share of the screen width; read once a second. */
	float SafeRightShare = 0.f;
	float SafeCheckTime = -100.f;
	/** Gamepad in use this frame: hints show its buttons. */
	bool bGamepad = false;
	float FpsAverage = 0.f;

	TArray<FDHTouchButton> TouchButtons;
	/** Tips: the one on screen (-1 = none), since when, and when the next may come. */
	int32 TipShowing = -1;
	float TipShownAt = 0.f;
	float TipNextAllowed = 0.f;
	TWeakObjectPtr<ADHCharacter> TipPawn;
	float TipPawnSince = 0.f;
	float TipTraderCheck = 0.f;
	bool bTipNearTrader = false;
	/** Phones: where the left column (vitals, stock, contracts) ends; tips go below it. */
	float TouchColumnBottom = 0.f;
	/** Clickable / touchable areas of the weapon editor panel, rebuilt every frame while it is open. */
	TArray<FDHTouchButton> EditorButtons;

	/** Layout editor: on, the marked button (index into the button table), the finger dragging it and where on the
	 *  button it took hold, and the toolbar's buttons. */
	bool bLayoutEdit = false;
	int32 LayoutSelected = 0;
	int32 LayoutFinger = -1;
	FVector2D LayoutGrab = FVector2D::ZeroVector;
	TArray<FDHTouchButton> LayoutTools;
	float LastW = 0.f;
	float LastH = 0.f;
	/** When the feed last said the base is under attack (at most every 20 s). */
	float LastBaseAlert = -100.f;
	/** Food and water warnings in the feed: 0 fine, 1 said "hungry" (under 20), 2 said "starving" (empty);
	 *  back to 0 above 30. */
	uint8 HungerWarned = 0;
	uint8 ThirstWarned = 0;
	/** Where the base is (the middle of the densest group of built pieces, a bed pulls it its way), looked up every
	 *  2 s at dusk and during the horde for the BASE marker. */
	FVector BaseSpot = FVector::ZeroVector;
	bool bHasBase = false;
	float NextBaseScan = 0.f;
	void FindBase();
	/** Feed warnings as food and water run low, once per drop. */
	void WarnVitals(ADHCharacter* C);
	/** A red pulsing frame round a food or water bar under 20. */
	void DrawLowFrame(float X, float Y, float BW, float BH, float Value);
};
