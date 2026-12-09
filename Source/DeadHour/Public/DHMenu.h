#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADHPlayerController;
class SWidgetSwitcher;
class SEditableTextBox;
class ADHPlayerState;

/** Player options, saved in GameUserSettings.ini [DeadHour.Settings]. */
struct DEADHOUR_API FDHUserSettings
{
	float Sensitivity = 1.f;
	float Fov = 90.f;
	float Volume = 1.f;
	bool bInvertY = false;
	bool bFullscreen = false;
	FString LastAddress = TEXT("127.0.0.1");
	/** Best solo run. */
	int32 BestNight = 0;
	int32 BestScore = 0;

	static FDHUserSettings& Get();
	void Load();
	void Save() const;
	/** Pushes volume / window mode to the engine (sensitivity and FOV are read by the character). */
	void ApplyEngine(bool bWindowMode = false) const;
};

/** Order = order of the pages in the widget switcher. */
enum class EDHMenuPage : uint8 { Main, Pause, Settings, Join, Perks, Shop, GameOver };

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

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FOnClicked OnClicked, bool bPrimary = false);
	TSharedRef<SWidget> MakeSlider(const FText& Label, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FText()> ValueText);
	TSharedRef<SWidget> MakeCheck(const FText& Label, TFunction<bool()> Get, TFunction<void(bool)> Set);
	TSharedRef<SWidget> MakePanel(const FText& Title, const FText& Subtitle, TSharedRef<SWidget> Content, float Width = 460.f);
	TSharedRef<SWidget> MakePerkButton(int32 Index);
	TSharedRef<SWidget> MakeShopRow(int32 Index);
	void Click() const;
	FReply Back();
	ADHPlayerState* GetPS() const;
	/** EDHPerk offered at Index, or MAX. */
	uint8 GetOffer(int32 Index) const;
	void PickPerk(int32 Index);
	FText GameOverStats() const;
	FText GameOverRecord() const;
	double LastPickTime = 0.0;

	TWeakObjectPtr<ADHPlayerController> Owner;
	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SEditableTextBox> AddressBox;
	EDHMenuPage CurrentPage = EDHMenuPage::Main;
	/** Page settings returns to. */
	EDHMenuPage SettingsReturn = EDHMenuPage::Main;
};
