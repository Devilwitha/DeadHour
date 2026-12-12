#include "DHStats.h"
#include "DHMenu.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace
{
	const TCHAR* StatsSection = TEXT("DeadHour.Stats");

	const TCHAR* StatKeys[DHStat::Count] = {
		TEXT("Kills"), TEXT("Headshots"), TEXT("MeleeKills"), TEXT("BlastKills"), TEXT("BossKills"),
		TEXT("Nights"), TEXT("BestNights"), TEXT("HardNights"), TEXT("NightmareNights"),
		TEXT("Deaths"), TEXT("Looted"), TEXT("Built"), TEXT("Crafted"), TEXT("PlaySeconds"),
		TEXT("BestNightKills"),
	};

	const FDHAchievementDef Achievements[] = {
		{ TEXT("Erstes Blut"),    TEXT("Toete deinen ersten Infizierten"),            TEXT("First Blood"),       DHStat::Kills,           1 },
		{ TEXT("Schlaechter"),    TEXT("Toete 500 Infizierte"),                       TEXT("Butcher"),           DHStat::Kills,           500 },
		{ TEXT("Ausrotter"),      TEXT("Toete 5000 Infizierte"),                      TEXT("Exterminator"),      DHStat::Kills,           5000 },
		{ TEXT("Kopfjaeger"),     TEXT("250 Kills mit Kopfschuss"),                   TEXT("Headhunter"),        DHStat::Headshots,       250 },
		{ TEXT("Nahkaempfer"),    TEXT("100 Kills im Nahkampf"),                      TEXT("Brawler"),           DHStat::MeleeKills,      100 },
		{ TEXT("Sprengmeister"),  TEXT("100 Kills mit Explosionen"),                  TEXT("Demolition Expert"), DHStat::BlastKills,      100 },
		{ TEXT("Riesentoeter"),   TEXT("Besiege einen Boss"),                         TEXT("Giant Slayer"),      DHStat::BossKills,       1 },
		{ TEXT("Bossjaeger"),     TEXT("Besiege 10 Bosse"),                           TEXT("Boss Hunter"),       DHStat::BossKills,       10 },
		{ TEXT("Erste Nacht"),    TEXT("Ueberlebe eine Nacht"),                       TEXT("First Night"),       DHStat::Nights,          1 },
		{ TEXT("Eine Woche"),     TEXT("Ueberlebe 7 Naechte in einem Spiel"),         TEXT("One Week"),          DHStat::BestNights,      7 },
		{ TEXT("Veteran"),        TEXT("Ueberlebe 14 Naechte in einem Spiel"),        TEXT("Veteran"),           DHStat::BestNights,      14 },
		{ TEXT("Legende"),        TEXT("Ueberlebe 30 Naechte in einem Spiel"),        TEXT("Legend"),            DHStat::BestNights,      30 },
		{ TEXT("Hart im Nehmen"), TEXT("Ueberlebe 5 Naechte auf Schwer oder Albtraum"), TEXT("Tough as Nails"),  DHStat::HardNights,      5 },
		{ TEXT("Albtraum"),       TEXT("Ueberlebe eine Nacht auf Albtraum"),          TEXT("Nightmare"),         DHStat::NightmareNights, 1 },
		{ TEXT("Pluenderer"),     TEXT("Durchsuche 500 Kisten"),                      TEXT("Scavenger"),         DHStat::Looted,          500 },
		{ TEXT("Baumeister"),     TEXT("Baue 100 Teile"),                             TEXT("Builder"),           DHStat::Built,           100 },
		{ TEXT("Handwerker"),     TEXT("Stelle 50 Dinge her"),                        TEXT("Crafter"),           DHStat::Crafted,         50 },
		{ TEXT("Ausdauer"),       TEXT("Spiele 5 Stunden"),                           TEXT("Dedicated"),         DHStat::PlaySeconds,     5 * 3600 },
		// new ones go at the end: the saved bits follow this order
		{ TEXT("Massaker"),       TEXT("Toete 200 Infizierte in einer Nacht"),        TEXT("Massacre"),          DHStat::BestNightKills,  200 },
	};
	static_assert(UE_ARRAY_COUNT(Achievements) <= 32, "one bit per achievement");
}

FDHStats& FDHStats::Get()
{
	static FDHStats Stats;
	if (!Stats.bLoaded)
	{
		Stats.Load();
	}
	return Stats;
}

void FDHStats::Load()
{
	bLoaded = true;
	for (int32 i = 0; i < DHStat::Count; ++i)
	{
		GConfig->GetInt64(StatsSection, StatKeys[i], Values[i], GGameUserSettingsIni);
		Values[i] = FMath::Max<int64>(Values[i], 0);
	}
	int32 Bits = 0;
	GConfig->GetInt(StatsSection, TEXT("Achievements"), Bits, GGameUserSettingsIni);
	Unlocked = (uint32)Bits;
	// runs from before the stats existed: the record night is the best run so far
	Values[DHStat::BestNights] = FMath::Max<int64>(Values[DHStat::BestNights], FDHUserSettings::Get().BestNight - 1);
	// goals met earlier (or new achievements) count as done without an announcement
	if (CheckUnlocks().Num() > 0)
	{
		bDirty = true;
	}
}

void FDHStats::Save()
{
	for (int32 i = 0; i < DHStat::Count; ++i)
	{
		GConfig->SetString(StatsSection, StatKeys[i], *LexToString(Values[i]), GGameUserSettingsIni);
	}
	GConfig->SetInt(StatsSection, TEXT("Achievements"), (int32)Unlocked, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	bDirty = false;
}

TArray<int32> FDHStats::Add(DHStat::Type Stat, int64 Amount)
{
	if (Stat >= DHStat::Count || Amount <= 0)
	{
		return {};
	}
	if (Stat == DHStat::BestNights || Stat == DHStat::BestNightKills)
	{
		if (Amount <= Values[Stat])
		{
			return {};
		}
		Values[Stat] = Amount;
	}
	else
	{
		Values[Stat] += Amount;
	}
	bDirty = true;
	return CheckUnlocks();
}

TArray<int32> FDHStats::CheckUnlocks()
{
	TArray<int32> New;
	for (int32 i = 0; i < NumAchievements(); ++i)
	{
		if (!IsUnlocked(i) && Values[Achievements[i].Stat] >= Achievements[i].Goal)
		{
			Unlocked |= 1u << i;
			New.Add(i);
		}
	}
	return New;
}

int32 FDHStats::NumUnlocked() const
{
	return FMath::CountBits(Unlocked);
}

int32 FDHStats::NumAchievements()
{
	return UE_ARRAY_COUNT(Achievements);
}

const FDHAchievementDef& FDHStats::GetAchievement(int32 Index)
{
	return Achievements[FMath::Clamp(Index, 0, NumAchievements() - 1)];
}

bool FDHStats::IsRecording()
{
	static const bool bRecording = []()
	{
		const TCHAR* Cmd = FCommandLine::Get();
		const bool bTest = FCString::Stristr(Cmd, TEXT("DHSeq=")) || FCString::Stristr(Cmd, TEXT("DHTest="));
		return !bTest || FParse::Param(Cmd, TEXT("DHStatsTest"));
	}();
	return bRecording;
}
