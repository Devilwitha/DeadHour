#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADHPlayerController;
class SWidgetSwitcher;
class SEditableTextBox;
class ADHPlayerState;

namespace DHMenuText
{
	/** LEICHT, NORMAL, SCHWER, ALBTRAUM and a line on what each one changes. */
	DEADHOUR_API FText Difficulty(int32 Level);
	DEADHOUR_API FText DifficultyInfo(int32 Level);
	/** EDHDeathCause: "Getoetet von: BRUTE", "Verblutet" ... or, short, "Brute", "Verblutet" (empty when unknown). */
	DEADHOUR_API FText DeathCause(uint8 Cause, const FString& Name, bool bShort);
}

namespace DHLoading
{
	/** The loading screen shown while a map and its city load (DeadHour.cpp). */
	DEADHOUR_API TSharedRef<SWidget> MakeScreen();
}

/** Player options, saved in GameUserSettings.ini [DeadHour.Settings]. */
struct DEADHOUR_API FDHUserSettings
{
	float Sensitivity = 1.f;
	float Fov = 90.f;
	float Volume = 1.f;
	/** Menu music, on top of the master volume. */
	float MusicVolume = 0.6f;
	bool bInvertY = false;
	bool bFullscreen = false;
	/** Touch controls (phones and tablets, or -touch on PC). */
	float TouchSensitivity = 1.f;
	float ButtonScale = 1.f;
	float ButtonOpacity = 0.6f;
	/** Push the move stick all the way forward to sprint. */
	bool bAutoSprint = true;
	/** Touch and gamepad: the crosshair sticks to the infected and aiming down sights snaps onto them. */
	bool bAimAssist = true;
	/** Touch: fires by itself while the crosshair is on an infected. */
	bool bAutoFire = false;
	/** Phones: vibrate when you are hit, for blasts and heavy guns. */
	bool bVibration = true;
	/** Touch layout editor (Settings > Touch): each play button moved from its default place (X, Y in 1080-tall units,
	 *  before the button size option) and its own size (Z). Buttons not in the map sit at their default place. */
	TMap<FName, FVector3f> TouchLayout;
	/** Goes up with every change to TouchLayout, so the move stick is rebuilt. Not saved. */
	int32 TouchLayoutStamp = 0;
	FVector3f GetTouchLayout(FName Action) const
	{
		const FVector3f* Found = TouchLayout.Find(Action);
		return Found ? *Found : FVector3f(0.f, 0.f, 1.f);
	}
	/** Gamepad right stick speed (1 = 160 degrees a second at full tilt). */
	float GamepadSensitivity = 1.f;
	float HudScale = 1.f;
	bool bShowFps = false;
	/** Numbers rise from what you hit: the damage dealt, yellow for the head, red for the kill. */
	bool bDamageNumbers = true;
	/** First-run tips in the HUD, and which of them were shown already (one bit each). */
	bool bTips = true;
	int32 TipsSeen = 0;
	/** Graphics. -1 / 0 = leave what the engine (or the phone's device profile) picked. */
	int32 GfxView = -1;
	int32 GfxShadow = -1;
	int32 GfxEffects = -1;
	int32 GfxPost = -1;
	int32 GfxTexture = -1;
	int32 GfxAA = -1;
	/** 3D resolution in percent of the screen (0 = default). */
	float RenderScale = 0.f;
	/** -1 = default, 0 = unlimited. */
	int32 FpsLimit = -1;
	bool bVSync = false;
	FString LastAddress = TEXT("127.0.0.1");
	/** EDHDifficulty of the next new run (and of a hosted server). */
	int32 Difficulty = 1;
	/** Last Stand: the arena picked last (DHArenaMap). */
	int32 LastArena = 0;
	/** DHKit picked for the next new run (used only while it is unlocked). */
	int32 StarterKit = 0;
	/** Best solo run. */
	int32 BestNight = 0;
	int32 BestScore = 0;
	/** Last Stand: the furthest wave reached. */
	int32 BestWave = 0;
	/** Campaign: a bit for every campaign played through to its rescue. */
	int32 CampaignDone = 0;
	/** Best daily run of the most recent day played (YYYYMMDD). */
	int32 DailyDate = 0;
	int32 DailyBestNight = 0;
	int32 DailyBestScore = 0;

	/** Touch layout: the HUD and the touch controls are laid out in 1080-tall units for wide phone screens. A narrower
	 *  screen (a foldable's inner display is about 4:3, a split-screen window even narrower) shrinks them with its
	 *  width, so the move stick, the item row and the right thumb cluster keep apart. 1 on 16:10 and wider. */
	static float LayoutFit(float Width, float Height) { return FMath::Clamp(Width / FMath::Max(Height, 1.f) / 1.6f, 0.45f, 1.f); }

	static FDHUserSettings& Get();
	void Load();
	void Save() const;
	/** Pushes volume / window mode to the engine (sensitivity and FOV are read by the character). */
	void ApplyEngine(bool bWindowMode = false) const;
	/** Pushes the graphics options to the engine (scalability, 3D resolution, frame rate, vsync). */
	void ApplyGraphics() const;
	/** Phone or tablet, or a PC started with -touch. */
	static bool IsTouchDevice();
	/** Phone or tablet. */
	static bool IsMobile();
};

/** Order = order of the pages in the widget switcher. */
enum class EDHMenuPage : uint8 { Main, Pause, Settings, Join, Perks, Shop, GameOver, Stats, Kit, Maps, Campaign, Count };

