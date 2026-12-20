#include "DHMenu.h"

#include "DHPlayerController.h"
#include "DHSaveGame.h"
#include "DHAssetSettings.h"
#include "DHPlayerState.h"
#include "DHGameState.h"
#include "DHTypes.h"
#include "DHInputDevice.h"
#include "DHStats.h"

#include "AudioDevice.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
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

	/** Fingers need bigger buttons than a mouse. */
	float RowHeight(float Mouse, float Touch)
	{
		return FDHUserSettings::IsTouchDevice() ? Touch : Mouse;
	}

	const int32 FpsChoices[] = { 30, 45, 60, 90, 120, 0 };

	/** Focus moved here by the gamepad or the keyboard (not set by a mouse click or by code). */
	bool HasNavFocus(const TWeakPtr<SWidget>& Weak)
	{
		const TSharedPtr<SWidget> W = Weak.Pin();
		const TOptional<EFocusCause> Cause = W.IsValid() ? W->HasAnyUserFocus() : TOptional<EFocusCause>();
		return Cause.IsSet() && Cause.GetValue() == EFocusCause::Navigation;
	}

	/** A light frame around the control the gamepad is on (Slate buttons show no focus by themselves). */
	TSharedRef<SWidget> FocusFrame(TSharedRef<SWidget> Content, TSharedRef<TWeakPtr<SWidget>> Target)
	{
		static const FSlateRoundedBoxBrush Frame(FLinearColor::Transparent, 4.f, FLinearColor(1.f, 0.82f, 0.45f), 2.f);
		return SNew(SOverlay)
			+ SOverlay::Slot()[Content]
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(&Frame)
				.Visibility_Lambda([Target]() { return HasNavFocus(*Target) ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			];
	}

	FLinearColor Brighter(const FLinearColor& C)
	{
		return FLinearColor(C.R * 1.5f + 0.08f, C.G * 1.5f + 0.08f, C.B * 1.5f + 0.08f, 1.f);
	}
}

bool FDHUserSettings::IsMobile()
{
#if PLATFORM_ANDROID || PLATFORM_IOS
	return true;
#else
	return false;
#endif
}

bool FDHUserSettings::IsTouchDevice()
{
	static const bool bTouch = IsMobile() || FParse::Param(FCommandLine::Get(), TEXT("touch"));
	return bTouch;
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
	// phones: bigger HUD, 60 fps
	if (IsTouchDevice())
	{
		HudScale = 1.4f;
	}
	if (IsMobile())
	{
		FpsLimit = 60;
	}
	GConfig->GetFloat(Section, TEXT("Sensitivity"), Sensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Fullscreen"), bFullscreen, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("LastAddress"), LastAddress, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestNight"), BestNight, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestScore"), BestScore, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestWave"), BestWave, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("CampaignDone"), CampaignDone, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("DailyDate"), DailyDate, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("DailyBestNight"), DailyBestNight, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("DailyBestScore"), DailyBestScore, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("TouchSensitivity"), TouchSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("ButtonScale"), ButtonScale, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("ButtonOpacity"), ButtonOpacity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("AutoSprint"), bAutoSprint, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("AimAssist"), bAimAssist, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("AutoFire"), bAutoFire, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Vibration"), bVibration, GGameUserSettingsIni);
	{
		// "Fire:-120.0:35.5:1.10;Aim:..."
		FString Layout;
		GConfig->GetString(Section, TEXT("TouchLayout"), Layout, GGameUserSettingsIni);
		TArray<FString> Entries;
		Layout.ParseIntoArray(Entries, TEXT(";"));
		TouchLayout.Reset();
		for (const FString& Entry : Entries)
		{
			TArray<FString> Parts;
			if (Entry.ParseIntoArray(Parts, TEXT(":")) == 4)
			{
				FVector3f Place(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FMath::Clamp(FCString::Atof(*Parts[3]), 0.6f, 1.6f));
				TouchLayout.Add(FName(*Parts[0]), Place);
			}
		}
		++TouchLayoutStamp;
	}
	GConfig->GetFloat(Section, TEXT("GamepadSensitivity"), GamepadSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("HudScale"), HudScale, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("DamageNumbers"), bDamageNumbers, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Tips"), bTips, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
	Difficulty = FMath::Clamp(Difficulty, 0, 3);
	GConfig->GetInt(Section, TEXT("LastArena"), LastArena, GGameUserSettingsIni);
	LastArena = FMath::Clamp(LastArena, 0, DHArenaMap::Count - 1);
	GConfig->GetInt(Section, TEXT("StarterKit"), StarterKit, GGameUserSettingsIni);
	StarterKit = FMath::Clamp(StarterKit, 0, DHKit::Count - 1);
	GConfig->GetInt(Section, TEXT("TipsSeen"), TipsSeen, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxView"), GfxView, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxShadow"), GfxShadow, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxEffects"), GfxEffects, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxPost"), GfxPost, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxTexture"), GfxTexture, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("GfxAA"), GfxAA, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("RenderScale"), RenderScale, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("FpsLimit"), FpsLimit, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("VSync"), bVSync, GGameUserSettingsIni);
	TouchSensitivity = FMath::Clamp(TouchSensitivity, 0.2f, 3.f);
	GamepadSensitivity = FMath::Clamp(GamepadSensitivity, 0.3f, 3.f);
	ButtonScale = FMath::Clamp(ButtonScale, 0.7f, 1.5f);
	ButtonOpacity = FMath::Clamp(ButtonOpacity, 0.15f, 1.f);
	HudScale = FMath::Clamp(HudScale, 0.7f, 1.8f);
	RenderScale = RenderScale > 0.f ? FMath::Clamp(RenderScale, 50.f, 100.f) : 0.f;
	Sensitivity = FMath::Clamp(Sensitivity, 0.1f, 4.f);
	Fov = FMath::Clamp(Fov, 70.f, 110.f);
	Volume = FMath::Clamp(Volume, 0.f, 1.f);
	MusicVolume = FMath::Clamp(MusicVolume, 0.f, 1.f);
}

void FDHUserSettings::Save() const
{
	GConfig->SetFloat(Section, TEXT("Sensitivity"), Sensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Fov"), Fov, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("Volume"), Volume, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Fullscreen"), bFullscreen, GGameUserSettingsIni);
	GConfig->SetString(Section, TEXT("LastAddress"), *LastAddress, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("BestNight"), BestNight, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("BestScore"), BestScore, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("BestWave"), BestWave, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("CampaignDone"), CampaignDone, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("DailyDate"), DailyDate, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("DailyBestNight"), DailyBestNight, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("DailyBestScore"), DailyBestScore, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("TouchSensitivity"), TouchSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("ButtonScale"), ButtonScale, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("ButtonOpacity"), ButtonOpacity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("AutoSprint"), bAutoSprint, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("AimAssist"), bAimAssist, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("AutoFire"), bAutoFire, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Vibration"), bVibration, GGameUserSettingsIni);
	{
		FString Layout;
		for (const TPair<FName, FVector3f>& Pair : TouchLayout)
		{
			Layout += FString::Printf(TEXT("%s%s:%.1f:%.1f:%.2f"), Layout.IsEmpty() ? TEXT("") : TEXT(";"), *Pair.Key.ToString(), Pair.Value.X, Pair.Value.Y, Pair.Value.Z);
		}
		GConfig->SetString(Section, TEXT("TouchLayout"), *Layout, GGameUserSettingsIni);
	}
	GConfig->SetFloat(Section, TEXT("GamepadSensitivity"), GamepadSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("HudScale"), HudScale, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("DamageNumbers"), bDamageNumbers, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("Tips"), bTips, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Difficulty"), Difficulty, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("LastArena"), LastArena, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("StarterKit"), StarterKit, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("TipsSeen"), TipsSeen, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxView"), GfxView, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxShadow"), GfxShadow, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxEffects"), GfxEffects, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxPost"), GfxPost, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxTexture"), GfxTexture, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("GfxAA"), GfxAA, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("RenderScale"), RenderScale, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("FpsLimit"), FpsLimit, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("VSync"), bVSync, GGameUserSettingsIni);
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

