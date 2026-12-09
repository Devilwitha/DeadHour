#include "DHMenu.h"

#include "DHPlayerController.h"
#include "DHAssetSettings.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "DHMenu"

// ============================================================================
// Settings
// ============================================================================

namespace
{
	const TCHAR* Section = TEXT("DeadHour.Settings");
	const FLinearColor Accent(0.85f, 0.18f, 0.12f);
	const FLinearColor PanelColor(0.02f, 0.02f, 0.025f, 0.86f);

	FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}
}

FDHUserSettings& FDHUserSettings::Get()
{
	static FDHUserSettings Settings;
	static bool bLoaded = false;
	if (!bLoaded)
	{
		bLoaded = true;
		Settings.Load();
	}
	return Settings;
}

void FDHUserSettings::Load()
{
	GConfig->GetFloat(Section, TEXT("Sensitivity"), Sensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Fullscreen"), bFullscreen, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("LastAddress"), LastAddress, GGameUserSettingsIni);
	Sensitivity = FMath::Clamp(Sensitivity, 0.1f, 4.f);
	Fov = FMath::Clamp(Fov, 70.f, 110.f);
	Volume = FMath::Clamp(Volume, 0.f, 1.f);
}

void FDHUserSettings::Save() const
{
	GConfig->SetFloat(Section, TEXT("Sensitivity"), Sensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Fullscreen"), bFullscreen, GGameUserSettingsIni);
	GConfig->SetString(Section, TEXT("LastAddress"), *LastAddress, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void FDHUserSettings::ApplyEngine(bool bWindowMode) const
{
	if (GEngine)
	{
		if (FAudioDeviceHandle Audio = GEngine->GetMainAudioDevice())
		{
			Audio->SetTransientPrimaryVolume(Volume);
		}
		UGameUserSettings* GUS = bWindowMode ? GEngine->GetGameUserSettings() : nullptr;
		if (GUS)
		{
			const EWindowMode::Type Mode = bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed;
			if (GUS->GetFullscreenMode() != Mode)
			{
				GUS->SetFullscreenMode(Mode);
				if (bFullscreen)
				{
					GUS->SetScreenResolution(GUS->GetDesktopResolution());
				}
				GUS->ApplySettings(false);
			}
		}
	}
}

// ============================================================================
// Widget
// ============================================================================

void SDHMenu::Construct(const FArguments& InArgs)
{
	Owner = InArgs._Owner;
	FDHUserSettings& S = FDHUserSettings::Get();

	// ---- pages ----
	TSharedRef<SVerticalBox> MainButtons = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Solo", "SOLO SPIELEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuSolo(); return FReply::Handled(); }), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Host", "SERVER HOSTEN (LAN)"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuHost(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Join", "SERVER BEITRETEN"), FOnClicked::CreateLambda([this]() { Click(); ShowPage(EDHMenuPage::Join); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Settings", "EINSTELLUNGEN"), FOnClicked::CreateLambda([this]() { Click(); SettingsReturn = EDHMenuPage::Main; ShowPage(EDHMenuPage::Settings); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit", "BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))];

	TSharedRef<SVerticalBox> PauseButtons = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Resume", "WEITERSPIELEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->CloseMenu(); return FReply::Handled(); }), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Settings2", "EINSTELLUNGEN"), FOnClicked::CreateLambda([this]() { Click(); SettingsReturn = EDHMenuPage::Pause; ShowPage(EDHMenuPage::Settings); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("ToMain", "HAUPTMENUE"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuMainMenu(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit2", "SPIEL BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))];

	TSharedRef<SVerticalBox> SettingsBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[MakeSlider(LOCTEXT("Sens", "Maus-Empfindlichkeit"),
			[]() { return (FDHUserSettings::Get().Sensitivity - 0.1f) / 3.9f; },
			[](float V) { FDHUserSettings::Get().Sensitivity = 0.1f + V * 3.9f; },
			[]() { return FText::AsNumber(FMath::RoundToFloat(FDHUserSettings::Get().Sensitivity * 100.f) / 100.f); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[MakeSlider(LOCTEXT("Fov", "Sichtfeld (FOV)"),
			[]() { return (FDHUserSettings::Get().Fov - 70.f) / 40.f; },
			[](float V) { FDHUserSettings::Get().Fov = FMath::RoundToFloat(70.f + V * 40.f); },
			[]() { return FText::AsNumber(FMath::RoundToInt(FDHUserSettings::Get().Fov)); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[MakeSlider(LOCTEXT("Vol", "Lautstaerke"),
			[]() { return FDHUserSettings::Get().Volume; },
			[](float V) { FDHUserSettings::Get().Volume = V; FDHUserSettings::Get().ApplyEngine(); },
			[]() { return FText::AsPercent(FDHUserSettings::Get().Volume); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[MakeCheck(LOCTEXT("Invert", "Maus Y invertieren"),
			[]() { return FDHUserSettings::Get().bInvertY; },
			[](bool b) { FDHUserSettings::Get().bInvertY = b; })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8)[MakeCheck(LOCTEXT("Full", "Vollbild"),
			[]() { return FDHUserSettings::Get().bFullscreen; },
			[](bool b) { FDHUserSettings::Get().bFullscreen = b; FDHUserSettings::Get().ApplyEngine(true); })]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)[MakeButton(LOCTEXT("Back", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }), true)];

	TSharedRef<SVerticalBox> JoinBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(STextBlock).Text(LOCTEXT("Ip", "IP-Adresse des Hosts (z.B. 192.168.0.10)")).Font(Font(13)).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)
		[
			SNew(SBox).HeightOverride(44.f)
			[
				SAssignNew(AddressBox, SEditableTextBox)
				.Text(FText::FromString(S.LastAddress))
				.Font(Font(18))
				.OnTextCommitted_Lambda([this](const FText& T, ETextCommit::Type Type)
				{
					if (Type == ETextCommit::OnEnter && Owner.IsValid())
					{
						Owner->MenuJoin(T.ToString());
					}
				})
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10)[MakeButton(LOCTEXT("Connect", "VERBINDEN"), FOnClicked::CreateLambda([this]()
		{
			Click();
			if (Owner.IsValid() && AddressBox.IsValid())
			{
				Owner->MenuJoin(AddressBox->GetText().ToString());
			}
			return FReply::Handled();
		}), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Back2", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }))];

	const FText Tagline = LOCTEXT("Tag", "Pluendern bei Tag.  Verbarrikadieren bei Daemmerung.  Ueberleben um Mitternacht.");

	ChildSlot
	[
		SNew(SOverlay)
		// dim the world behind the menu
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this]() { return CurrentPage == EDHMenuPage::Pause || SettingsReturn == EDHMenuPage::Pause && CurrentPage == EDHMenuPage::Settings ? FLinearColor(0.f, 0.f, 0.f, 0.55f) : FLinearColor(0.f, 0.f, 0.f, 0.35f); })
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)
		[
			SAssignNew(Switcher, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot()[MakePanel(LOCTEXT("Title", "DEAD HOUR"), Tagline, MainButtons)]
			+ SWidgetSwitcher::Slot()[MakePanel(LOCTEXT("Paused", "PAUSE"), FText::GetEmpty(), PauseButtons)]
			+ SWidgetSwitcher::Slot()[MakePanel(LOCTEXT("SettingsT", "EINSTELLUNGEN"), FText::GetEmpty(), SettingsBox)]
			+ SWidgetSwitcher::Slot()[MakePanel(LOCTEXT("JoinT", "BEITRETEN"), LOCTEXT("JoinSub", "Spiel im LAN / per IP beitreten (Port 7777)"), JoinBox)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([this]() { return CurrentPage == EDHMenuPage::Main ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Text(LOCTEXT("Controls", "WASD laufen  |  Maus zielen/schiessen  |  Rechte Maustaste: Kimme & Korn  |  Shift sprinten / Atem anhalten  |  R nachladen  |  F benutzen  |  B bauen  |  Esc Pause"))
			.Font(Font(11))
			.ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.6f))
		]
	];
	ShowPage(InArgs._Page);
}

TSharedRef<SWidget> SDHMenu::MakePanel(const FText& Title, const FText& Subtitle, TSharedRef<SWidget> Content)
{
	return SNew(SBox).WidthOverride(460.f)
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(PanelColor)
		.Padding(FMargin(34.f, 30.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(Title).Font(Font(44, true)).ColorAndOpacity(FLinearColor(0.95f, 0.93f, 0.9f))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
			[
				SNew(SBox).HeightOverride(4.f).WidthOverride(90.f).HAlign(HAlign_Left)
				[
					SNew(SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(Accent)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 18)
			[
				SNew(STextBlock).Text(Subtitle).Font(Font(12)).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
				.Visibility(Subtitle.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible)
			]
			+ SVerticalBox::Slot().AutoHeight()[Content]
		]
	];
}

TSharedRef<SWidget> SDHMenu::MakeButton(const FText& Label, FOnClicked OnClicked, bool bPrimary)
{
	return SNew(SBox).HeightOverride(48.f)
	[
		SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity(bPrimary ? Accent : FLinearColor(0.16f, 0.16f, 0.18f))
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(16.f, 0.f))
		.OnClicked(OnClicked)
		[
			SNew(STextBlock).Text(Label).Font(Font(16, true)).ColorAndOpacity(FLinearColor::White)
		]
	];
}

TSharedRef<SWidget> SDHMenu::MakeSlider(const FText& Label, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FText()> ValueText)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text_Lambda(MoveTemp(ValueText)).Font(Font(14, true)).ColorAndOpacity(Accent)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(SSlider)
			.Value_Lambda(MoveTemp(Get))
			.SliderBarColor(FLinearColor(0.3f, 0.3f, 0.3f))
			.SliderHandleColor(Accent)
			.OnValueChanged_Lambda([this, Set](float V) { Set(V); if (Owner.IsValid()) Owner->ApplyUserSettings(); })
		];
}

TSharedRef<SWidget> SDHMenu::MakeCheck(const FText& Label, TFunction<bool()> Get, TFunction<void(bool)> Set)
{
	return SNew(SCheckBox)
		.IsChecked_Lambda([Get]() { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Set](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); if (Owner.IsValid()) Owner->ApplyUserSettings(); })
		[
			SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)
		];
}

void SDHMenu::ShowPage(EDHMenuPage Page)
{
	if (CurrentPage == EDHMenuPage::Settings && Page != EDHMenuPage::Settings)
	{
		FDHUserSettings::Get().Save();
	}
	CurrentPage = Page;
	if (Switcher.IsValid())
	{
		Switcher->SetActiveWidgetIndex((int32)Page);
	}
}

FReply SDHMenu::Back()
{
	if (CurrentPage == EDHMenuPage::Settings)
	{
		ShowPage(SettingsReturn);
	}
	else if (CurrentPage == EDHMenuPage::Join)
	{
		ShowPage(EDHMenuPage::Main);
	}
	else if (CurrentPage == EDHMenuPage::Pause && Owner.IsValid())
	{
		Owner->CloseMenu();
	}
	return FReply::Handled();
}

FReply SDHMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		return Back();
	}
	if ((Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) && Owner.IsValid() && !(AddressBox.IsValid() && AddressBox->HasKeyboardFocus()))
	{
		if (CurrentPage == EDHMenuPage::Main) { Click(); Owner->MenuSolo(); return FReply::Handled(); }
		if (CurrentPage == EDHMenuPage::Pause) { Click(); Owner->CloseMenu(); return FReply::Handled(); }
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

void SDHMenu::Click() const
{
	if (Owner.IsValid())
	{
		if (USoundBase* Sound = DHAssets::Load(UDHAssetSettings::Get()->MenuClickSound))
		{
			UGameplayStatics::PlaySound2D(Owner.Get(), Sound, 0.6f);
		}
	}
}

#undef LOCTEXT_NAMESPACE
