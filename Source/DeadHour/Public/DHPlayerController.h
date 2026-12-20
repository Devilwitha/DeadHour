#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "DHMenu.h"
#include "DHPlayerController.generated.h"

class UTouchInterface;

USTRUCT()
struct FDHMessage
{
	GENERATED_BODY()
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Time = 0.f;
};

/** "+$25 +10 XP" popping up next to the crosshair after a kill. */
USTRUCT()
struct FDHRewardPop
{
	GENERATED_BODY()
	FString Text;
	FLinearColor Color = FLinearColor::White;
	float Time = 0.f;
};

UCLASS()
class DEADHOUR_API ADHPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void SetupInputComponent() override;
	virtual void BeginPlay() override;

	UFUNCTION(Client, Reliable) void ClientNotify(const FString& Text, FLinearColor Color);
	/** A shot or swing of ours hit a body: hit marker, sounds, and a damage number at At (Damage = what it took). */
	UFUNCTION(Client, Unreliable) void ClientHitMarker(bool bKill, bool bHead, float Damage, FVector_NetQuantize At);
	/** From: where the hit came from (zero: no direction, like bleeding or a fall). */
	UFUNCTION(Client, Unreliable) void ClientDamaged(float Amount, FVector_NetQuantize From);

	void PushMessage(const FString& Text, const FLinearColor& Color);

	// ---------------- Progression / loop ----------------
	UFUNCTION(Client, Reliable) void ClientLevelUp(int32 NewLevel);
	UFUNCTION(Client, Unreliable) void ClientPickup(const FString& Text, FLinearColor Color);
	UFUNCTION(Client, Unreliable) void ClientReward(int32 Cash, int32 XP, bool bHead);
	UFUNCTION(Client, Reliable) void ClientContractDone(const FString& Text, int32 Cash, int32 XP);
	/** Solo run is over: stats screen, best run saved. */
	UFUNCTION(Client, Reliable) void ClientGameOver(uint8 Cause, const FString& CauseName);
	/** Game over: EDHDeathCause and the name that goes with it. */
	uint8 DeathCause = 0;
	FString DeathCauseName;
	/** "killed by a Brute", "bled out" ... (feed, English). */
	static FString DeathCauseText(uint8 Cause, const FString& Name);
	/** Lifetime stats (DHStat::Type) on the player's own device. */
	UFUNCTION(Client, Reliable) void ClientStat(uint8 Stat, int32 Amount);
	/** A kill for the lifetime stats (DHStat::KillFlag bits). */
	UFUNCTION(Client, Reliable) void ClientKill(uint8 Flags);
	/** Local: counts a lifetime stat and announces achievements it completes. */
	void RecordStat(uint8 Stat, int64 Amount);
	UFUNCTION(Server, Reliable) void ServerChoosePerk(int32 Index);
	UFUNCTION(Server, Reliable) void ServerBuy(int32 Index);
	UFUNCTION(Server, Reliable) void ServerSetReady(bool bReady);
	/** Local: big centered title (called by the game state on every machine). */
	void ShowBanner(const FString& Title, const FString& Subtitle, const FLinearColor& Color);
	/** Why a shop entry can't be bought right now (empty = can buy). */
	FString ShopBlockReason(int32 Index) const;

	UPROPERTY() TArray<FDHRewardPop> Pops;
	FString BannerTitle;
	FString BannerSub;
	FLinearColor BannerColor = FLinearColor::White;
	float BannerTime = -100.f;
	FString StreakText;
	float StreakTime = -100.f;
	int32 KillStreak = 0;
	float LastKillTime = -100.f;
	/** Best run before this one ended (for "new record" on the game over screen). */
	int32 PrevBestNight = 0;
	/** Last Stand ended: the best wave before it. */
	bool bFinishedWaves = false;
	int32 PrevBestWave = 0;
	/** Game over of a daily run: its day and the best of that day before it. */
	int32 FinishedDaily = 0;
	int32 PrevDailyBestNight = 0;
	int32 PrevDailyBestScore = 0;
	int32 PrevBestScore = 0;
	/** FDHStats::KitBits when this world began (game over names the kits unlocked since). */
	uint32 RunStartKits = 0;
	virtual void PlayerTick(float DeltaTime) override;

	// ---------------- Menus ----------------
	void OpenMenu(EDHMenuPage Page);
	void CloseMenu();
	/** Settings > Touch > BUTTONS ANORDNEN: the menu steps aside for the HUD's layout editor (the move stick too, the
	 *  editor draws it), until DONE or Back bring the menu back. */
	void BeginTouchLayoutEdit();
	void EndTouchLayoutEdit();
	bool IsTouchLayoutEditing() const { return bLayoutEditing; }
	bool IsMenuOpen() const { return Menu.IsValid(); }
	bool IsMainMenuOpen() const;
	/** Esc / Start: closes the weapon editor, otherwise toggles the pause menu. */
	void PausePressed();
	void MenuSolo();
	void MenuHost();
	void MenuJoin(const FString& Address);
	void MenuMainMenu();
	/** Fresh solo run without the main menu. */
	void MenuRestart();
	/** Main menu: continue the saved solo run. */
	void MenuContinue();
	/** Today's daily run (replaces a saved run). */
	void MenuDaily();
	/** Last Stand: the wave mode in the walled arena (leaves a saved run alone); Map: its floor plan (DHArenaMap). */
	void MenuWaves(uint8 Map);
	/** Last Stand as a LAN host: friends join with BEITRETEN and the host's address (it shows on the HUD). */
	void MenuWavesHost(uint8 Map);
	/** A campaign from this chapter on, alone or as a LAN host. */
	void MenuCampaign(uint8 Campaign, uint8 Chapter, bool bHost);
	/** A campaign was played through to its rescue: remembered on this device. */
	UFUNCTION(Client, Reliable) void ClientCampaignDone(uint8 Campaign);
	/** Game over in Last Stand: once more. Solo starts over; a host takes everyone along to a fresh yard; a client
	 *  waits for the host (false: nothing happens here). */
	bool MenuWavesAgain();
	/** Last Stand, game over, joined a host: the host decides whether it goes on. */
	bool IsWaitingForHost() const;
	/** Floor plan of the arena in this world (DHArenaMap; the first one when there is none). */
	uint8 CurrentArenaMap() const;
	/** Main menu: difficulty of a new run, applied to the fresh city behind the menu. */
	void MenuSetDifficulty(int32 Level);
	/** DHKit this player starts a run with: the menu's pick (if unlocked) for a local player, the join URL's for a
	 *  remote one. */
	uint8 GetStarterKit() const;
	/** Server: the kit a remote player asked for when joining. */
	uint8 JoinKit = 0;
	void MenuQuit();
	/** Pushes sensitivity / FOV / invert from the settings to the pawn. */
	void ApplyUserSettings();
	/** Menu music over the main menu and the game over screen: starts, fades out or follows the music volume. */
	void UpdateMenuMusic();
	virtual void OnPossess(APawn* InPawn) override;
	virtual void AcknowledgePossession(APawn* P) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Console command: "Host" starts a listen server on the current map. */
	UFUNCTION(Exec) void Host();
	/** Console command: "Join 192.168.0.10" */
	UFUNCTION(Exec) void Join(const FString& Address);
	/** Dev console command (not in Shipping): scrap, wood and a rifle, then teleports you to the nearest workbench and opens the weapon editor. */
	UFUNCTION(Exec) void DHBench();
	UFUNCTION(Server, Reliable) void ServerCheatBench();
	UFUNCTION(Client, Reliable) void ClientOpenWeaponEditor();
	/** Dev console command: "DHTest Sniper,scope,ads,fire" - weapon, attachments and an aim/fire sequence for screenshots. */
	UFUNCTION(Exec) void DHTest(const FString& Spec);
	UFUNCTION(Server, Reliable) void ServerCheatTest(const FString& Spec);

	UPROPERTY() TArray<FDHMessage> Messages;
	float HitMarkerTime = -10.f;
	/** Damage numbers rising from hits (FDHUserSettings::bDamageNumbers). Quick hits on the same spot add up. */
	struct FDHDamageNumber
	{
		FVector At = FVector::ZeroVector;
		float Amount = 0.f;
		float Time = 0.f;
		/** Sideways nudge in HUD units, so numbers from one burst do not sit on top of each other. */
		float Nudge = 0.f;
		bool bHead = false;
		bool bKill = false;
	};
	TArray<FDHDamageNumber> DamageNumbers;
	bool bHitKill = false;
	bool bHitHead = false;
	float DamageFlashTime = -10.f;
	float DamageFlashAmount = 0.f;
	float NextHurtSoundTime = 0.f;
	/** Last hit with a direction: the HUD points at it for a moment. */
	FVector DamageFrom = FVector::ZeroVector;
	float DamageFromTime = -10.f;

	/** Night report: what this player did from the horde's start to dawn, shown under the dawn banner for a while. */
	struct FDHNightReport
	{
		int32 Night = 0;
		int32 Kills = 0;
		int32 Headshots = 0;
		int32 Bosses = 0;
		int32 Damage = 0;
		int32 Cash = 0;
		int32 Score = 0;
		/** More kills than in any night before (lifetime stats). */
		bool bBest = false;
	};
	FDHNightReport NightReport;
	/** When the report came up (game time). */
	float NightReportTime = -100.f;

	/** Touch device, and no gamepad in use right now. */
	bool ShouldShowTouchControls() const;
	/** A finger is on this touch button right now (HUD draws it pressed). */
	bool IsTouchActionHeld(FName Action) const;

