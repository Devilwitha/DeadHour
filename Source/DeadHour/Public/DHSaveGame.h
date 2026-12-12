#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "DHTypes.h"
#include "DHSaveGame.generated.h"

class ADHCharacter;
class ADHPlayerState;

/** One built piece of the base. */
USTRUCT()
struct FDHSavedPiece
{
	GENERATED_BODY()

	UPROPERTY() EDHBuildPiece Piece = EDHBuildPiece::WoodWall;
	UPROPERTY() FTransform Xform;
	UPROPERTY() float Health = 0.f;
	UPROPERTY() float HealthScale = 1.f;
	UPROPERTY() int32 Ammo = 0;
	UPROPERTY() bool bOn = false;
	UPROPERTY() float Store = 0.f;
	UPROPERTY() TArray<FDHCropSlot> Crops;
	UPROPERTY() TArray<float> CropGrowth;
	UPROPERTY() TArray<float> CropWater;
	UPROPERTY() TArray<FDHItemStack> Stash;
	/** The survivor's respawn bed. */
	UPROPERTY() bool bBed = false;
};

/** A container of the city that was looted (it stays empty until the next morning). */
USTRUCT()
struct FDHSavedContainer
{
	GENERATED_BODY()

	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() EDHContainer Kind = EDHContainer::Crate;
};

/**
 * The solo run, so closing the game (or Android killing it in the background) does not end it.
 * Saved every half minute, at sunrise, at midnight (a checkpoint just before the horde) and when the
 * game goes to the background or back to the main menu. Dying deletes it: the run is over.
 */
UCLASS()
class DEADHOUR_API UDHSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 CurrentVersion = 1;

	UPROPERTY() int32 Version = 0;
	UPROPERTY() FDateTime SavedAt;

	// ---- world ----
	UPROPERTY() int32 Seed = 0;
	/** A daily run: the day it belongs to (YYYYMMDD), else 0. */
	UPROPERTY() int32 DailyDate = 0;
	UPROPERTY() float TimeOfDay = 9.f;
	UPROPERTY() int32 DayNumber = 1;
	UPROPERTY() EDHNightEvent NightEvent = EDHNightEvent::None;
	/** Dusk: the sides the horde comes from (ADHGameState::HordeYaws). */
	UPROPERTY() TArray<float> HordeYaws;
	UPROPERTY() EDHWeather Weather = EDHWeather::Clear;
	UPROPERTY() EDHDifficulty Difficulty = EDHDifficulty::Normal;
	/** Hour today's supply drop comes down, -1 = already came. */
	UPROPERTY() float AirdropHour = -1.f;
	UPROPERTY() TArray<FDHSavedPiece> Pieces;
	/** Workbenches the survivor built. */
	UPROPERTY() TArray<FTransform> Workbenches;
	/** Only the looted ones: the rest are restocked with fresh loot anyway. */
	UPROPERTY() TArray<FDHSavedContainer> Looted;

	// ---- survivor ----
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() FRotator View = FRotator::ZeroRotator;
	UPROPERTY() TArray<EDHWeaponId> Slots;
	UPROPERTY() TArray<int32> MagAmmo;
	UPROPERTY() TArray<FDHWeaponMods> Mods;
	UPROPERTY() uint8 ActiveSlot = 0;
	UPROPERTY() EDHItem MeleeItem = EDHItem::None;
	UPROPERTY() TArray<FDHItemStack> Items;
	UPROPERTY() float Health = 100.f;
	UPROPERTY() float Hunger = 100.f;
	UPROPERTY() float Thirst = 100.f;
	UPROPERTY() float Stamina = 100.f;
	UPROPERTY() float Armor = 0.f;
	UPROPERTY() bool bBleeding = false;
	UPROPERTY() bool bInfected = false;

	// ---- progress ----
	UPROPERTY() int32 PlayerKills = 0;
	UPROPERTY() int32 ZombieKills = 0;
	UPROPERTY() int32 Deaths = 0;
	UPROPERTY() int32 NightsSurvived = 0;
	UPROPERTY() int32 Cash = 0;
	UPROPERTY() uint8 StarterKit = 0;
	UPROPERTY() int32 TotalScore = 0;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 Headshots = 0;
	UPROPERTY() int32 BossKills = 0;
	UPROPERTY() int32 PerkPoints = 0;
	UPROPERTY() TArray<uint8> PerkLevels;
	UPROPERTY() TArray<uint8> PerkOffer;
	UPROPERTY() TArray<FDHContract> Contracts;
	UPROPERTY() bool bSecondWindUsed = false;

	/** Reads the survivor, their progress, the base and the city's containers. */
	void CaptureWorld(UWorld* World, const ADHCharacter* Char);
	/** Puts the survivor back where they were with everything they had, and rebuilds their base. */
	void ApplySurvivor(ADHCharacter* Char) const;
	/** Empties the containers that were looted (call once the city's loot has spawned). */
	void ApplyContainers(UWorld* World) const;

	/** The saved solo run (null when there is none or it is from an older version). */
	static UDHSaveGame* LoadRun();
	static bool HasRun();
	static void DeleteRun();
	bool WriteRun();
	/** Main menu line: "TAG 3  -  14:20". */
	static FText DescribeRun();
};
