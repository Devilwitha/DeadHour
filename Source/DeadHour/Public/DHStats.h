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

/** Lifetime stats and achievements, kept in GameUserSettings.ini ([DeadHour.Stats]). */
struct DEADHOUR_API FDHStats
{
	int64 Values[DHStat::Count] = {};
	/** One bit per achievement that is done. */
	uint32 Unlocked = 0;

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
	/** Test runs (-DHTest / -DHSeq) leave the numbers alone unless started with -DHStatsTest. */
	static bool IsRecording();

private:
	/** Marks achievements whose goal is met as done; returns the new ones. */
	TArray<int32> CheckUnlocks();
	bool bLoaded = false;
	bool bDirty = false;
};