void FDHUserSettings::ApplyGraphics() const
{
	// start from what is active (the phone's device profile picks levels on Android) and change only what the player set
	Scalability::FQualityLevels L = Scalability::GetQualityLevels();
	if (GfxView >= 0)    L.SetViewDistanceQuality(GfxView);
	if (GfxShadow >= 0)  L.SetShadowQuality(GfxShadow);
	if (GfxEffects >= 0) L.SetEffectsQuality(GfxEffects);
	if (GfxPost >= 0)    L.SetPostProcessQuality(GfxPost);
	if (GfxTexture >= 0) L.SetTextureQuality(GfxTexture);
	if (GfxAA >= 0)      L.SetAntiAliasingQuality(GfxAA);
	if (RenderScale > 0.f)
	{
		L.ResolutionQuality = RenderScale;
	}
	// forced: device profiles set these with a higher priority than normal scalability changes
	Scalability::SetQualityLevels(L, true);
	UGameUserSettings* GUS = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (GUS)
	{
		GUS->ScalabilityQuality = L; // so the engine's own settings pass doesn't undo it
	}
	if (FpsLimit >= 0)
	{
		if (IConsoleVariable* MaxFps = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS")))
		{
			MaxFps->SetWithCurrentPriority((float)FpsLimit);
		}
		if (GUS)
		{
			GUS->SetFrameRateLimit((float)FpsLimit);
		}
		if (IsMobile() && GEngine)
		{
			// phones pace frames to the display; ask for the rate we want
			GEngine->Exec(nullptr, *FString::Printf(TEXT("r.SetFramePace %d"), FpsLimit > 0 ? FpsLimit : 120));
		}
	}
	if (!IsMobile())
	{
		if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
		{
			VSync->SetWithCurrentPriority(bVSync ? 1 : 0);
		}
		if (GUS)
		{
			GUS->SetVSyncEnabled(bVSync);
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
	// a saved solo run (only looked up for the main menu)
	bHasRun = InArgs._Page == EDHMenuPage::Main && Owner.IsValid() && Owner->GetNetMode() == NM_Standalone && UDHSaveGame::HasRun();
	RunInfo = bHasRun ? UDHSaveGame::DescribeRun() : FText::GetEmpty();
	TSharedRef<SVerticalBox> MainButtons = SNew(SVerticalBox);
	if (bHasRun)
	{
		TSharedRef<SWidget> ContinueButton = MakeButton(LOCTEXT("Continue", "WEITERSPIELEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuContinue(); return FReply::Handled(); }), true);
		AddFocus(EDHMenuPage::Main, LastFocusable);
		MainButtons->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[ContinueButton];
		MainButtons->AddSlot().AutoHeight().Padding(16, 3, 0, 6)
		[
			SNew(STextBlock).Text(RunInfo).Font(Font(12, false)).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
		];
		// starting over replaces the saved run: the first tap asks
		MainButtons->AddSlot().AutoHeight().Padding(0, 6)[MakeButton(
			TAttribute<FText>::CreateLambda([this]() { return bConfirmNew ? LOCTEXT("NewSure", "SICHER? LAUF GEHT VERLOREN") : LOCTEXT("New", "NEUES SPIEL"); }),
			FOnClicked::CreateLambda([this]()
			{
				Click();
				if (!bConfirmNew)
				{
					bConfirmNew = true;
				}
				else
				{
					StartNew(EKitThen::Solo);
				}
				return FReply::Handled();
			}))];
	}
	else
	{
		TSharedRef<SWidget> SoloButton = MakeButton(LOCTEXT("Solo", "SOLO SPIELEN"), FOnClicked::CreateLambda([this]() { Click(); StartNew(EKitThen::Solo); return FReply::Handled(); }), true);
		AddFocus(EDHMenuPage::Main, LastFocusable);
		MainButtons->AddSlot().AutoHeight().Padding(0, 6)[SoloButton];
	}
	// Last Stand: waves of infected in a walled arena (it leaves a saved run alone), alone or as a LAN host
	// (friends come in with BEITRETEN); the map page comes first
	// the campaign: two stories of four chapters from one safe room to the next (alone or hosted, on its page)
	MainButtons->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[MakeButton(LOCTEXT("Campaign", "KAMPAGNE  (2 Geschichten, je 4 Kapitel)"),
		FOnClicked::CreateLambda([this]() { Click(); ShowPage(EDHMenuPage::Campaign); return FReply::Handled(); }))];
	AddFocus(EDHMenuPage::Main, LastFocusable);
	MainButtons->AddSlot().AutoHeight().Padding(0, 6)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[MakeButton(LOCTEXT("Waves", "WELLEN SOLO"),
			FOnClicked::CreateLambda([this]() { Click(); bMapsHost = false; ShowPage(EDHMenuPage::Maps); return FReply::Handled(); }))]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6, 0, 0, 0)[MakeButton(LOCTEXT("WavesHost", "WELLEN HOSTEN"),
			FOnClicked::CreateLambda([this]() { Click(); bMapsHost = true; ShowPage(EDHMenuPage::Maps); return FReply::Handled(); }))]
	];
	// difficulty of a new run (tap to change): the city behind the menu takes it right away
	MainButtons->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[MakeButton(
		TAttribute<FText>::CreateLambda([]() { return FText::Format(LOCTEXT("Diff", "SCHWIERIGKEIT: {0}"), DHMenuText::Difficulty(FDHUserSettings::Get().Difficulty)); }),
		FOnClicked::CreateLambda([this]()
		{
			Click();
			FDHUserSettings& Settings = FDHUserSettings::Get();
			Settings.Difficulty = (Settings.Difficulty + 1) % 4;
			Settings.Save();
			if (Owner.IsValid())
			{
				Owner->MenuSetDifficulty(Settings.Difficulty);
			}
			return FReply::Handled();
		}))];
	MainButtons->AddSlot().AutoHeight().Padding(16, 3, 0, 6)
	[
		SNew(STextBlock)
		.Text_Lambda([]() { return DHMenuText::DifficultyInfo(FDHUserSettings::Get().Difficulty); })
		.Font(Font(12, false))
		.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
	];
	// two buttons a row: with a saved run the menu still fits a phone in landscape
	auto Pair = [](TSharedRef<SWidget> Left, TSharedRef<SWidget> Right) -> TSharedRef<SWidget>
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0, 0, 6, 0)[Left]
			+ SHorizontalBox::Slot().FillWidth(1.f).Padding(6, 0, 0, 0)[Right];
	};
	TSharedRef<SWidget> HostButton = MakeButton(LOCTEXT("Host", "HOSTEN (LAN)"), FOnClicked::CreateLambda([this]() { Click(); StartNew(EKitThen::Host); return FReply::Handled(); }));
	TSharedRef<SWidget> JoinButton = MakeButton(LOCTEXT("Join", "BEITRETEN"), FOnClicked::CreateLambda([this]() { Click(); ShowPage(EDHMenuPage::Join); return FReply::Handled(); }));
	MainButtons->AddSlot().AutoHeight().Padding(0, 6)[Pair(HostButton, JoinButton)];
	TSharedRef<SWidget> SettingsButton = MakeButton(LOCTEXT("Settings", "EINSTELLUNGEN"), FOnClicked::CreateLambda([this]() { Click(); SettingsReturn = EDHMenuPage::Main; ShowPage(EDHMenuPage::Settings); return FReply::Handled(); }));
	TSharedRef<SWidget> StatsButton = MakeButton(LOCTEXT("Stats", "STATISTIK"), FOnClicked::CreateLambda([this]() { Click(); StatsReturn = EDHMenuPage::Main; ShowPage(EDHMenuPage::Stats); return FReply::Handled(); }));
	MainButtons->AddSlot().AutoHeight().Padding(0, 6)[Pair(SettingsButton, StatsButton)];
	// the daily run: today's city, Normal, the first kit (it replaces a saved run: the first tap asks)
	TSharedRef<SWidget> DailyButton = MakeButton(
		TAttribute<FText>::CreateLambda([this]() { return bConfirmDaily ? LOCTEXT("DailySure", "SICHER?") : LOCTEXT("Daily", "TAGESLAUF"); }),
		FOnClicked::CreateLambda([this]()
		{
			Click();
			if (bHasRun && !bConfirmDaily)
			{
				bConfirmDaily = true;
			}
			else if (Owner.IsValid())
			{
				Owner->MenuDaily();
			}
			return FReply::Handled();
		}));
	TSharedRef<SWidget> QuitButton = MakeButton(LOCTEXT("Quit", "BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }));
	MainButtons->AddSlot().AutoHeight().Padding(0, 6)[Pair(DailyButton, QuitButton)];
	MainButtons->AddSlot().AutoHeight().Padding(0, 14, 0, 0)
		[
			SNew(STextBlock)
			.Visibility_Lambda([]() { const FDHUserSettings& S = FDHUserSettings::Get(); return S.BestNight > 0 || S.BestWave > 0 || (S.DailyDate == ADHGameState::TodayDate() && S.DailyBestNight > 0) ? EVisibility::Visible : EVisibility::Collapsed; })
			.Text_Lambda([]()
			{
				const FDHUserSettings& S = FDHUserSettings::Get();
				FText Line = FText::Format(LOCTEXT("Best", "Rekord: Nacht {0}  -  {1} Punkte"), S.BestNight, S.BestScore);
				if (S.DailyDate == ADHGameState::TodayDate() && S.DailyBestNight > 0)
				{
					Line = FText::Format(LOCTEXT("BestDaily", "{0}      Heute: Nacht {1}"), Line, S.DailyBestNight);
				}
				if (S.BestWave > 0)
				{
					Line = S.BestNight > 0 ? FText::Format(LOCTEXT("BestWave", "{0}      Welle {1}"), Line, S.BestWave) : FText::Format(LOCTEXT("BestWaveOnly", "Rekord: Welle {0}"), S.BestWave);
				}
				return Line;
			})
			.Font(Font(13, true))
			.ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
		];

	// in a daily run the pause menu says so (the menu is built once per world, the day is set by then)
	const ADHGameState* MenuGS = Owner.IsValid() ? Owner->GetWorld()->GetGameState<ADHGameState>() : nullptr;
	const FText PauseSub = MenuGS && MenuGS->DailyDate > 0
		? FText::Format(LOCTEXT("PauseDaily", "Tageslauf vom {0}"), FText::FromString(ADHGameState::DateText(MenuGS->DailyDate)))
		: FText::GetEmpty();
	TSharedRef<SWidget> ResumeButton = MakeButton(LOCTEXT("Resume", "WEITERSPIELEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->CloseMenu(); return FReply::Handled(); }), true);
	AddFocus(EDHMenuPage::Pause, LastFocusable);
	TSharedRef<SVerticalBox> PauseButtons = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[ResumeButton]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Settings2", "EINSTELLUNGEN"), FOnClicked::CreateLambda([this]() { Click(); SettingsReturn = EDHMenuPage::Pause; ShowPage(EDHMenuPage::Settings); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Stats2", "STATISTIK & ERFOLGE"), FOnClicked::CreateLambda([this]() { Click(); StatsReturn = EDHMenuPage::Pause; ShowPage(EDHMenuPage::Stats); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("ToMain", "HAUPTMENUE"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuMainMenu(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit2", "SPIEL BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))];

	// ---- settings: controls, touch, graphics, HUD (scrolls on small screens) ----
	TArray<FText> Levels = { LOCTEXT("Low", "Niedrig"), LOCTEXT("Mid", "Mittel"), LOCTEXT("High", "Hoch"), LOCTEXT("Epic", "Episch") };
	auto Level = [](int32 Value) { return FMath::Clamp(Value, 0, 3); };
	TSharedRef<SVerticalBox> SettingsList = SNew(SVerticalBox);
	auto Row = [&SettingsList](TSharedRef<SWidget> Widget, float Top = 8.f) { SettingsList->AddSlot().AutoHeight().Padding(0, Top, 0, 0)[Widget]; };

	Row(MakeHeader(LOCTEXT("HdrControls", "STEUERUNG & TON")), 0.f);
	if (!FDHUserSettings::IsMobile())
	{
		Row(MakeSlider(LOCTEXT("Sens", "Maus-Empfindlichkeit"),
			[]() { return (FDHUserSettings::Get().Sensitivity - 0.1f) / 3.9f; },
			[](float V) { FDHUserSettings::Get().Sensitivity = 0.1f + V * 3.9f; },
			[]() { return FText::AsNumber(FMath::RoundToFloat(FDHUserSettings::Get().Sensitivity * 100.f) / 100.f); }));
		AddFocus(EDHMenuPage::Settings, LastFocusable);
	}
	Row(MakeSlider(LOCTEXT("Fov", "Sichtfeld (FOV)"),
		[]() { return (FDHUserSettings::Get().Fov - 70.f) / 40.f; },
		[](float V) { FDHUserSettings::Get().Fov = FMath::RoundToFloat(70.f + V * 40.f); },
		[]() { return FText::AsNumber(FMath::RoundToInt(FDHUserSettings::Get().Fov)); }));
	AddFocus(EDHMenuPage::Settings, LastFocusable);
	Row(MakeSlider(LOCTEXT("Vol", "Lautstaerke"),
		[]() { return FDHUserSettings::Get().Volume; },
		[](float V) { FDHUserSettings::Get().Volume = V; FDHUserSettings::Get().ApplyEngine(); },
		[]() { return FText::AsPercent(FDHUserSettings::Get().Volume); }));
	Row(MakeSlider(LOCTEXT("MusicVol", "Musik"),
		[]() { return FDHUserSettings::Get().MusicVolume; },
		[this](float V) { FDHUserSettings::Get().MusicVolume = V; if (Owner.IsValid()) { Owner->UpdateMenuMusic(); } },
		[]() { return FText::AsPercent(FDHUserSettings::Get().MusicVolume); }));
	Row(MakeCheck(LOCTEXT("Invert", "Y-Achse invertieren"),
		[]() { return FDHUserSettings::Get().bInvertY; },
		[](bool b) { FDHUserSettings::Get().bInvertY = b; }));

	Row(MakeHeader(LOCTEXT("HdrPad", "CONTROLLER")), 16.f);
	Row(MakeSlider(LOCTEXT("PadSens", "Controller-Empfindlichkeit"),
		[]() { return (FDHUserSettings::Get().GamepadSensitivity - 0.3f) / 2.7f; },
		[](float V) { FDHUserSettings::Get().GamepadSensitivity = FMath::RoundToFloat((0.3f + V * 2.7f) * 20.f) / 20.f; },
		[]() { return FText::AsNumber(FDHUserSettings::Get().GamepadSensitivity); }));
	Row(MakeCheck(LOCTEXT("AimAssist", "Zielhilfe (Controller und Touch)"),
		[]() { return FDHUserSettings::Get().bAimAssist; },
		[](bool b) { FDHUserSettings::Get().bAimAssist = b; }));

	if (FDHUserSettings::IsTouchDevice())
	{
		Row(MakeHeader(LOCTEXT("HdrTouch", "TOUCH")), 16.f);
		Row(MakeCheck(LOCTEXT("AutoFire", "Auto-Feuer auf Infizierte im Fadenkreuz"),
			[]() { return FDHUserSettings::Get().bAutoFire; },
			[](bool b) { FDHUserSettings::Get().bAutoFire = b; }));
		Row(MakeSlider(LOCTEXT("TouchSens", "Touch-Empfindlichkeit"),
			[]() { return (FDHUserSettings::Get().TouchSensitivity - 0.2f) / 2.8f; },
			[](float V) { FDHUserSettings::Get().TouchSensitivity = 0.2f + V * 2.8f; },
			[]() { return FText::AsNumber(FMath::RoundToFloat(FDHUserSettings::Get().TouchSensitivity * 100.f) / 100.f); }));
		Row(MakeSlider(LOCTEXT("BtnSize", "Button-Groesse"),
			[]() { return (FDHUserSettings::Get().ButtonScale - 0.7f) / 0.8f; },
			[](float V) { FDHUserSettings::Get().ButtonScale = FMath::RoundToFloat((0.7f + V * 0.8f) * 20.f) / 20.f; },
			[]() { return FText::AsPercent(FDHUserSettings::Get().ButtonScale); }));
		Row(MakeSlider(LOCTEXT("BtnAlpha", "Button-Deckkraft"),
			[]() { return (FDHUserSettings::Get().ButtonOpacity - 0.15f) / 0.85f; },
			[](float V) { FDHUserSettings::Get().ButtonOpacity = 0.15f + V * 0.85f; },
			[]() { return FText::AsPercent(FDHUserSettings::Get().ButtonOpacity); }));
		Row(MakeCheck(LOCTEXT("AutoSprint", "Automatisch sprinten (Stick ganz nach vorne)"),
			[]() { return FDHUserSettings::Get().bAutoSprint; },
			[](bool b) { FDHUserSettings::Get().bAutoSprint = b; }));
		Row(MakeCheck(LOCTEXT("Vibration", "Vibration (Treffer, Explosionen, schwere Waffen)"),
			[]() { return FDHUserSettings::Get().bVibration; },
			[](bool b) { FDHUserSettings::Get().bVibration = b; }));
		// the menu steps aside: every button on the game screen, dragged into place
		Row(MakeButton(LOCTEXT("TouchLayout", "BUTTONS ANORDNEN"), FOnClicked::CreateLambda([this]()
		{
			Click();
			if (Owner.IsValid())
			{
				Owner->BeginTouchLayoutEdit();
			}
			return FReply::Handled();
		})), 12.f);
	}

	Row(MakeHeader(LOCTEXT("HdrGfx", "GRAFIK")), 16.f);
	Row(MakeChoice(LOCTEXT("Preset", "Qualitaet"), Levels,
		[]()
		{
			const Scalability::FQualityLevels L = Scalability::GetQualityLevels();
			const int32 V = FMath::Min(L.ViewDistanceQuality, 3);
			const bool bSame = FMath::Min(L.ShadowQuality, 3) == V && FMath::Min(L.EffectsQuality, 3) == V && FMath::Min(L.PostProcessQuality, 3) == V
				&& FMath::Min(L.TextureQuality, 3) == V && FMath::Min(L.AntiAliasingQuality, 3) == V;
			return bSame ? V : -1;
		},
		[](int32 V)
		{
			FDHUserSettings& U = FDHUserSettings::Get();
			U.GfxView = U.GfxShadow = U.GfxEffects = U.GfxPost = U.GfxTexture = U.GfxAA = V;
			U.ApplyGraphics();
		}));
	Row(MakeSlider(LOCTEXT("RenderScale", "Aufloesung (3D)"),
		[]() { const float R = FDHUserSettings::Get().RenderScale; return R > 0.f ? (R - 50.f) / 50.f : 1.f; },
		[](float V) { FDHUserSettings::Get().RenderScale = FMath::RoundToFloat(50.f + V * 50.f); FDHUserSettings::Get().ApplyGraphics(); },
		[]() { const float R = FDHUserSettings::Get().RenderScale; return R > 0.f ? FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(R))) : LOCTEXT("Auto", "Auto"); }));
	Row(MakeChoice(LOCTEXT("View", "Sichtweite"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().ViewDistanceQuality); }, [](int32 V) { FDHUserSettings::Get().GfxView = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("Shadows", "Schatten"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().ShadowQuality); }, [](int32 V) { FDHUserSettings::Get().GfxShadow = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("Effects", "Effekte"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().EffectsQuality); }, [](int32 V) { FDHUserSettings::Get().GfxEffects = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("Post", "Nachbearbeitung"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().PostProcessQuality); }, [](int32 V) { FDHUserSettings::Get().GfxPost = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("Textures", "Texturen"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().TextureQuality); }, [](int32 V) { FDHUserSettings::Get().GfxTexture = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("AA", "Kantenglaettung"), Levels, [Level]() { return Level(Scalability::GetQualityLevels().AntiAliasingQuality); }, [](int32 V) { FDHUserSettings::Get().GfxAA = V; FDHUserSettings::Get().ApplyGraphics(); }));
	Row(MakeChoice(LOCTEXT("Fps", "Bildrate (FPS-Limit)"),
		{ FText::FromString(TEXT("30")), FText::FromString(TEXT("45")), FText::FromString(TEXT("60")), FText::FromString(TEXT("90")), FText::FromString(TEXT("120")), LOCTEXT("Unlimited", "Unbegrenzt") },
		[]()
		{
			const int32 Limit = FDHUserSettings::Get().FpsLimit < 0 ? 0 : FDHUserSettings::Get().FpsLimit;
			for (int32 i = 0; i < UE_ARRAY_COUNT(FpsChoices); ++i) if (FpsChoices[i] == Limit) return i;
			return -1;
		},
		[](int32 I) { FDHUserSettings::Get().FpsLimit = FpsChoices[FMath::Clamp(I, 0, (int32)UE_ARRAY_COUNT(FpsChoices) - 1)]; FDHUserSettings::Get().ApplyGraphics(); }));
	if (!FDHUserSettings::IsMobile())
	{
		Row(MakeCheck(LOCTEXT("VSync", "VSync"),
			[]() { return FDHUserSettings::Get().bVSync; },
			[](bool b) { FDHUserSettings::Get().bVSync = b; FDHUserSettings::Get().ApplyGraphics(); }));
		Row(MakeCheck(LOCTEXT("Full", "Vollbild"),
			[]() { return FDHUserSettings::Get().bFullscreen; },
			[](bool b) { FDHUserSettings::Get().bFullscreen = b; FDHUserSettings::Get().ApplyEngine(true); }));
	}

	Row(MakeHeader(LOCTEXT("HdrHud", "ANZEIGE")), 16.f);
	Row(MakeSlider(LOCTEXT("HudScale", "HUD-Groesse"),
		[]() { return (FDHUserSettings::Get().HudScale - 0.7f) / 1.1f; },
		[](float V) { FDHUserSettings::Get().HudScale = FMath::RoundToFloat((0.7f + V * 1.1f) * 20.f) / 20.f; },
		[]() { return FText::AsPercent(FDHUserSettings::Get().HudScale); }));
	Row(MakeCheck(LOCTEXT("ShowFps", "FPS anzeigen"),
		[]() { return FDHUserSettings::Get().bShowFps; },
		[](bool b) { FDHUserSettings::Get().bShowFps = b; }));
	Row(MakeCheck(LOCTEXT("DamageNumbers", "Schadenszahlen (gelb = Kopf, rot = Kill)"),
		[]() { return FDHUserSettings::Get().bDamageNumbers; },
		[](bool b) { FDHUserSettings::Get().bDamageNumbers = b; }));
	// switching tips back on shows all of them again
	Row(MakeCheck(LOCTEXT("Tips", "Tipps anzeigen"),
		[]() { return FDHUserSettings::Get().bTips; },
		[](bool b) { FDHUserSettings::Get().bTips = b; if (b) { FDHUserSettings::Get().TipsSeen = 0; } }));

	TSharedRef<SWidget> SettingsBack = MakeButton(LOCTEXT("Back", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }), true);
	AddFocus(EDHMenuPage::Settings, LastFocusable);
	TSharedRef<SVerticalBox> SettingsBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(RowHeight(600.f, 400.f))
			[
				SAssignNew(SettingsScroll, SScrollBox)
				.ScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll)
				+ SScrollBox::Slot().Padding(0, 0, 14, 0)[SettingsList]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)[SettingsBack];

	// Last Stand's arenas: the one played last gets the focus first
	TSharedRef<SVerticalBox> MapBox = SNew(SVerticalBox);
	for (uint8 Map = 0; Map < DHArenaMap::Count; ++Map)
	{
		TSharedRef<SWidget> MapButton = MakeButton(FText::FromString(DHArenaMap::Name(Map)),
			FOnClicked::CreateLambda([this, Map]() { Click(); StartWaves(Map); return FReply::Handled(); }), Map == S.LastArena);
		AddPreferredFocus(EDHMenuPage::Maps, LastFocusable, [Map]() { return FDHUserSettings::Get().LastArena == Map; });
		MapBox->AddSlot().AutoHeight().Padding(0, Map == 0 ? 0 : 6, 0, 0)[MapButton];
		MapBox->AddSlot().AutoHeight().Padding(16, 3, 0, 0)
		[
			SNew(STextBlock).Text(FText::FromString(DHArenaMap::Info(Map))).Font(Font(12, false)).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
		];
	}
	TSharedRef<SWidget> MapsBack = MakeButton(LOCTEXT("MapsBack", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }));
	AddFocus(EDHMenuPage::Maps, LastFocusable);
	MapBox->AddSlot().AutoHeight().Padding(0, 16, 0, 0)[MapsBack];

	// the campaigns: from the start, or from any chapter; alone or hosted for friends
	TSharedRef<SVerticalBox> CampaignBox = SNew(SVerticalBox);
	CampaignBox->AddSlot().AutoHeight()[MakeButton(
		TAttribute<FText>::CreateLambda([this]() { return bCampaignHost ? LOCTEXT("CampHost", "SPIELART: HOSTEN (LAN, bis 4)") : LOCTEXT("CampSolo", "SPIELART: SOLO"); }),
		FOnClicked::CreateLambda([this]() { Click(); bCampaignHost = !bCampaignHost; return FReply::Handled(); }))];
	AddFocus(EDHMenuPage::Campaign, LastFocusable);
	for (uint8 Camp = 0; Camp < DHCampaign::Count; ++Camp)
	{
		CampaignBox->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[MakeButton(
			TAttribute<FText>::CreateLambda([Camp]() { return FText::FromString(DHCampaign::Name(Camp) + ((FDHUserSettings::Get().CampaignDone & (1 << Camp)) ? TEXT("   (GESCHAFFT)") : TEXT(""))); }),
			FOnClicked::CreateLambda([this, Camp]() { Click(); StartCampaign(Camp, 0); return FReply::Handled(); }), Camp == 0)];
		AddFocus(EDHMenuPage::Campaign, LastFocusable);
		CampaignBox->AddSlot().AutoHeight().Padding(16, 3, 0, 4)
		[
			SNew(STextBlock).Text(FText::FromString(DHCampaign::Tagline(Camp))).Font(Font(12, false)).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f)).AutoWrapText(true)
		];
		// the chapters, two to a row (any of them can be started on its own)
		for (uint8 First = 0; First < DHCampaign::Chapters; First += 2)
		{
			TSharedRef<SHorizontalBox> Chapters = SNew(SHorizontalBox);
			for (uint8 Chap = First; Chap < FMath::Min<uint8>(First + 2, DHCampaign::Chapters); ++Chap)
			{
				FString Short = DHCampaign::GetChapter(Camp, Chap).Title;
				Short.RemoveFromStart(TEXT("DIE "));
				Short.RemoveFromStart(TEXT("DER "));
				Short.RemoveFromStart(TEXT("DAS "));
				Chapters->AddSlot().FillWidth(1.f).Padding(Chap == First ? 0 : 3, 0, Chap == First ? 3 : 0, 0)
				[
					MakeButton(FText::FromString(FString::Printf(TEXT("%d  %s"), Chap + 1, *Short)),
						FOnClicked::CreateLambda([this, Camp, Chap]() { Click(); StartCampaign(Camp, Chap); return FReply::Handled(); }))
				];
				AddFocus(EDHMenuPage::Campaign, LastFocusable);
			}
			CampaignBox->AddSlot().AutoHeight().Padding(0, First == 0 ? 0 : 6, 0, 0)[Chapters];
		}
	}
	TSharedRef<SWidget> CampaignBack = MakeButton(LOCTEXT("CampBack", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }));
	AddFocus(EDHMenuPage::Campaign, LastFocusable);
	CampaignBox->AddSlot().AutoHeight().Padding(0, 16, 0, 0)[CampaignBack];

	TSharedRef<SWidget> ConnectButton = MakeButton(LOCTEXT("Connect", "VERBINDEN"), FOnClicked::CreateLambda([this]()
	{
		Click();
		if (Owner.IsValid() && AddressBox.IsValid())
		{
			Owner->MenuJoin(AddressBox->GetText().ToString());
		}
		return FReply::Handled();
	}), true);
	AddFocus(EDHMenuPage::Join, LastFocusable);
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
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 10)[ConnectButton]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Back2", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }))];

	// ---- level up: three perks to pick from ----
	TSharedRef<SWidget> Perk0 = MakePerkButton(0);
	AddFocus(EDHMenuPage::Perks, LastFocusable);
	TSharedRef<SWidget> Perk1 = MakePerkButton(1);
	AddFocus(EDHMenuPage::Perks, LastFocusable);
	TSharedRef<SWidget> Perk2 = MakePerkButton(2);
	AddFocus(EDHMenuPage::Perks, LastFocusable);
	TSharedRef<SWidget> PerkLater = MakeButton(LOCTEXT("PerkLater", "SPAETER"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }));
	AddFocus(EDHMenuPage::Perks, LastFocusable);
	TSharedRef<SVerticalBox> PerkBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[Perk0]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[Perk1]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 5)[Perk2]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			SNew(STextBlock)
			.Text_Lambda([this]()
			{
				const ADHPlayerState* PS = GetPS();
				const int32 Points = PS ? PS->PerkPoints : 0;
				if (DHInput::IsUsingGamepad())
				{
					return Points > 1 ? FText::Format(LOCTEXT("PerkMorePad", "Noch {0} Perks zu waehlen  |  A waehlen  |  B spaeter"), Points)
					                  : LOCTEXT("PerkPad", "A waehlen  |  B spaeter");
				}
				if (FDHUserSettings::IsTouchDevice())
				{
					return Points > 1 ? FText::Format(LOCTEXT("PerkMoreTouch", "Noch {0} Perks zu waehlen"), Points) : FText::GetEmpty();
				}
				return Points > 1 ? FText::Format(LOCTEXT("PerkMore", "Noch {0} Perks zu waehlen  |  1/2/3 waehlen  |  Esc spaeter"), Points)
				                  : LOCTEXT("PerkKeys", "1/2/3 waehlen  |  Esc spaeter");
			})
			.Font(Font(12))
			.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[PerkLater];

	// ---- trader ----
	TSharedRef<SScrollBox> ShopList = SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll);
	for (int32 i = 0; i < DHData::NumShopItems(); ++i)
	{
		ShopList->AddSlot().Padding(0, 3, 8, 3)[MakeShopRow(i)];
		AddPreferredFocus(EDHMenuPage::Shop, LastFocusable, [this, i]() { return Owner.IsValid() && Owner->ShopBlockReason(i).IsEmpty(); });
	}
	TSharedRef<SWidget> ShopClose = MakeButton(LOCTEXT("ShopClose", "SCHLIESSEN"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }));
	AddFocus(EDHMenuPage::Shop, LastFocusable);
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
			SNew(SBox).MaxDesiredHeight(RowHeight(560.f, 370.f))[ShopList] // phones: the close button stays on screen
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[ShopClose];

	// ---- game over (solo) ----
	TSharedRef<SWidget> AgainButton = MakeButton(
		TAttribute<FText>::CreateLambda([this]()
		{
			if (Owner.IsValid() && Owner->bFinishedWaves && Owner->GetNetMode() != NM_Standalone)
			{
				// Last Stand together: the host starts the next stand for everyone
				return Owner->IsWaitingForHost() ? LOCTEXT("AgainWait", "WARTE AUF DEN HOST ...") : LOCTEXT("AgainAll", "NOCHMAL MIT ALLEN");
			}
			return Owner.IsValid() && Owner->FinishedDaily > 0 ? LOCTEXT("AgainDaily", "TAGESLAUF NOCHMAL") : LOCTEXT("Again", "NOCHMAL SPIELEN");
		}),
		FOnClicked::CreateLambda([this]() { Click(); PlayAgain(); return FReply::Handled(); }), true);
	AddFocus(EDHMenuPage::GameOver, LastFocusable);
	TSharedRef<SVerticalBox> OverBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverCause(); }).Font(Font(18, true)).ColorAndOpacity(FLinearColor(1.f, 0.35f, 0.25f))
			.Visibility_Lambda([this]() { return GameOverCause().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverStats(); }).Font(Font(16)).ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 18)
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverRecord(); }).Font(Font(18, true)).ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.3f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Text_Lambda([this]() { return GameOverKits(); }).Font(Font(14, true)).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.55f, 0.9f, 1.f))
			.Visibility_Lambda([this]() { return GameOverKits().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[AgainButton]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("ToMain3", "HAUPTMENUE"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuMainMenu(); return FReply::Handled(); }))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6)[MakeButton(LOCTEXT("Quit3", "BEENDEN"), FOnClicked::CreateLambda([this]() { Click(); if (Owner.IsValid()) Owner->MenuQuit(); return FReply::Handled(); }))];

	// ---- lifetime stats and achievements ----
	TSharedRef<SVerticalBox> StatsList = SNew(SVerticalBox);
	const FLinearColor Gold(1.f, 0.8f, 0.3f);
	auto StatLine = [&StatsList](const FText& Label, TFunction<FText()> Value)
	{
		StatsList->AddSlot().AutoHeight().Padding(0, 5, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text_Lambda(MoveTemp(Value)).Font(Font(14, true)).ColorAndOpacity(Accent)]
		];
	};
	auto CountOf = [](DHStat::Type Stat) -> TFunction<FText()> { return [Stat]() { return FText::AsNumber(FDHStats::Get().Value(Stat)); }; };
	StatsList->AddSlot().AutoHeight()[MakeHeader(LOCTEXT("HdrStats", "STATISTIK"))];
	StatLine(LOCTEXT("StKills", "Infizierte getoetet"), CountOf(DHStat::Kills));
	StatLine(LOCTEXT("StHead", "Kopfschuesse"), []()
	{
		const FDHStats& St = FDHStats::Get();
		const int64 Kills = St.Value(DHStat::Kills);
		return FText::Format(LOCTEXT("StHeadV", "{0}  ({1})"), FText::AsNumber(St.Value(DHStat::Headshots)), FText::AsPercent(Kills > 0 ? (double)St.Value(DHStat::Headshots) / Kills : 0.0));
	});
	StatLine(LOCTEXT("StMelee", "Kills im Nahkampf"), CountOf(DHStat::MeleeKills));
	StatLine(LOCTEXT("StBlast", "Kills mit Explosionen"), CountOf(DHStat::BlastKills));
	StatLine(LOCTEXT("StBoss", "Bosse besiegt"), CountOf(DHStat::BossKills));
	StatLine(LOCTEXT("StNights", "Ueberlebte Naechte"), CountOf(DHStat::Nights));
	StatLine(LOCTEXT("StBestRun", "Laengster Lauf"), []() { return FText::Format(LOCTEXT("StBestRunV", "{0} Naechte"), FText::AsNumber(FDHStats::Get().Value(DHStat::BestNights))); });
	StatLine(LOCTEXT("StNightKills", "Meiste Kills in einer Nacht"), CountOf(DHStat::BestNightKills));
	StatLine(LOCTEXT("StRecord", "Rekord"), []() { return FText::Format(LOCTEXT("StRecordV", "Nacht {0}  -  {1} Punkte"), FDHUserSettings::Get().BestNight, FText::AsNumber(FDHUserSettings::Get().BestScore)); });
	StatLine(LOCTEXT("StDeaths", "Tode"), CountOf(DHStat::Deaths));
	StatLine(LOCTEXT("StLoot", "Kisten durchsucht"), CountOf(DHStat::Looted));
	StatLine(LOCTEXT("StBuilt", "Gebaute Teile"), CountOf(DHStat::Built));
	StatLine(LOCTEXT("StCraft", "Hergestellt"), CountOf(DHStat::Crafted));
	StatLine(LOCTEXT("StTime", "Spielzeit"), []()
	{
		const int64 Secs = FDHStats::Get().Value(DHStat::PlaySeconds);
		return FText::Format(LOCTEXT("StTimeV", "{0} h {1} min"), FText::AsNumber(Secs / 3600), FText::AsNumber((Secs / 60) % 60));
	});
	// the last finished solo runs, newest first
	StatsList->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[MakeHeader(LOCTEXT("HdrRuns", "LETZTE LAEUFE"))];
	const TArray<FDHRunRecord>& Runs = FDHStats::Get().Runs;
	if (Runs.Num() == 0)
	{
		StatsList->AddSlot().AutoHeight().Padding(0, 5, 0, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("NoRuns", "Noch kein Solo-Lauf zu Ende gespielt.")).Font(Font(12)).ColorAndOpacity(FLinearColor(0.62f, 0.62f, 0.62f))
		];
	}
	for (const FDHRunRecord& Run : Runs)
	{
		const FDateTime Local = Run.When + (FDateTime::Now() - FDateTime::UtcNow());
		StatsList->AddSlot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("RunLine", "Nacht {0}  -  {1} Punkte"), Run.Night, FText::AsNumber(Run.Score)))
					.Font(Font(14, true))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(STextBlock)
					.Text(FText::FromString(FString::Printf(TEXT("%02d.%02d.%04d"), Local.GetDay(), Local.GetMonth(), Local.GetYear())))
					.Font(Font(12))
					.ColorAndOpacity(FLinearColor(0.62f, 0.62f, 0.62f))
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)
				[
					SNew(STextBlock)
					.Text(FText::Format(LOCTEXT("RunInfo", "{0} Kills  -  {1}  -  {2}"), FText::AsNumber(Run.Kills),
						Run.DailyDate > 0 ? LOCTEXT("RunDaily", "Tageslauf") : FText::FromString(FDHStats::GetKit(Run.Kit).Name), DHMenuText::Difficulty(Run.Difficulty)))
					.Font(Font(12))
					.ColorAndOpacity(FLinearColor(0.62f, 0.62f, 0.62f))
				]
				// what ended it
				+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)
				[
					SNew(STextBlock)
					.Text(DHMenuText::DeathCause(Run.Cause, Run.CauseName, true))
					.Font(Font(12))
					.ColorAndOpacity(FLinearColor(0.95f, 0.45f, 0.35f))
				]
			]
		];
	}
	StatsList->AddSlot().AutoHeight().Padding(0, 18, 0, 0)
	[
		SNew(STextBlock)
		.Text_Lambda([]() { return FText::Format(LOCTEXT("HdrAch", "ERFOLGE   {0} / {1}"), FDHStats::Get().NumUnlocked(), FDHStats::NumAchievements()); })
		.Font(Font(13, true))
		.ColorAndOpacity(Accent)
	];
	for (int32 i = 0; i < FDHStats::NumAchievements(); ++i)
	{
		const FDHAchievementDef& Def = FDHStats::GetAchievement(i);
		StatsList->AddSlot().AutoHeight().Padding(0, 9, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(FText::FromString(Def.Name))
					.Font(Font(14, true))
					.ColorAndOpacity_Lambda([i, Gold]() -> FSlateColor { return FDHStats::Get().IsUnlocked(i) ? Gold : FLinearColor(0.8f, 0.8f, 0.8f); })
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Text(FText::FromString(Def.Info)).Font(Font(12)).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.62f, 0.62f, 0.62f))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
			[
				SNew(STextBlock)
				.Text_Lambda([i]()
				{
					const FDHStats& St = FDHStats::Get();
					const FDHAchievementDef& A = FDHStats::GetAchievement(i);
					if (St.IsUnlocked(i))
					{
						return LOCTEXT("AchDone", "GESCHAFFT");
					}
					const int64 Have = FMath::Min(St.Value(A.Stat), A.Goal);
					return A.Stat == DHStat::PlaySeconds
						? FText::Format(LOCTEXT("AchHours", "{0} / {1} h"), FText::AsNumber(Have / 3600), FText::AsNumber(A.Goal / 3600))
						: FText::Format(LOCTEXT("AchCount", "{0} / {1}"), FText::AsNumber(Have), FText::AsNumber(A.Goal));
				})
				.Font(Font(13, true))
				.ColorAndOpacity_Lambda([i, Gold]() -> FSlateColor { return FDHStats::Get().IsUnlocked(i) ? Gold : FLinearColor(0.55f, 0.55f, 0.55f); })
			]
		];
	}
	TSharedRef<SWidget> StatsBack = MakeButton(LOCTEXT("Back3", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }), true);
	AddFocus(EDHMenuPage::Stats, LastFocusable);
	TSharedRef<SVerticalBox> StatsBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(RowHeight(560.f, 380.f))
			[
				SAssignNew(StatsScroll, SScrollBox)
				+ SScrollBox::Slot().Padding(0, 0, 14, 0)[StatsList]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)[StatsBack];

	// ---- starting kit (before a new run, once a second one is unlocked) ----
	TSharedRef<SVerticalBox> KitList = SNew(SVerticalBox);
	for (int32 i = 0; i < DHKit::Count; ++i)
	{
		KitList->AddSlot().AutoHeight().Padding(0, i == 0 ? 0 : 8, 0, 0)[MakeKitRow(i)];
	}
	TSharedRef<SWidget> KitBack = MakeButton(LOCTEXT("Back4", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }));
	AddFocus(EDHMenuPage::Kit, LastFocusable);
	TSharedRef<SVerticalBox> KitBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(RowHeight(560.f, 360.f))
			[
				SNew(SScrollBox).ScrollWhenFocusChanges(EScrollWhenFocusChanges::AnimatedScroll)
				+ SScrollBox::Slot().Padding(0, 0, 14, 0)[KitList]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[KitBack];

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
				if (IsOverGameOver()) return FLinearColor(0.12f, 0.f, 0.f, 0.7f);
				if (CurrentPage == EDHMenuPage::Perks || CurrentPage == EDHMenuPage::Shop) return FLinearColor(0.f, 0.f, 0.f, 0.45f);
				const bool bOverPause = CurrentPage == EDHMenuPage::Pause
					|| (SettingsReturn == EDHMenuPage::Pause && CurrentPage == EDHMenuPage::Settings)
					|| (StatsReturn == EDHMenuPage::Pause && CurrentPage == EDHMenuPage::Stats);
				return bOverPause ? FLinearColor(0.f, 0.f, 0.f, 0.55f) : FLinearColor(0.f, 0.f, 0.f, 0.35f);
			})
		]
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SAssignNew(Switcher, SWidgetSwitcher)
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("Title", "DEAD HOUR"), Tagline, MainButtons, 540.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("Paused", "PAUSE"), PauseSub, PauseButtons)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("SettingsT", "EINSTELLUNGEN"), FText::GetEmpty(), SettingsBox, 600.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("JoinT", "BEITRETEN"), LOCTEXT("JoinSub", "Spiel im LAN / per IP beitreten (Port 7777)"), JoinBox)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("PerksT", "LEVEL UP"), LOCTEXT("PerksSub", "Waehle einen Perk. Er bleibt fuer den Rest des Spiels."), PerkBox, 560.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("ShopT", "HAENDLER"), LOCTEXT("ShopSub", "Geld gibt es fuer Kills, Kopfschuesse, Versorgungskisten und jede ueberlebte Nacht."), ShopBox, 620.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("OverT", "DU BIST TOT"), LOCTEXT("OverSub", "Die Stadt hat dich erwischt."), OverBox, 520.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("StatsT", "STATISTIK"), LOCTEXT("StatsSub", "Alle Spiele auf diesem Geraet, solo und online."), StatsBox, 560.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("KitT", "AUSRUESTUNG"), LOCTEXT("KitSub", "Womit beginnst du den Lauf? Weitere schaltest du ueber die Statistik frei."), KitBox, 600.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("MapsT", "KARTE WAEHLEN"), LOCTEXT("MapsSub", "Wellen-Modus: Wo haeltst du stand? Beim Hosten spielen alle auf dieser Karte."), MapBox, 560.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("CampT", "KAMPAGNE"), LOCTEXT("CampSub", "Von Schutzraum zu Schutzraum durch die Stadt. Wer faellt, dem hilft man auf ([F])."), CampaignBox, 720.f)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([this]() { return CurrentPage == EDHMenuPage::Main && (!FDHUserSettings::IsTouchDevice() || DHInput::IsUsingGamepad()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Text_Lambda([]()
			{
				return DHInput::IsUsingGamepad()
					? LOCTEXT("ControlsPad", "Linker Stick laufen  |  Rechter Stick zielen  |  RT schiessen  |  LT Kimme & Korn  |  L3 sprinten  |  R3 Messer  |  X nachladen  |  Y benutzen / Perks  |  LB Granate  |  RB Waffe wechseln  |  Steuerkreuz: hoch bauen, links heilen / essen, rechts Ersatzwaffe, runter Lampe  |  View bereit  |  Start Pause")
					: LOCTEXT("Controls", "WASD laufen  |  Maus zielen/schiessen  |  Rechte Maustaste: Kimme & Korn  |  Shift sprinten / Atem anhalten  |  R nachladen  |  F benutzen / Haendler  |  G Granate  |  B bauen  |  N bereit  |  U Perks  |  Esc Pause");
			})
			.WrapTextAt(1100.f)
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

TSharedRef<SWidget> SDHMenu::MakeButton(const TAttribute<FText>& Label, FOnClicked OnClicked, bool bPrimary)
{
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const FLinearColor Base = bPrimary ? Accent : FLinearColor(0.16f, 0.16f, 0.18f);
	const TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([Self, Base]() { return HasNavFocus(*Self) ? Brighter(Base) : Base; })
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(16.f, 0.f))
		.OnClicked(OnClicked)
		[
			SNew(STextBlock).Text(Label).Font(Font(16, true)).ColorAndOpacity(FLinearColor::White)
		];
	*Self = Button;
	LastFocusable = Button;
	return SNew(SBox).HeightOverride(RowHeight(48.f, 60.f))[FocusFrame(Button, Self)];
}

TSharedRef<SWidget> SDHMenu::MakeSlider(const FText& Label, TFunction<float()> Get, TFunction<void(float)> Set, TFunction<FText()> ValueText)
{
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	// left / right on the d-pad or stick moves it in 5 % steps, no need to press A first
	const TSharedRef<SSlider> Slider = SNew(SSlider)
		.Value_Lambda(MoveTemp(Get))
		.RequiresControllerLock(false)
		.StepSize(0.05f)
		.SliderBarColor(FLinearColor(0.3f, 0.3f, 0.3f))
		.SliderHandleColor(Accent)
		.OnValueChanged_Lambda([this, Set](float V) { Set(V); if (Owner.IsValid()) Owner->ApplyUserSettings(); });
	*Self = Slider;
	LastFocusable = Slider;
	return FocusFrame(SNew(SBox).Padding(FMargin(6.f, 3.f))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)[SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)]
			+ SHorizontalBox::Slot().AutoWidth()[SNew(STextBlock).Text_Lambda(MoveTemp(ValueText)).Font(Font(14, true)).ColorAndOpacity(Accent)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4)
		[
			SNew(SBox).HeightOverride(RowHeight(20.f, 40.f))[Slider]
		]
	], Self);
}

