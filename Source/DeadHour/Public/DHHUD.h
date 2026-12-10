#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "DHHUD.generated.h"

class ADHCharacter;
class ADHGameState;
class ADHPlayerController;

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

protected:
	void DrawTopBar(ADHGameState* GS, float W, float S);
	void DrawScope(ADHCharacter* C, float W, float H, float S);
	void DrawCrosshair(ADHCharacter* C, float W, float H, float S);
	void DrawHitMarker(ADHPlayerController* PC, float W, float H, float S);
	void DrawVitals(ADHCharacter* C, float W, float H, float S);
	void DrawWeaponInfo(ADHCharacter* C, float W, float H, float S);
	void DrawPrompts(ADHCharacter* C, float W, float H, float S);
	void DrawMessages(ADHPlayerController* PC, float W, float H, float S);
	void DrawTouchButtons(ADHCharacter* C, float W, float H, float S);
	void DrawWeaponEditor(ADHCharacter* C, float W, float H, float S);
	void AddEditorButton(FName Action, float X, float Y, float BW, float BH);
	void DrawProgress(ADHCharacter* C, ADHPlayerController* PC, float W, float H, float S);
	void DrawRewards(ADHPlayerController* PC, float W, float H, float S);
	void DrawBanner(ADHPlayerController* PC, float W, float H, float S);
	void DrawBossBar(ADHGameState* GS, float W, float S);
	void DrawWorldMarkers(ADHCharacter* C, ADHGameState* GS, float W, float H, float S);
	/** Marker at a world location; off screen it sits on the screen edge with an arrow. */
	void DrawMarker(const FVector& World, const FString& Label, const FLinearColor& Color, float W, float H, float S);
	void DrawBar(float X, float Y, float BW, float BH, float Pct, const FLinearColor& Color, const FString& Label, float S);
	void DrawCenteredText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, bool bLarge = false);
	void DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color);
	void DrawRing(const FVector2D& Center, float Radius, const FLinearColor& Color, float Thickness);
	void DrawFrame(float X, float Y, float BW, float BH, const FLinearColor& Color, float Thickness);
	void DrawFps(float W, float S);
	/** "[F] " with a keyboard, "[Y] " with a gamepad, nothing on touch (the buttons are labelled). */
	FString Key(const TCHAR* KeyName) const;

	/** Touch layout this frame: the move stick takes the bottom left, info moves up. */
	bool bTouchLayout = false;
	/** Gamepad in use this frame: hints show its buttons. */
	bool bGamepad = false;
	float FpsAverage = 0.f;

	TArray<FDHTouchButton> TouchButtons;
	/** Clickable / touchable areas of the weapon editor panel, rebuilt every frame while it is open. */
	TArray<FDHTouchButton> EditorButtons;
};
