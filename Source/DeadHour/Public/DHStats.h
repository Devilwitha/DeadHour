#pragma once

#include "CoreMinimal.h"

/** Lifetime numbers: every run on this device, solo and online. Shown on the stats page. */
namespace DHStat
{
	enum Type : uint8
	{
		Kills,
		Headshots,
		MeleeKills,
		BlastKills,
		BossKills,
		/** Nights survived, all runs together. */
		Nights,
		/** Most nights survived in one run (kept as a maximum, not added up). */
		BestNights,
		/** Nights survived on hard or nightmare. */
		HardNights,
		NightmareNights,
		Deaths,
		Looted,
		Built,
		Crafted,
		PlaySeconds,
		/** Most infected killed from the horde's start to dawn (kept as a maximum). */
		BestNightKills,
		Count
	};

	/** Flags of ADHPlayerController::ClientKill. */
	enum KillFlag : uint8
	{
		Head = 1,
		Melee = 2,
		Blast = 4,
		Boss = 8,
	};
}

/** Starting kits: a new run begins with the one picked in the menu, the others unlock with the lifetime numbers. */
namespace DHKit
{
	enum Type : uint8 { Survivor, Medic, Builder, Brawler, Hunter, Demolition, Soldier, Count };
}

struct FDHKitDef
{
	/** Menu (German, ASCII umlauts). */
	const TCHAR* Name;
	const TCHAR* Contents;
	/** What unlocks it (the survivor's is there from the start). */
	const TCHAR* Unlock;
	/** HUD announcement. */
	const TCHAR* NameEn;
	DHStat::Type Stat;
	int64 Goal;
};

struct FDHAchievementDef
{
	/** Menu (German, ASCII umlauts). */
	const TCHAR* Name;
	const TCHAR* Info;
	/** HUD announcement. */
	const TCHAR* NameEn;
	DHStat::Type Stat;
	int64 Goal;
};

/** A finished solo run; the stats page lists the last ones. */
struct FDHRunRecord
{
	int32 Night = 1;
	int32 Kills = 0;
	int32 Score = 0;
	uint8 Kit = 0;
	uint8 Difficulty = 1;
	FDateTime When;
	/** EDHDeathCause and the name that goes with it (the kind of infected, a player ...). */
	uint8 Cause = 0;
	FString CauseName;
	/** A daily run: its day (YYYYMMDD), else 0. */
	int32 DailyDate = 0;
};

/** Lifetime stats and achievements, kept in GameUserSettings.ini ([DeadHour.Stats]). */
struct DEADHOUR_API FDHStats
{
	int64 Values[DHStat::Count] = {};
	/** One bit per achievement that is done. */
	uint32 Unlocked = 0;
	/** Finished solo runs, newest first. */
	TArray<FDHRunRecord> Runs;
	static constexpr int32 MaxRuns = 8;
	/** Game over in solo: the run goes on top of the list (saved right away). */
	void AddRun(const FDHRunRecord& Run);

	/** Loads on first use. */
	static FDHStats& Get();
	void Load();
	void Save();
	void SaveIfDirty()
	{
		if (bDirty)
		{
			Save();
		}
	}
	/** Adds Amount (BestNights, BestNightKills: raises it to Amount) and returns the achievements this completed. */
	TArray<int32> Add(DHStat::Type Stat, int64 Amount);
	int64 Value(DHStat::Type Stat) const { return Values[Stat]; }
	bool IsUnlocked(int32 Index) const { return ((Unlocked >> Index) & 1u) != 0; }
	int32 NumUnlocked() const;

	static int32 NumAchievements();
	static const FDHAchievementDef& GetAchievement(int32 Index);

	static const FDHKitDef& GetKit(int32 Kit);
	bool IsKitUnlocked(int32 Kit) const;
	/** One bit per unlocked kit. */
	uint32 KitBits() const;
	int32 NumKitsUnlocked() const { return FMath::CountBits(KitBits()); }
	/** The kit a new run starts with: Wanted if it is unlocked, else the survivor's (tests: -DHKit=n, locked or not). */
	int32 ResolveKit(int32 Wanted) const;
	/** Test runs (-DHTest / -DHSeq) leave the numbers alone unless started with -DHStatsTest. */
	static bool IsRecording();

private:
	/** Marks achievements whose goal is met as done; returns the new ones. */
	TArray<int32> CheckUnlocks();
	bool bLoaded = false;
	bool bDirty = false;
};