TSharedRef<SWidget> SDHMenu::MakeCheck(const FText& Label, TFunction<bool()> Get, TFunction<void(bool)> Set)
{
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const TSharedRef<SCheckBox> Check = SNew(SCheckBox)
		.IsChecked_Lambda([Get]() { return Get() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Set](ECheckBoxState State) { Set(State == ECheckBoxState::Checked); if (Owner.IsValid()) Owner->ApplyUserSettings(); })
		[
			SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)
		];
	*Self = Check;
	LastFocusable = Check;
	return FocusFrame(SNew(SBox).Padding(FMargin(6.f, 3.f))[Check], Self);
}

void SDHMenu::ScrollSettings(float Offset)
{
	if (SettingsScroll.IsValid())
	{
		SettingsScroll->SetScrollOffset(Offset);
	}
}

void SDHMenu::ScrollStats(float Offset)
{
	if (StatsScroll.IsValid())
	{
		StatsScroll->SetScrollOffset(Offset);
	}
}

TSharedRef<SWidget> SDHMenu::MakeHeader(const FText& Label)
{
	return SNew(STextBlock).Text(Label).Font(Font(13, true)).ColorAndOpacity(Accent);
}

TSharedRef<SWidget> SDHMenu::MakeChoice(const FText& Label, TArray<FText> Options, TFunction<int32()> Get, TFunction<void(int32)> Set)
{
	const float H = RowHeight(32.f, 48.f);
	const int32 Num = Options.Num();
	auto Step = [this, Get, Set, Num](int32 Dir)
	{
		const int32 Cur = Get();
		const int32 Next = FMath::Clamp((Cur < 0 ? (Dir > 0 ? -1 : Num) : Cur) + Dir, 0, Num - 1);
		if (Next != Cur)
		{
			Click();
			Set(Next);
			if (Owner.IsValid()) Owner->ApplyUserSettings();
		}
		return FReply::Handled();
	};
	auto Arrow = [H](const TCHAR* Glyph, TFunction<FReply()> OnClick) -> TSharedRef<SWidget>
	{
		// the mouse clicks the arrows; the gamepad sits on the value and steps it with left / right
		return SNew(SBox).WidthOverride(H * 1.25f).HeightOverride(H)
		[
			SNew(SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
			.ButtonColorAndOpacity(FLinearColor(0.16f, 0.16f, 0.18f))
			.IsFocusable(false)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda(MoveTemp(OnClick))
			[
				SNew(STextBlock).Text(FText::FromString(Glyph)).Font(Font(16, true)).ColorAndOpacity(FLinearColor::White)
			]
		];
	};
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const TSharedRef<SButton> Value = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([Self]() { return HasNavFocus(*Self) ? FLinearColor(0.24f, 0.24f, 0.27f) : FLinearColor(0.08f, 0.08f, 0.09f); })
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		// A: next option, round and round
		.OnClicked_Lambda([this, Get, Set, Num]()
		{
			Click();
			Set((FMath::Max(Get(), -1) + 1) % FMath::Max(Num, 1));
			if (Owner.IsValid()) Owner->ApplyUserSettings();
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text_Lambda([Options, Get]() { const int32 I = Get(); return Options.IsValidIndex(I) ? Options[I] : LOCTEXT("Custom", "Eigene"); })
			.Font(Font(14, true))
			.ColorAndOpacity(Accent)
		];
	*Self = Value;
	LastFocusable = Value;
	ChoiceSteps.Add(&Value.Get(), [Step](int32 Dir) { Step(Dir); });
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("<"), [Step]() { return Step(-1); })]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
		[
			SNew(SBox).WidthOverride(120.f).HeightOverride(H)[FocusFrame(Value, Self)]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT(">"), [Step]() { return Step(1); })];
}

