#include "Modules/ModuleManager.h"
#include "DHMenu.h"
#include "MoviePlayer.h"
#include "Misc/CommandLine.h"
#include "Styling/CoreStyle.h"
#include "UObject/UObjectGlobals.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	/** One of these under the title while the city is built (menus are German, ASCII umlauts). */
	const TCHAR* GLoadingTips[] =
	{
		TEXT("Tagsueber pluendern, abends bauen. Um Mitternacht kommt die Horde."),
		TEXT("Kopfschuesse bringen mehr Geld und XP."),
		TEXT("Im Multiplayer wachst du nach dem Tod in deinem Bett wieder auf."),
		TEXT("Geschuetztuerme laedst du mit 5.56-Munition nach."),
		TEXT("Jede dritte Nacht kommt ein Boss mit der Horde."),
		TEXT("Der Versorgungsabwurf bringt seltene Waffen. Folge der roten Fackel."),
		TEXT("Pflanzen wachsen nur, solange sie Wasser haben. Ein Sprinkler hilft."),
		TEXT("An der Werkbank baust du Visiere, Schalldaempfer und groessere Magazine."),
		TEXT("Wer die ganze Horde toetet, beendet die Nacht sofort und bekommt einen Bonus."),
		TEXT("Explosive Faesser reissen ganze Gruppen von Infizierten mit."),
	};
}

/**
 * The game module. Puts a loading screen up while a map loads: the city is generated during the load,
 * which takes a few seconds on a phone (game start, continuing a run, joining a server).
 */
class FDeadHourGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		if (!IsRunningDedicatedServer() && !IsRunningCommandlet())
		{
			PreLoadHandle = FCoreUObjectDelegates::PreLoadMap.AddRaw(this, &FDeadHourGameModule::OnPreLoadMap);
		}
	}

	virtual void ShutdownModule() override
	{
		FCoreUObjectDelegates::PreLoadMap.Remove(PreLoadHandle);
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
	}

	virtual bool IsGameModule() const override { return true; }

private:
	void OnPreLoadMap(const FString& MapName)
	{
		if (GIsEditor || !IsMoviePlayerEnabled() || !GetMoviePlayer())
		{
			return;
		}
		FLoadingScreenAttributes Screen;
		Screen.bAutoCompleteWhenLoadingCompletes = true;
		Screen.bMoviesAreSkippable = false;
		Screen.bWaitForManualStop = false;
		Screen.MinimumLoadingScreenDisplayTime = 0.5f;
		Screen.WidgetLoadingScreen = DHLoading::MakeScreen();
		GetMoviePlayer()->SetupLoadingScreen(Screen);
		// the movie player's own PreLoadMap handler may already have run (and found nothing to play):
		// start it here and finish it once the map (and its city) is loaded
		if (!GetMoviePlayer()->IsMovieCurrentlyPlaying() && GetMoviePlayer()->PlayMovie())
		{
			FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
			PostLoadHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddRaw(this, &FDeadHourGameModule::OnPostLoadMap);
		}
	}

	void OnPostLoadMap(UWorld*)
	{
		FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(PostLoadHandle);
		PostLoadHandle.Reset();
		UE_LOG(LogTemp, Log, TEXT("Map loaded, loading screen %s"), GetMoviePlayer()->IsMovieCurrentlyPlaying() ? TEXT("closing") : TEXT("already gone"));
		GetMoviePlayer()->WaitForMovieToFinish();
	}

	FDelegateHandle PreLoadHandle;
	FDelegateHandle PostLoadHandle;
};

TSharedRef<SWidget> DHLoading::MakeScreen()
{
	{
		const FString Tip = GLoadingTips[FMath::RandRange(0, UE_ARRAY_COUNT(GLoadingTips) - 1)];
		const FLinearColor Accent(0.75f, 0.12f, 0.08f);
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.012f, 0.012f, 0.016f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(900.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("DEAD HOUR")))
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 64))
						.ColorAndOpacity(FLinearColor(0.92f, 0.9f, 0.86f))
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
					[
						SNew(SBox).WidthOverride(260.f).HeightOverride(3.f)
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(Accent)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 34.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 14.f, 0.f)
						[
							SNew(SCircularThrobber).Radius(14.f).ColorAndOpacity(Accent)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(FText::FromString(TEXT("Die Stadt wird aufgebaut ...")))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 20))
							.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 60.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("TIPP: ") + Tip))
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16))
						.ColorAndOpacity(FLinearColor(0.95f, 0.75f, 0.35f))
						.AutoWrapText(true)
						.Justification(ETextJustify::Center)
					]
				]
			];
	}
}

IMPLEMENT_PRIMARY_GAME_MODULE(FDeadHourGameModule, DeadHour, "DeadHour");
