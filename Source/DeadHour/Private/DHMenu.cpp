#include "DHMenu.h"

#include "DHPlayerController.h"
#include "DHAssetSettings.h"
#include "DHPlayerState.h"
#include "DHGameState.h"
#include "DHTypes.h"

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
#include "Widgets/Layout/SScrollBox.h"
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
	GConfig->GetInt(Section, TEXT("BestNight"), BestNight, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestScore"), BestScore, GGameUserSettingsIni);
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
	GConfig->SetInt(Section, TEXT("BestNight"), BestNight, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("BestScore"), BestScore, GGameUserSettingsIni);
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit", "BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
		[
			SNew(STextBlock)
			.Visibility_Lambda([]() { return FDHUserSettings::Get().BestNight > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
			.Text_Lambda([]() { return FText::Format(LOCTEXT("Best", "Rekord: Nacht {0}  -  {1} Punkte"), FDHUserSettings::Get().BestNight, FDHUserSettings::Get().BestScore); })
			.Font(Font(13, true))
			.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
		];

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

	// ---- level up: three perks to pick from ----
	TSharedRef<SVerticalBox> PerkBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[MakePerkButton(0)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[MakePerkButton(1)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[MakePerkButton(2)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				const ADHPlayerState* PS = GetPS();
				const int32 Points = PS ? PS->PerkPoints : 0;
				return Points > 1 ? FText::Format(LOCTEXT("PerkMore", "Noch {0} Perks zu waehlen  |  1/2/3 waehlen  |  Esc spaeter"), Points)
				                  : LOCTEXT("PerkKeys", "1/2/3 waehlen  |  Esc spaeter");
			})
			.Font(Font(12))
			.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
		];

	// ---- trader ----
	TSharedRef<SScrollBox> ShopList = SNew(SScrollBox);
	for (int32 i = 0; i < DHData::NumShopItems(); ++i)
	{
		ShopList->AddSlot().Padding(0, 3, 8, 3)[MakeShopRow(i)];
	}
	TSharedRef<SVerticalBox> ShopBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			SNew(STextBlock)
			.Text_Lambda([this]() { const ADHPlayerState* PS = GetPS(); return FText::Format(LOCTEXT("Cash", "BARGELD   ${0}"), FText::AsNumber(PS ? PS->Cash : 0)); })
			.Font(Font(22, true))
			.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(560.f)[ShopList]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[MakeButton(LOCTEXT("ShopClose", "SCHLIESSEN"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }))];

	// ---- game over (solo) ----
	TSharedRef<SVerticalBox> OverBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverStats(); }).Font(Font(16)).ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 18)
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverRecord(); }).Font(Font(18, true)).ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Again", "NOCHMAL SPIELEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuRestart(); return FReply::Handled(); }), true)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("ToMain3", "HAUPTMENUE"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuMainMenu(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit3", "BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))];

	const FText Tagline = LOCTEXT("Tag", "Pluendern bei Tag.  Verbarrikadieren bei Daemmerung.  Ueberleben um Mitternacht.");

	ChildSlot
	[
		SNew(SOverlay)
		// dim the world behind the menu
		+ SOverlay::Slot()
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor_Lambda([this]()
			{
				if (CurrentPage == EDHMenuPage::GameOver) return FLinearColor(0.12f, 0.f, 0.f, 0.7f);
				if (CurrentPage == EDHMenuPage::Perks || CurrentPage == EDHMenuPage::Shop) return FLinearColor(0.f, 0.f, 0.f, 0.45f);
				return CurrentPage == EDHMenuPage::Pause || SettingsReturn == EDHMenuPage::Pause && CurrentPage == EDHMenuPage::Settings ? FLinearColor(0.f, 0.f, 0.f, 0.55f) : FLinearColor(0.f, 0.f, 0.f, 0.35f);
			})
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SAssignNew(Switcher, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("Title", "DEAD HOUR"), Tagline, MainButtons)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("Paused", "PAUSE"), FText::GetEmpty(), PauseButtons)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("SettingsT", "EINSTELLUNGEN"), FText::GetEmpty(), SettingsBox)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("JoinT", "BEITRETEN"), LOCTEXT("JoinSub", "Spiel im LAN / per IP beitreten (Port 7777)"), JoinBox)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("PerksT", "LEVEL UP"), LOCTEXT("PerksSub", "Waehle einen Perk. Er bleibt fuer den Rest des Spiels."), PerkBox, 560.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("ShopT", "HAENDLER"), LOCTEXT("ShopSub", "Geld gibt es fuer Kills, Kopfschuesse, Versorgungskisten und jede ueberlebte Nacht."), ShopBox, 620.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("OverT", "DU BIST TOT"), LOCTEXT("OverSub", "Die Horde hat dich erwischt."), OverBox, 520.f)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([this]() { return CurrentPage == EDHMenuPage::Main ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Text(LOCTEXT("Controls", "WASD laufen  |  Maus zielen/schiessen  |  Rechte Maustaste: Kimme & Korn  |  Shift sprinten / Atem anhalten  |  R nachladen  |  F benutzen / Haendler  |  G Granate  |  B bauen  |  N bereit  |  U Perks  |  Esc Pause"))
			.Font(Font(11))
			.ColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.6f))
		]
	];
	ShowPage(InArgs._Page);
}