void SDHMenu::ShowPage(EDHMenuPage Page)
{
	if (CurrentPage == EDHMenuPage::Settings && Page != EDHMenuPage::Settings)
	{
		FDHUserSettings::Get().Save();
	}
	CurrentPage = Page;
	bConfirmNew = false;
	bConfirmDaily = false;
	if (Switcher.IsValid())
	{
		Switcher->SetActiveWidgetIndex((int32)Page);
	}
	FocusDefault();
	if (Owner.IsValid())
	{
		Owner->UpdateMenuMusic();
	}
}

void SDHMenu::FocusDefault()
{
	if (!bFocusQueued)
	{
		bFocusQueued = true;
		RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SDHMenu::OnFocusTimer));
	}
}

void SDHMenu::AddPreferredFocus(EDHMenuPage Page, const TWeakPtr<SWidget>& Widget, TFunction<bool()> Prefer)
{
	AddFocus(Page, Widget);
	if (const TSharedPtr<SWidget> W = Widget.Pin())
	{
		FocusPreferred.Add(W.Get(), MoveTemp(Prefer));
	}
}

EActiveTimerReturnType SDHMenu::OnFocusTimer(double InCurrentTime, float InDeltaTime)
{
	bFocusQueued = false;
	// a gamepad player sees the focus frame at once; mouse and touch players get no frame until they navigate
	const EFocusCause Cause = DHInput::IsUsingGamepad() ? EFocusCause::Navigation : EFocusCause::SetDirectly;
	// first pass: preferred candidates whose condition holds; second pass: the plain ones
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		for (const TWeakPtr<SWidget>& Weak : PageFocus[(int32)CurrentPage])
		{
			const TSharedPtr<SWidget> W = Weak.Pin();
			const TFunction<bool()>* Prefer = W.IsValid() ? FocusPreferred.Find(W.Get()) : nullptr;
			if (!W.IsValid() || !W->IsEnabled() || (Pass == 0) != (Prefer != nullptr) || (Prefer && !(*Prefer)()))
			{
				continue;
			}
			FSlateApplication::Get().SetAllUserFocus(W, Cause);
			if (W->HasAnyUserFocus().IsSet())
			{
				return EActiveTimerReturnType::Stop; // hidden ones (perk slots without an offer) cannot take focus, try the next
			}
		}
	}
	return EActiveTimerReturnType::Stop;
}