protected:
	void OnTouchPressed(ETouchIndex::Type FingerIndex, FVector Location);
	void OnTouchReleased(ETouchIndex::Type FingerIndex, FVector Location);
	void OnTouchMoved(ETouchIndex::Type FingerIndex, FVector Location);
	void DispatchTouchAction(FName Action, bool bPressed);
	/** Lets go of every finger (menus take over the screen). */
	void ReleaseTouches();
	/** Releases the buttons of last frame's quick taps. */
	void FlushDeferredReleases();
	/** Move stick bottom left; rebuilt when the screen size or the button size changes. */
	void UpdateTouchInterface();
	/** Touch: start sprinting when the move stick is pushed all the way forward. */
	void TickAutoSprint(float DeltaTime);

	TMap<int32, FName> ActiveTouches;
	/** Frame each finger went down on its button. */
	TMap<int32, uint64> TouchDownFrames;
	/** Buttons let go in the frame they were pressed: released next frame, so the press reaches the game (jump, trigger). */
	TArray<FName> DeferredReleases;
	/** Fingers that turn the camera and where each was last: swipes on the right side and the fingers on FIRE and ADS.
	 *  Any number at once, so you can keep firing with one finger and aim with another (or drag FIRE itself). */
	TMap<int32, FVector2D> LookFingers;
	float AutoSprintHold = 0.f;
	/** Auto sprint may start: cleared when something else ends a sprint with the stick still forward, set again when the stick eases off. */
	bool bAutoSprintArmed = true;
	bool bAutoSprintWasOn = false;
	/** Time of the last FIRE, NADE or MELEE touch: auto sprint waits while you fight. */
	float LastCombatTouchTime = -100.f;
	UPROPERTY() TObjectPtr<UTouchInterface> TouchStick;
	FIntPoint TouchStickViewport = FIntPoint::ZeroValue;
	/** Phones: the viewport last frame, to notice a foldable opening or closing (see PlayerTick). */
	FIntPoint LastViewport = FIntPoint::ZeroValue;
	/** Play time not yet added to the lifetime stats, and when they were last written. */
	float PlayTimeAccum = 0.f;
	float LastStatsSave = 0.f;
	float TouchStickScale = 0.f;
	float TouchStickOpacity = 0.f;
	/** Night report: the phase seen last frame (255 = none yet), the player's numbers when the horde came, the
	 *  damage taken since, and when the dawn report is due (2 s after dawn: the dawn reward has reached the player
	 *  state, and the last kill's streak and reward pops are gone). */
	void TickNightReport();
	uint8 LastPhase = 255;
	bool bNightTracked = false;
	int32 NightStartKills = 0;
	int32 NightStartHeads = 0;
	int32 NightStartBosses = 0;
	int32 NightStartCash = 0;
	int32 NightStartScore = 0;
	float NightDamage = 0.f;
	float NightReportDue = -1.f;
	/** FDHUserSettings::TouchLayoutStamp the move stick was built with. */
	int32 TouchStickLayout = -1;
	bool bLayoutEditing = false;
	int32 CheatRetries = 0;
	FTimerHandle CheatTimer;
	FString TestSpec;
	void RunClientTest();
	/** "-DHSeq": test specs run one after another, each followed by a screenshot. */
	TArray<FString> SeqSteps;
	int32 SeqIndex = 0;
	FTimerHandle SeqTimer;
	void RunSeqStep();
	bool bShowTouch = false;
	/** Touch controls on screen this frame (a gamepad hides them). */
	bool bTouchShown = false;
	TSharedPtr<SDHMenu> Menu;
	TSharedPtr<SWidget> MenuContainer;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> MenuMusicComp;
	bool bMenuMusicFading = false;
	void OnMenuMusicFinished(UAudioComponent* Comp);
	/** Phones: leaving the app (a call, the notification shade) pauses the solo game. */
	void OnAppDeactivate();
	FDelegateHandle DeactivateHandle;
};