TSharedRef<SWidget> SDHMenu::MakePanel(const FText& Title, const FText& Subtitle, TSharedRef<SWidget> Content, float Width)
{
	return SNew(SBox).WidthOverride(Width)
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
	else if ((CurrentPage == EDHMenuPage::Pause || CurrentPage == EDHMenuPage::Perks || CurrentPage == EDHMenuPage::Shop) && Owner.IsValid())
	{
		Owner->CloseMenu();
	}
	return FReply::Handled();
}

FReply SDHMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (CurrentPage == EDHMenuPage::GameOver)
	{
		if ((Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) && Owner.IsValid())
		{
			Click();
			Owner->MenuRestart();
		}
		return FReply::Handled();
	}
	if (CurrentPage == EDHMenuPage::Perks)
	{
		const int32 Pick = Key == EKeys::One || Key == EKeys::NumPadOne ? 0 : Key == EKeys::Two || Key == EKeys::NumPadTwo ? 1 : Key == EKeys::Three || Key == EKeys::NumPadThree ? 2 : -1;
		if (Pick >= 0)
		{
			PickPerk(Pick);
			return FReply::Handled();
		}
		if (Key == EKeys::U)
		{
			return Back();
		}
	}
	if (CurrentPage == EDHMenuPage::Shop && (Key == EKeys::F || Key == EKeys::Tab))
	{
		return Back();
	}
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

ADHPlayerState* SDHMenu::GetPS() const
{
	return Owner.IsValid() ? Owner->GetPlayerState<ADHPlayerState>() : nullptr;
}

uint8 SDHMenu::GetOffer(int32 Index) const
{
	const ADHPlayerState* PS = GetPS();
	return PS && PS->PerkOffer.IsValidIndex(Index) ? PS->PerkOffer[Index] : (uint8)EDHPerk::MAX;
}

void SDHMenu::PickPerk(int32 Index)
{
	// one pick per offer: wait a moment for the next offer to arrive before taking another
	const double Now = FPlatformTime::Seconds();
	if (!Owner.IsValid() || GetOffer(Index) >= (uint8)EDHPerk::MAX || Now - LastPickTime < 0.4)
	{
		return;
	}
	LastPickTime = Now;
	Click();
	Owner->ServerChoosePerk(Index);
}