/** Code-only menu (no UMG assets): main, pause, settings, join-by-IP, perk pick, trader and game over. */
class DEADHOUR_API SDHMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SDHMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADHPlayerController>, Owner)
		SLATE_ARGUMENT(EDHMenuPage, Page)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void ShowPage(EDHMenuPage Page);
	EDHMenuPage GetPage() const { return CurrentPage; }
	/** Main menu, or a page opened from it (join, settings): the game has not started yet. */
	bool IsOverMainMenu() const
	{
		return CurrentPage == EDHMenuPage::Main || CurrentPage == EDHMenuPage::Join || CurrentPage == EDHMenuPage::Maps || CurrentPage == EDHMenuPage::Campaign
			|| (CurrentPage == EDHMenuPage::Settings && SettingsReturn == EDHMenuPage::Main)
			|| (CurrentPage == EDHMenuPage::Stats && StatsReturn == EDHMenuPage::Main)
			|| (CurrentPage == EDHMenuPage::Kit && KitReturn == EDHMenuPage::Main);
	}
	/** Game over, or the kit pick opened from it (a new run is next). */
	bool IsOverGameOver() const
	{
		return CurrentPage == EDHMenuPage::GameOver || (CurrentPage == EDHMenuPage::Kit && KitReturn == EDHMenuPage::GameOver);
	}
	/** Scrolls the settings / stats list (tests). */
	void ScrollSettings(float Offset);
	void ScrollStats(float Offset);
	/** Puts gamepad / keyboard focus on the page's first control (next frame, once the page is laid out). */
	void FocusDefault();

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FNavigationReply OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent) override;

private:
	TSharedRef<SWidget> MakeButton(const TAttribute<FText>& Label, FOnClicked OnClicked, bool bPrimary = false);
	TSharedRef<SWidget> MakeSlider(const FText& Label, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FText()> ValueText);
	TSharedRef<SWidget> MakeCheck(const FText& Label, TFunction<bool()> Get, TFunction<void(bool)> Set);
	/** "Label   < Value >" row for a list of options. */
	TSharedRef<SWidget> MakeChoice(const FText& Label, TArray<FText> Options, TFunction<int32()> Get, TFunction<void(int32)> Set);
	TSharedRef<SWidget> MakeHeader(const FText& Label);
	TSharedRef<SWidget> MakePanel(const FText& Title, const FText& Subtitle, TSharedRef<SWidget> Content, float Width = 460.f);
	TSharedRef<SWidget> MakePerkButton(int32 Index);
	TSharedRef<SWidget> MakeShopRow(int32 Index);
	/** Starting kit card: tap to start the run with it (locked ones show what unlocks them). */
	TSharedRef<SWidget> MakeKitRow(int32 Kit);
	/** What starts once a kit is picked. */
	enum class EKitThen : uint8 { Solo, Restart, Host };
	/** A new run: the kit page first when more than one kit is unlocked, else straight away. */
	void StartNew(EKitThen Then);
	void RunKitThen();
	EKitThen KitThen = EKitThen::Solo;
	/** Page the kit page returns to (main menu or game over). */
	EDHMenuPage KitReturn = EDHMenuPage::Main;
	void Click() const;
	FReply Back();
	ADHPlayerState* GetPS() const;
	/** EDHPerk offered at Index, or MAX. */
	uint8 GetOffer(int32 Index) const;
	void PickPerk(int32 Index);
	FText GameOverStats() const;
	FText GameOverRecord() const;
	/** "Getoetet von: BRUTE", "Verblutet" ... (empty when unknown). */
	FText GameOverCause() const;
	/** "Neue Startausruestung: ..." for kits this run unlocked, else empty. */
	FText GameOverKits() const;
	double LastPickTime = 0.0;

	// ---- gamepad / keyboard navigation ----
	/** Candidates for a page's first focus, in order (the first enabled, visible one wins). */
	void AddFocus(EDHMenuPage Page, const TWeakPtr<SWidget>& Widget) { PageFocus[(int32)Page].Add(Widget); }
	/** Candidate that is only taken while Prefer() is true (shop: the first item you can afford). */
	void AddPreferredFocus(EDHMenuPage Page, const TWeakPtr<SWidget>& Widget, TFunction<bool()> Prefer);
	TMap<const SWidget*, TFunction<bool()>> FocusPreferred;
	EActiveTimerReturnType OnFocusTimer(double InCurrentTime, float InDeltaTime);
	TArray<TWeakPtr<SWidget>> PageFocus[(int32)EDHMenuPage::Count];
	/** The control the last Make* call built (to register it with AddFocus). */
	TWeakPtr<SWidget> LastFocusable;
	/** "< value >" rows: the focusable value button -> step left / right with the d-pad or stick. */
	TMap<const SWidget*, TFunction<void(int32)>> ChoiceSteps;
	bool bFocusQueued = false;

	TWeakObjectPtr<ADHPlayerController> Owner;
	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SEditableTextBox> AddressBox;
	TSharedPtr<class SScrollBox> SettingsScroll;
	TSharedPtr<class SScrollBox> StatsScroll;
	EDHMenuPage CurrentPage = EDHMenuPage::Main;
	/** Page settings returns to. */
	EDHMenuPage SettingsReturn = EDHMenuPage::Main;
	/** Page the stats page returns to. */
	EDHMenuPage StatsReturn = EDHMenuPage::Main;
	/** Main menu: a saved solo run can be continued (and "new game" asks twice before it is replaced). */
	bool bHasRun = false;
	bool bConfirmNew = false;
	bool bConfirmDaily = false;
	/** Game over: the same kind of run again (the daily run after a daily run). */
	void PlayAgain();
	/** Last Stand's map page: hosting for friends (else alone). */
	bool bMapsHost = false;
	void StartWaves(uint8 Map);
	/** The campaign page: hosting for friends (else alone). */
	bool bCampaignHost = false;
	void StartCampaign(uint8 Campaign, uint8 Chapter);
	FText RunInfo;
};
