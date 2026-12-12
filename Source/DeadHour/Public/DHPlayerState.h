#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "DHTypes.h"
#include "DHPlayerState.generated.h"

/**
 * Score and progression of one survivor. Survives respawns (multiplayer), so perks and cash stay.
 *   Cash - earned from kills, airdrops and surviving nights, spent at the trader
 *   XP   - every kill; each level up offers three random perks to pick from
 */
UCLASS()
class DEADHOUR_API ADHPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ADHPlayerState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly) int32 PlayerKills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ZombieKills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Deaths = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 NightsSurvived = 0;

	UPROPERTY(Replicated, BlueprintReadOnly) int32 Cash = 0;
	/** DHKit this run started with (the stats page's run list shows it). */
	UPROPERTY(Replicated, BlueprintReadOnly) uint8 StarterKit = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 TotalScore = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 XP = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Level = 1;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Headshots = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 BossKills = 0;
	/** Level ups not spent on a perk yet. */
	UPROPERTY(Replicated, BlueprintReadOnly) int32 PerkPoints = 0;
	/** Level of every EDHPerk (index = perk). */
	UPROPERTY(Replicated) TArray<uint8> PerkLevels;
	/** The three perks offered for the next pick (EDHPerk values). */
	UPROPERTY(Replicated) TArray<uint8> PerkOffer;
	/** Wants to skip ahead to dusk / the horde. */
	UPROPERTY(Replicated, BlueprintReadOnly) bool bReady = false;
	/** Second Wind used this night. */
	bool bSecondWindUsed = false;
	/** Today's three contracts. */
	UPROPERTY(Replicated) TArray<FDHContract> Contracts;
	/** Server: the bed this survivor sleeps in (respawn point). */
	TWeakObjectPtr<AActor> SpawnBed;

	int32 GetPerk(EDHPerk Perk) const { return PerkLevels.IsValidIndex((int32)Perk) ? PerkLevels[(int32)Perk] : 0; }
	float XPProgress() const { return FMath::Clamp((float)XP / DHData::XPForLevel(Level), 0.f, 1.f); }

	// ---- server ----
	/** Adds cash (Bounty Hunter applies when bBounty) and returns what was added. */
	int32 AddCash(int32 Amount, bool bBounty = false);
	/** Adds XP and score, levels up and rolls perk offers. */
	void AddXP(int32 Amount);
	/** Takes Index (0..2) of the current offer. */
	bool ChoosePerk(int32 Index);
	void RollPerkOffer();
	/** New contracts for the day; Weapons are the guns the survivor carries (for weapon contracts). */
	void RollContracts(int32 Day, const TArray<EDHWeaponId>& Weapons);
	/** Counts toward every open contract of this kind; pays out the ones that complete. */
	void ProgressContract(EDHContractKind Kind, uint8 Param = 0, int32 Amount = 1);
};