TSharedRef<SWidget> SDHMenu::MakePerkButton(int32 Index)
{
	auto Def = [this, Index]() -> const FDHPerkDef* { const uint8 P = GetOffer(Index); return P < (uint8)EDHPerk::MAX ? &DHData::GetPerk((EDHPerk)P) : nullptr; };
	return SNew(SBox).HeightOverride(86.f)
	.Visibility_Lambda([this, Index]() { return GetOffer(Index) < (uint8)EDHPerk::MAX ? EVisibility::Visible : EVisibility::Collapsed; })
	[
		SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity(FLinearColor(0.16f, 0.16f, 0.18f))
		.ContentPadding(FMargin(16.f, 8.f))
		.VAlign(VAlign_Center)
		.OnClicked_Lambda([this, Index]() { PickPerk(Index); return FReply::Handled(); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 12, 0)
				[
					SNew(STextBlock).Text(FText::Format(LOCTEXT("PerkKey", "[{0}]"), Index + 1)).Font(Font(16, true)).ColorAndOpacity(Accent)
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text_Lambda([Def]() { const FDHPerkDef* D = Def(); return D ? FText::FromString(FString(D->Name).ToUpper()) : FText::GetEmpty(); }).Font(Font(18, true)).ColorAndOpacity(FLinearColor::White)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text_Lambda([this, Index, Def]()
					{
						const FDHPerkDef* D = Def();
						const ADHPlayerState* PS = GetPS();
						if (!D || !PS) return FText::GetEmpty();
						return FText::Format(LOCTEXT("PerkLv", "Stufe {0} / {1}"), PS->GetPerk((EDHPerk)GetOffer(Index)) + 1, D->MaxLevel);
					})
					.Font(Font(12, true))
					.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
			[
				SNew(STextBlock).Text_Lambda([Def]() { const FDHPerkDef* D = Def(); return D ? FText::FromString(D->Effect) : FText::GetEmpty(); }).Font(Font(13)).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
			]
		]
	];
}

TSharedRef<SWidget> SDHMenu::MakeShopRow(int32 Index)
{
	const FDHShopDef& Def = DHData::GetShopItem(Index);
	auto CanBuy = [this, Index]() { return Owner.IsValid() && Owner->ShopBlockReason(Index).IsEmpty(); };
	return SNew(SBox).HeightOverride(40.f)
	[
		SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([CanBuy]() { return CanBuy() ? FLinearColor(0.16f, 0.16f, 0.18f) : FLinearColor(0.07f, 0.07f, 0.08f); })
		.IsEnabled_Lambda(CanBuy)
		.ContentPadding(FMargin(14.f, 0.f))
		.VAlign(VAlign_Center)
		.OnClicked_Lambda([this, Index]() { Click(); if (Owner.IsValid()) Owner->ServerBuy(Index); return FReply::Handled(); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text(FText::FromString(Def.Name)).Font(Font(14, true))
				.ColorAndOpacity_Lambda([CanBuy]() { return CanBuy() ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)
			[
				SNew(STextBlock)
				.Text_Lambda([this, Index]() { return Owner.IsValid() ? FText::FromString(Owner->ShopBlockReason(Index)) : FText::GetEmpty(); })
				.Font(Font(11))
				.ColorAndOpacity(FLinearColor(0.85f, 0.45f, 0.35f))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 0)
			[
				SNew(SBox).WidthOverride(70.f).HAlign(HAlign_Right)
				[
					SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("$%d"), Def.Price))).Font(Font(15, true))
					.ColorAndOpacity_Lambda([CanBuy]() { return CanBuy() ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor(0.5f, 0.42f, 0.2f); })
				]
			]
		]
	];
}

FText SDHMenu::GameOverStats() const
{
	const ADHPlayerState* PS = GetPS();
	const ADHGameState* GS = Owner.IsValid() ? Owner->GetWorld()->GetGameState<ADHGameState>() : nullptr;
	if (!PS)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::Printf(
		TEXT("Nacht erreicht:   %d\nNaechte ueberlebt:   %d\nInfizierte getoetet:   %d   (%d Kopfschuesse)\nBehemoths erlegt:   %d\nLevel:   %d\nPunkte:   %d"),
		GS ? GS->DayNumber : 1, PS->NightsSurvived, PS->ZombieKills, PS->Headshots, PS->BossKills, PS->Level, PS->TotalScore));
}

FText SDHMenu::GameOverRecord() const
{
	const ADHPlayerState* PS = GetPS();
	const ADHGameState* GS = Owner.IsValid() ? Owner->GetWorld()->GetGameState<ADHGameState>() : nullptr;
	if (!PS || !Owner.IsValid())
	{
		return FText::GetEmpty();
	}
	const int32 Night = GS ? GS->DayNumber : 1;
	if (Night > Owner->PrevBestNight || PS->TotalScore > Owner->PrevBestScore)
	{
		return LOCTEXT("NewBest", "NEUER REKORD!");
	}
	return FText::Format(LOCTEXT("OldBest", "Rekord: Nacht {0}  -  {1} Punkte"), Owner->PrevBestNight, Owner->PrevBestScore);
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
