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

	// what ADHCharacter::GiveStarterKit hands out, in the menu's words
	const FDHKitDef Kits[DHKit::Count] = {
		{ TEXT("Ueberlebender"), TEXT("Pistole mit 16 Schuss, Granate, Verband, Essen, Wasser, 4 Holz, 2 Schrott"),
			TEXT(""), TEXT("Survivor"), DHStat::Kills, 0 },
		{ TEXT("Sanitaeter"), TEXT("Pistole mit 16 Schuss, Medikit, 3 Verbaende, Antibiotika, je 2 Essen und Wasser"),
			TEXT("Ueberlebe insgesamt 3 Naechte"), TEXT("Medic"), DHStat::Nights, 3 },
		{ TEXT("Bastler"), TEXT("Pistole mit 16 Schuss, 14 Holz, 8 Schrott, 2 Elektronik, Claymore, Verband, Essen, Wasser"),
			TEXT("Baue 30 Teile"), TEXT("Tinkerer"), DHStat::Built, 30 },
		{ TEXT("Schlaeger"), TEXT("Feueraxt, Pistole mit 16 Schuss, halbe Schutzweste, 2 Verbaende, Essen, Wasser"),
			TEXT("30 Kills im Nahkampf"), TEXT("Brawler"), DHStat::MeleeKills, 30 },
		{ TEXT("Jaeger"), TEXT("R700 mit Zielfernrohr und 10 Schuss, Pistole mit 16 Schuss, Messer, Verband, Essen, Wasser"),
			TEXT("150 Kills mit Kopfschuss"), TEXT("Hunter"), DHStat::Headshots, 150 },
		{ TEXT("Sprengmeister"), TEXT("Pistole mit 16 Schuss, 3 Granaten, 2 Molotows, 2 Claymores, Verband, Essen, Wasser"),
			TEXT("50 Kills mit Explosionen"), TEXT("Demolitionist"), DHStat::BlastKills, 50 },
		{ TEXT("Soldat"), TEXT("M4A4 mit Red Dot und 60 Schuss, Pistole mit 16 Schuss, halbe Schutzweste, Granate, Verband, Essen, Wasser"),
			TEXT("Besiege einen Boss"), TEXT("Soldier"), DHStat::BossKills, 1 },
	};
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
	// "night:kills:score:kit:difficulty:unixtime:cause:causename:daily;..." newest first (older runs have 6 or 8 fields;
	// the name may be empty, so empty fields stay)
	FString RunText;
	GConfig->GetString(StatsSection, TEXT("Runs"), RunText, GGameUserSettingsIni);
	TArray<FString> Entries;
	RunText.ParseIntoArray(Entries, TEXT(";"));
	Runs.Reset();
	for (const FString& Entry : Entries)
	{
		TArray<FString> F;
		Entry.ParseIntoArray(F, TEXT(":"), false);
		if (F.Num() >= 6 && Runs.Num() < MaxRuns)
		{
			FDHRunRecord Run;
			Run.Night = FMath::Max(1, FCString::Atoi(*F[0]));
			Run.Kills = FMath::Max(0, FCString::Atoi(*F[1]));
			Run.Score = FMath::Max(0, FCString::Atoi(*F[2]));
			Run.Kit = (uint8)FMath::Clamp(FCString::Atoi(*F[3]), 0, DHKit::Count - 1);
			Run.Difficulty = (uint8)FMath::Clamp(FCString::Atoi(*F[4]), 0, 3);
			Run.When = FDateTime::FromUnixTimestamp(FCString::Atoi64(*F[5]));
			if (F.Num() >= 7)
			{
				Run.Cause = (uint8)FMath::Clamp(FCString::Atoi(*F[6]), 0, 255);
			}
			if (F.Num() >= 8)
			{
				Run.CauseName = F[7];
			}
			if (F.Num() >= 9)
			{
				Run.DailyDate = FMath::Max(0, FCString::Atoi(*F[8]));
			}
			Runs.Add(Run);
		}
	}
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
	TArray<FString> Entries;
	for (const FDHRunRecord& Run : Runs)
	{
		// a player's name could hold the separators
		const FString Name = Run.CauseName.Replace(TEXT(":"), TEXT(" ")).Replace(TEXT(";"), TEXT(" ")).TrimStartAndEnd();
		Entries.Add(FString::Printf(TEXT("%d:%d:%d:%d:%d:%lld:%d:%s:%d"), Run.Night, Run.Kills, Run.Score, Run.Kit, Run.Difficulty, Run.When.ToUnixTimestamp(), Run.Cause, *Name, Run.DailyDate));
	}
	GConfig->SetString(StatsSection, TEXT("Runs"), *FString::Join(Entries, TEXT(";")), GGameUserSettingsIni);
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

void FDHStats::AddRun(const FDHRunRecord& Run)
{
	Runs.Insert(Run, 0);
	if (Runs.Num() > MaxRuns)
	{
		Runs.SetNum(MaxRuns);
	}
	Save();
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

const FDHKitDef& FDHStats::GetKit(int32 Kit)
{
	return Kits[FMath::Clamp(Kit, 0, DHKit::Count - 1)];
}

bool FDHStats::IsKitUnlocked(int32 Kit) const
{
	return Kit >= 0 && Kit < DHKit::Count && Values[Kits[Kit].Stat] >= Kits[Kit].Goal;
}

uint32 FDHStats::KitBits() const
{
	uint32 Bits = 0;
	for (int32 i = 0; i < DHKit::Count; ++i)
	{
		Bits |= IsKitUnlocked(i) ? 1u << i : 0u;
	}
	return Bits;
}

int32 FDHStats::ResolveKit(int32 Wanted) const
{
	int32 Forced = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("DHKit="), Forced))
	{
		return FMath::Clamp(Forced, 0, DHKit::Count - 1);
	}
	return IsKitUnlocked(Wanted) ? Wanted : DHKit::Survivor;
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
