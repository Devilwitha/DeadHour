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
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"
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

	/** Fingers need bigger buttons than a mouse. */
	float RowHeight(float Mouse, float Touch)
	{
		return FDHUserSettings::IsTouchDevice() ? Touch : Mouse;
	}

	const int32 FpsChoices[] = { 30, 45, 60, 90, 120, 0 };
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
	GConfig->GetBool(Section, TEXT("InvertY"), bInvertY, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("Fullscreen"), bFullscreen, GGameUserSettingsIni);
	GConfig->GetString(Section, TEXT("LastAddress"), LastAddress, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestNight"), BestNight, GGameUserSettingsIni);
	GConfig->GetInt(Section, TEXT("BestScore"), BestScore, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("TouchSensitivity"), TouchSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("ButtonScale"), ButtonScale, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("ButtonOpacity"), ButtonOpacity, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("AutoSprint"), bAutoSprint, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("AimAssist"), bAimAssist, GGameUserSettingsIni);
	GConfig->GetFloat(Section, TEXT("HudScale"), HudScale, GGameUserSettingsIni);
	GConfig->GetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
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
	ButtonScale = FMath::Clamp(ButtonScale, 0.7f, 1.5f);
	ButtonOpacity = FMath::Clamp(ButtonOpacity, 0.15f, 1.f);
	HudScale = FMath::Clamp(HudScale, 0.7f, 1.8f);
	RenderScale = RenderScale > 0.f ? FMath::Clamp(RenderScale, 50.f, 100.f) : 0.f;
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
	GConfig->SetFloat(Section, TEXT("TouchSensitivity"), TouchSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("ButtonScale"), ButtonScale, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("ButtonOpacity"), ButtonOpacity, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("AutoSprint"), bAutoSprint, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("AimAssist"), bAimAssist, GGameUserSettingsIni);
	GConfig->SetFloat(Section, TEXT("HudScale"), HudScale, GGameUserSettingsIni);
	GConfig->SetBool(Section, TEXT("ShowFps"), bShowFps, GGameUserSettingsIni);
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
	}
	Row(MakeSlider(LOCTEXT("Fov", "Sichtfeld (FOV)"),
		[]() { return (FDHUserSettings::Get().Fov - 70.f) / 40.f; },
		[](float V) { FDHUserSettings::Get().Fov = FMath::RoundToFloat(70.f + V * 40.f); },
		[]() { return FText::AsNumber(FMath::RoundToInt(FDHUserSettings::Get().Fov)); }));
	Row(MakeSlider(LOCTEXT("Vol", "Lautstaerke"),
		[]() { return FDHUserSettings::Get().Volume; },
		[](float V) { FDHUserSettings::Get().Volume = V; FDHUserSettings::Get().ApplyEngine(); },
		[]() { return FText::AsPercent(FDHUserSettings::Get().Volume); }));
	Row(MakeCheck(LOCTEXT("Invert", "Y-Achse invertieren"),
		[]() { return FDHUserSettings::Get().bInvertY; },
		[](bool b) { FDHUserSettings::Get().bInvertY = b; }));

	if (FDHUserSettings::IsTouchDevice())
	{
		Row(MakeHeader(LOCTEXT("HdrTouch", "TOUCH")), 16.f);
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
		Row(MakeCheck(LOCTEXT("AimAssist", "Zielhilfe"),
			[]() { return FDHUserSettings::Get().bAimAssist; },
			[](bool b) { FDHUserSettings::Get().bAimAssist = b; }));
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

	TSharedRef<SVerticalBox> SettingsBox = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(RowHeight(600.f, 400.f))
			[
				SAssignNew(SettingsScroll, SScrollBox)
				+ SScrollBox::Slot().Padding(0, 0, 14, 0)[SettingsList]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)[MakeButton(LOCTEXT("Back", "ZURUECK"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }), true)];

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
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[MakeButton(LOCTEXT("PerkLater", "SPAETER"), FOnClicked::CreateLambda([this]() { Click(); return Back(); }))];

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
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("SettingsT", "EINSTELLUNGEN"), FText::GetEmpty(), SettingsBox, 600.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(90.f, 0.f)[MakePanel(LOCTEXT("JoinT", "BEITRETEN"), LOCTEXT("JoinSub", "Spiel im LAN / per IP beitreten (Port 7777)"), JoinBox)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("PerksT", "LEVEL UP"), LOCTEXT("PerksSub", "Waehle einen Perk. Er bleibt fuer den Rest des Spiels."), PerkBox, 560.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("ShopT", "HAENDLER"), LOCTEXT("ShopSub", "Geld gibt es fuer Kills, Kopfschuesse, Versorgungskisten und jede ueberlebte Nacht."), ShopBox, 620.f)]
			+ SWidgetSwitcher::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[MakePanel(LOCTEXT("OverT", "DU BIST TOT"), LOCTEXT("OverSub", "Die Horde hat dich erwischt."), OverBox, 520.f)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(24.f)
		[
			SNew(STextBlock)
			.Visibility_Lambda([this]() { return CurrentPage == EDHMenuPage::Main && !FDHUserSettings::IsTouchDevice() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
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
	return SNew(SBox).HeightOverride(RowHeight(48.f, 60.f))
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
			SNew(SBox).HeightOverride(RowHeight(20.f, 40.f))
			[
				SNew(SSlider)
				.Value_Lambda(MoveTemp(Get))
				.SliderBarColor(FLinearColor(0.3f, 0.3f, 0.3f))
				.SliderHandleColor(Accent)
				.OnValueChanged_Lambda([this, Set](float V) { Set(V); if (Owner.IsValid()) Owner->ApplyUserSettings(); })
			]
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

void SDHMenu::ScrollSettings(float Offset)
{
	if (SettingsScroll.IsValid())
	{
		SettingsScroll->SetScrollOffset(Offset);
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
		return SNew(SBox).WidthOverride(H * 1.25f).HeightOverride(H)
		[
			SNew(SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
			.ButtonColorAndOpacity(FLinearColor(0.16f, 0.16f, 0.18f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda(MoveTemp(OnClick))
			[
				SNew(STextBlock).Text(FText::FromString(Glyph)).Font(Font(16, true)).ColorAndOpacity(FLinearColor::White)
			]
		];
	};
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(Font(14)).ColorAndOpacity(FLinearColor::White)
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Arrow(TEXT("<"), [Step]() { return Step(-1); })]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(120.f).HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([Options, Get]() { const int32 I = Get(); return Options.IsValidIndex(I) ? Options[I] : LOCTEXT("Custom", "Eigene"); })
				.Font(Font(14, true))
				.ColorAndOpacity(Accent)
			]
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
	if (Key == EKeys::Escape || Key == EKeys::Android_Back || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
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
	return SNew(SBox).HeightOverride(RowHeight(40.f, 54.f))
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
		TEXT("Nacht erreicht:   %d\nNaechte ueberlebt:   %d\nInfizierte getoetet:   %d   (%d Kopfschuesse)\nBosse erlegt:   %d\nLevel:   %d\nPunkte:   %d"),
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