FNavigationReply SDHMenu::OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent)
{
	const EUINavigation Dir = InNavigationEvent.GetNavigationType();
	const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(InNavigationEvent.GetUserIndex());
	if (!Focused.IsValid() || Focused.Get() == this)
	{
		// nothing inside has focus yet (a click on the background): start on the page's first control
		for (const TWeakPtr<SWidget>& Weak : PageFocus[(int32)CurrentPage])
		{
			const TSharedPtr<SWidget> W = Weak.Pin();
			if (W.IsValid() && W->IsEnabled() && W->GetVisibility().IsVisible())
			{
				return FNavigationReply::Explicit(W);
			}
		}
		return SCompoundWidget::OnNavigation(MyGeometry, InNavigationEvent);
	}
	if (CurrentPage == EDHMenuPage::Stats && StatsScroll.IsValid() && (Dir == EUINavigation::Up || Dir == EUINavigation::Down))
	{
		StatsScroll->SetScrollOffset(FMath::Max(0.f, StatsScroll->GetScrollOffset() + (Dir == EUINavigation::Down ? 90.f : -90.f)));
		return FNavigationReply::Stop();
	}
	if (Dir == EUINavigation::Left || Dir == EUINavigation::Right)
	{
		if (const TFunction<void(int32)>* Step = ChoiceSteps.Find(Focused.Get()))
		{
			(*Step)(Dir == EUINavigation::Right ? 1 : -1);
			return FNavigationReply::Stop();
		}
	}
	// focus set by a click or by code shows no frame: the first press only shows where you are
	const TOptional<EFocusCause> Cause = Focused->HasUserFocus(InNavigationEvent.GetUserIndex());
	if (Cause.IsSet() && Cause.GetValue() != EFocusCause::Navigation && Dir != EUINavigation::Next && Dir != EUINavigation::Previous)
	{
		FSlateApplication::Get().SetUserFocus(InNavigationEvent.GetUserIndex(), Focused, EFocusCause::Navigation);
		return FNavigationReply::Stop();
	}
	return SCompoundWidget::OnNavigation(MyGeometry, InNavigationEvent);
}

