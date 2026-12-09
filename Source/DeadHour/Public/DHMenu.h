#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class ADHPlayerController;
class SWidgetSwitcher;
class SEditableTextBox;

/** Player options, saved in GameUserSettings.ini [DeadHour.Settings]. */
struct DEADHOUR_API FDHUserSettings
{
	float Sensitivity = 1.f;
	float Fov = 90.f;
	float Volume = 1.f;
	bool bInvertY = false;
	bool bFullscreen = false;
	FString LastAddress = TEXT("127.0.0.1");

	static FDHUserSettings& Get();
	void Load();
	void Save() const;
	/** Pushes volume / window mode to the engine (sensitivity and FOV are read by the character). */
	void ApplyEngine(bool bWindowMode = false) const;
};

enum class EDHMenuPage : uint8 { Main, Pause, Settings, Join };

/** Code-only menu (no UMG assets): main menu, pause menu, settings and join-by-IP. */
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
	TSharedRef<SWidget> MakePanel(const FText& Title, const FText& Subtitle, TSharedRef<SWidget> Content);
	void Click() const;
	FReply Back();

	TWeakObjectPtr<ADHPlayerController> Owner;
	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SEditableTextBox> AddressBox;
	EDHMenuPage CurrentPage = EDHMenuPage::Main;
	/** Page settings returns to. */
	EDHMenuPage SettingsReturn = EDHMenuPage::Main;
};