FReply SDHMenu::Back()
{
	if (CurrentPage == EDHMenuPage::Settings)
	{
		ShowPage(SettingsReturn);
	}
	else if (CurrentPage == EDHMenuPage::Join || CurrentPage == EDHMenuPage::Maps || CurrentPage == EDHMenuPage::Campaign)
	{
		ShowPage(EDHMenuPage::Main);
	}
	else if (CurrentPage == EDHMenuPage::Stats)
	{
		ShowPage(StatsReturn);
	}
	else if (CurrentPage == EDHMenuPage::Kit)
	{
		ShowPage(KitReturn);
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
			PlayAgain();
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
	if (Key == EKeys::Escape || Key == EKeys::Android_Back || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		return Back();
	}
	if ((Key == EKeys::Enter || Key == EKeys::Gamepad_FaceButton_Bottom) && Owner.IsValid() && !(AddressBox.IsValid() && AddressBox->HasKeyboardFocus()))
	{
		if (CurrentPage == EDHMenuPage::Main) { Click(); if (bHasRun) { Owner->MenuContinue(); } else { StartNew(EKitThen::Solo); } return FReply::Handled(); }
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
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([Self]() { return HasNavFocus(*Self) ? Brighter(FLinearColor(0.16f, 0.16f, 0.18f)) : FLinearColor(0.16f, 0.16f, 0.18f); })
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
					// the number key that picks it: keyboard only (touch taps the card, a gamepad moves the focus)
					SNew(STextBlock).Text(FText::Format(LOCTEXT("PerkKey", "[{0}]"), Index + 1)).Font(Font(16, true)).ColorAndOpacity(Accent)
					.Visibility_Lambda([]() { return FDHUserSettings::IsTouchDevice() || DHInput::IsUsingGamepad() ? EVisibility::Collapsed : EVisibility::Visible; })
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
		];
	*Self = Button;
	LastFocusable = Button;
	return SNew(SBox).HeightOverride(86.f)
	.Visibility_Lambda([this, Index]() { return GetOffer(Index) < (uint8)EDHPerk::MAX ? EVisibility::Visible : EVisibility::Collapsed; })
	[
		FocusFrame(Button, Self)
	];
}

void SDHMenu::PlayAgain()
{
	if (Owner.IsValid() && Owner->bFinishedWaves)
	{
		Owner->MenuWavesAgain(); // Last Stand again, from wave 1 (together: the host decides)
		return;
	}
	if (Owner.IsValid() && Owner->FinishedDaily > 0)
	{
		Owner->MenuDaily(); // today's (a new day has a new city)
		return;
	}
	StartNew(EKitThen::Restart);
}

void SDHMenu::StartCampaign(uint8 Campaign, uint8 Chapter)
{
	if (Owner.IsValid())
	{
		Owner->MenuCampaign(Campaign, Chapter, bCampaignHost);
	}
}

void SDHMenu::StartWaves(uint8 Map)
{
	FDHUserSettings& S = FDHUserSettings::Get();
	S.LastArena = Map;
	S.Save();
	if (!Owner.IsValid())
	{
		return;
	}
	if (bMapsHost)
	{
		Owner->MenuWavesHost(Map);
	}
	else
	{
		Owner->MenuWaves(Map);
	}
}

void SDHMenu::StartNew(EKitThen Then)
{
	KitThen = Then;
	if (FDHStats::Get().NumKitsUnlocked() > 1 && CurrentPage != EDHMenuPage::Kit)
	{
		KitReturn = CurrentPage == EDHMenuPage::GameOver ? EDHMenuPage::GameOver : EDHMenuPage::Main;
		ShowPage(EDHMenuPage::Kit);
		return;
	}
	RunKitThen();
}

void SDHMenu::RunKitThen()
{
	if (!Owner.IsValid())
	{
		return;
	}
	switch (KitThen)
	{
	case EKitThen::Restart: Owner->MenuRestart(); break;
	case EKitThen::Host:    Owner->MenuHost();    break;
	default:                Owner->MenuSolo();    break;
	}
}

TSharedRef<SWidget> SDHMenu::MakeKitRow(int32 Kit)
{
	const FDHKitDef& Def = FDHStats::GetKit(Kit);
	auto Open = [Kit]() { return FDHStats::Get().IsKitUnlocked(Kit); };
	auto Picked = [Kit]() { return FDHStats::Get().ResolveKit(FDHUserSettings::Get().StarterKit) == Kit; };
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([Self, Open]()
		{
			const FLinearColor Base = Open() ? FLinearColor(0.16f, 0.16f, 0.18f) : FLinearColor(0.07f, 0.07f, 0.08f);
			return HasNavFocus(*Self) ? Brighter(Base) : Base;
		})
		.ContentPadding(FMargin(16.f, 8.f))
		.VAlign(VAlign_Center)
		.OnClicked_Lambda([this, Kit, Open]()
		{
			if (Open())
			{
				Click();
				FDHUserSettings::Get().StarterKit = Kit;
				FDHUserSettings::Get().Save();
				RunKitThen();
			}
			return FReply::Handled();
		})
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(FString(Def.Name).ToUpper())).Font(Font(17, true))
					.ColorAndOpacity_Lambda([Open]() -> FSlateColor { return Open() ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f); })
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
				[
					// the last pick, or how far along the unlock is
					SNew(STextBlock)
					.Text_Lambda([Kit, Open, Picked]()
					{
						if (Open())
						{
							return Picked() ? LOCTEXT("KitLast", "ZULETZT") : FText::GetEmpty();
						}
						const FDHKitDef& K = FDHStats::GetKit(Kit);
						return FText::Format(LOCTEXT("KitProgress", "{0} / {1}"), FText::AsNumber(FMath::Min(FDHStats::Get().Value(K.Stat), K.Goal)), FText::AsNumber(K.Goal));
					})
					.Font(Font(12, true))
					.ColorAndOpacity_Lambda([Open]() -> FSlateColor { return Open() ? FLinearColor(1.f, 0.8f, 0.3f) : FLinearColor(0.55f, 0.55f, 0.55f); })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
			[
				SNew(STextBlock).Text(FText::FromString(Def.Contents)).Font(Font(12)).AutoWrapText(true)
				.ColorAndOpacity_Lambda([Open]() -> FSlateColor { return Open() ? FLinearColor(0.8f, 0.8f, 0.8f) : FLinearColor(0.45f, 0.45f, 0.45f); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 3, 0, 0)
			[
				SNew(STextBlock).Text(FText::Format(LOCTEXT("KitUnlock", "Freischalten: {0}"), FText::FromString(Def.Unlock))).Font(Font(12, true))
				.ColorAndOpacity(FLinearColor(0.85f, 0.45f, 0.35f))
				.Visibility_Lambda([Open]() { return Open() ? EVisibility::Collapsed : EVisibility::Visible; })
			]
		];
	*Self = Button;
	LastFocusable = Button;
	// the gamepad starts on the last pick
	AddPreferredFocus(EDHMenuPage::Kit, LastFocusable, Picked);
	return FocusFrame(Button, Self);
}

TSharedRef<SWidget> SDHMenu::MakeShopRow(int32 Index)
{
	const FDHShopDef& Def = DHData::GetShopItem(Index);
	auto CanBuy = [this, Index]() { return Owner.IsValid() && Owner->ShopBlockReason(Index).IsEmpty(); };
	const TSharedRef<TWeakPtr<SWidget>> Self = MakeShared<TWeakPtr<SWidget>>();
	const TSharedRef<SButton> Button = SNew(SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
		.ButtonColorAndOpacity_Lambda([CanBuy, Self]()
		{
			const FLinearColor Base = CanBuy() ? FLinearColor(0.16f, 0.16f, 0.18f) : FLinearColor(0.07f, 0.07f, 0.08f);
			return HasNavFocus(*Self) ? Brighter(Base) : Base;
		})
		.ContentPadding(FMargin(14.f, 0.f))
		.VAlign(VAlign_Center)
		.OnClicked_Lambda([this, Index, CanBuy]()
		{
			if (CanBuy())
			{
				Click();
				Owner->ServerBuy(Index);
			}
			return FReply::Handled();
		})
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
		];
	*Self = Button;
	LastFocusable = Button;
	return SNew(SBox).HeightOverride(RowHeight(40.f, 54.f))[FocusFrame(Button, Self)];
}

FText SDHMenu::GameOverStats() const
{
	const ADHPlayerState* PS = GetPS();
	const ADHGameState* GS = Owner.IsValid() ? Owner->GetWorld()->GetGameState<ADHGameState>() : nullptr;
	if (!PS)
	{
		return FText::GetEmpty();
	}
	if (GS && GS->bWaves)
	{
		return FText::FromString(FString::Printf(TEXT("Letzte Stellung - %s\nWelle erreicht:   %d\nWellen ueberstanden:   %d\nInfizierte getoetet:   %d   (%d Kopfschuesse)\nLevel:   %d"),
			*DHMenuText::Difficulty((int32)GS->Difficulty).ToString(), GS->Wave, PS->NightsSurvived, PS->ZombieKills, PS->Headshots, PS->Level));
	}
	return FText::FromString(FString::Printf(
		TEXT("Schwierigkeit:   %s\nNacht erreicht:   %d\nNaechte ueberlebt:   %d\nInfizierte getoetet:   %d   (%d Kopfschuesse)\nBosse erlegt:   %d\nLevel:   %d\nPunkte:   %d"),
		*DHMenuText::Difficulty(GS ? (int32)GS->Difficulty : 1).ToString(), GS ? GS->DayNumber : 1, PS->NightsSurvived, PS->ZombieKills, PS->Headshots, PS->BossKills, PS->Level, PS->TotalScore));
}

FText SDHMenu::GameOverRecord() const
{
	const ADHPlayerState* PS = GetPS();
	const ADHGameState* GS = Owner.IsValid() ? Owner->GetWorld()->GetGameState<ADHGameState>() : nullptr;
	if (!PS || !Owner.IsValid())
	{
		return FText::GetEmpty();
	}
	if (Owner->bFinishedWaves)
	{
		const int32 Wave = GS ? GS->Wave : 0;
		return Wave > Owner->PrevBestWave ? LOCTEXT("NewBestWave", "NEUER REKORD!") : FText::Format(LOCTEXT("OldBestWave", "Rekord: Welle {0}"), Owner->PrevBestWave);
	}
	const int32 Night = GS ? GS->DayNumber : 1;
	if (Night > Owner->PrevBestNight || PS->TotalScore > Owner->PrevBestScore)
	{
		return LOCTEXT("NewBest", "NEUER REKORD!");
	}
	if (Owner->FinishedDaily > 0)
	{
		const FText Date = FText::FromString(ADHGameState::DateText(Owner->FinishedDaily));
		if (Night > Owner->PrevDailyBestNight || PS->TotalScore > Owner->PrevDailyBestScore)
		{
			return FText::Format(LOCTEXT("NewDailyBest", "BESTER TAGESLAUF AM {0}"), Date);
		}
		return FText::Format(LOCTEXT("OldDailyBest", "Tageslauf {0}: Nacht {1}  -  {2} Punkte"), Date, Owner->PrevDailyBestNight, Owner->PrevDailyBestScore);
	}
	return FText::Format(LOCTEXT("OldBest", "Rekord: Nacht {0}  -  {1} Punkte"), Owner->PrevBestNight, Owner->PrevBestScore);
}

FText SDHMenu::GameOverCause() const
{
	return Owner.IsValid() ? DHMenuText::DeathCause(Owner->DeathCause, Owner->DeathCauseName, false) : FText::GetEmpty();
}

FText DHMenuText::DeathCause(uint8 Cause, const FString& Name, bool bShort)
{
	switch ((EDHDeathCause)Cause)
	{
	case EDHDeathCause::Infected:
	case EDHDeathCause::Npc:
	case EDHDeathCause::Player:       return bShort ? FText::FromString(Name) : FText::Format(LOCTEXT("CauseBy", "Getoetet von: {0}"), FText::FromString(Name.ToUpper()));
	case EDHDeathCause::Explosion:    return bShort ? LOCTEXT("CauseBlastS", "Explosion") : LOCTEXT("CauseBlast", "Von einer Explosion zerfetzt");
	case EDHDeathCause::OwnExplosion: return bShort ? LOCTEXT("CauseOwnBlastS", "Eigene Explosion") : LOCTEXT("CauseOwnBlast", "Von der eigenen Explosion erwischt");
	case EDHDeathCause::Fire:         return LOCTEXT("CauseFire", "Verbrannt");
	case EDHDeathCause::Bleeding:     return LOCTEXT("CauseBleed", "Verblutet");
	case EDHDeathCause::Hunger:       return LOCTEXT("CauseHunger", "Verhungert");
	case EDHDeathCause::Thirst:       return LOCTEXT("CauseThirst", "Verdurstet");
	case EDHDeathCause::Infection:    return bShort ? LOCTEXT("CauseInfectionS", "Infektion") : LOCTEXT("CauseInfection", "An der Infektion gestorben");
	default:                          return FText::GetEmpty();
	}
}

FText SDHMenu::GameOverKits() const
{
	const uint32 New = Owner.IsValid() ? FDHStats::Get().KitBits() & ~Owner->RunStartKits : 0u;
	TArray<FString> Names;
	for (int32 i = 0; i < DHKit::Count; ++i)
	{
		if (New & (1u << i))
		{
			Names.Add(FString(FDHStats::GetKit(i).Name).ToUpper());
		}
	}
	return Names.Num() > 0 ? FText::Format(LOCTEXT("NewKits", "Neue Startausruestung: {0}"), FText::FromString(FString::Join(Names, TEXT(", ")))) : FText::GetEmpty();
}

FText DHMenuText::Difficulty(int32 Level)
{
	switch (Level)
	{
	case 0:  return LOCTEXT("DiffEasy", "LEICHT");
	case 2:  return LOCTEXT("DiffHard", "SCHWER");
	case 3:  return LOCTEXT("DiffNightmare", "ALBTRAUM");
	default: return LOCTEXT("DiffNormal", "NORMAL");
	}
}

FText DHMenuText::DifficultyInfo(int32 Level)
{
	switch (Level)
	{
	case 0:  return LOCTEXT("DiffEasyInfo", "Weniger und schwaechere Zombies, langsamer Hunger. Punkte x0,5");
	case 2:  return LOCTEXT("DiffHardInfo", "Mehr Zombies, zaeher und haerter. Punkte x1,5");
	case 3:  return LOCTEXT("DiffNightmareInfo", "Riesige Horden, jeder Fehler kostet. Punkte x2");
	default: return LOCTEXT("DiffNormalInfo", "So ist Dead Hour gedacht.");
	}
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
