#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DHTypes.h"
#include "DHCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class UDHSurvivalComponent;
class UDHInventoryComponent;
class ADHLootContainer;
class ADHWorkbench;
class ADHTrader;
class ADHBuildable;
class ADHArenaStation;
class ADHArenaBreach;
class ADHPlayerState;
class UDHFPAnimInstance;
class UNiagaraSystem;
class USoundBase;

/** Small sounds everyone near a survivor hears (ADHCharacter::MulticastFoley). */
namespace DHFoley
{
	enum : uint8 { Eat, Drink, Medical, Drop, Attach, Detach };
}

/**
 * First person survivor.
 * Gunplay: fast ADS, hip-fire bloom, vertical recoil with partial recovery, sprint-out delay,
 * slide, hit markers, headshots - the "CoD feel".
 * Survival: vitals, inventory, looting, base building.
 */
UCLASS()
class DEADHOUR_API ADHCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ADHCharacter();

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	// ---------------- Components ----------------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DH") UCameraComponent* Camera;
	UPROPERTY(VisibleAnywhere, Category = "DH") USceneComponent* WeaponRoot;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* GunBody;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* GunBarrel;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* GunMag;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* GunSight;
	UPROPERTY(VisibleAnywhere, Category = "DH") UPointLightComponent* MuzzleLight;
	UPROPERTY(VisibleAnywhere, Category = "DH") USpotLightComponent* Flashlight;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* BodyMesh;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* HeadMesh;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* ThirdPersonGun;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* BuildGhost;
	// Optional art from Project Settings > Dead Hour Assets
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* FPWeaponStatic;
	UPROPERTY(VisibleAnywhere, Category = "DH") USkeletalMeshComponent* FPWeaponSkeletal;
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* TPWeaponStatic;
	UPROPERTY(VisibleAnywhere, Category = "DH") USkeletalMeshComponent* TPWeaponSkeletal;
	/** First person arms holding the weapon (only the owner sees them). */
	UPROPERTY(VisibleAnywhere, Category = "DH") USkeletalMeshComponent* FPArms;
	/** Melee weapon in the first person hand while swinging it. */
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* FPMelee;
	/** Optic, muzzle and underbarrel attachments (first person / what others see). */
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* FPAttach[3];
	UPROPERTY(VisibleAnywhere, Category = "DH") UStaticMeshComponent* TPAttach[3];
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DH") UDHSurvivalComponent* Survival;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DH") UDHInventoryComponent* Inventory;

	// ---------------- Replicated state ----------------
	UPROPERTY(ReplicatedUsing = OnRep_Weapons) EDHWeaponId Slots[2];
	UPROPERTY(Replicated) int32 MagAmmo[2];
	/** Workbench attachments per weapon slot. */
	UPROPERTY(ReplicatedUsing = OnRep_Weapons) FDHWeaponMods Mods[2];
	UPROPERTY(ReplicatedUsing = OnRep_Weapons) uint8 ActiveSlot = 0;
	UPROPERTY(Replicated) bool bReloading = false;
	UPROPERTY(Replicated) bool bSprinting = false;
	UPROPERTY(Replicated) bool bAiming = false;
	UPROPERTY(ReplicatedUsing = OnRep_Flashlight) bool bFlashlightOn = false;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	/** Equipped melee weapon (stays in the inventory), None = rifle butt. */
	UPROPERTY(Replicated) EDHItem MeleeItem = EDHItem::None;
	/** Server: what hit this survivor last (EDHDeathCause, the name of whoever did it) and when; Die turns it into
	 *  the cause of death the feed and the game over screen name. */
	uint8 LastHitCause = 0;
	FString LastHitName;
	float LastHitTime = -100.f;
	uint8 DeathCause = 0;
	FString DeathCauseName;
	/** Server: cut / stagger of the melee hit being dealt (the infected read them in TakeDamage). */
	float LastMeleeCut = 1.f;
	float LastMeleeStagger = 0.25f;

	// ---------------- Tuning ----------------
	UPROPERTY(EditAnywhere, Category = "DH|Movement") float WalkSpeed = 430.f;
	UPROPERTY(EditAnywhere, Category = "DH|Movement") float SprintSpeed = 650.f;
	UPROPERTY(EditAnywhere, Category = "DH|Movement") float AimWalkSpeed = 270.f;
	UPROPERTY(EditAnywhere, Category = "DH|Input")    float MouseSensitivity = 1.0f;
	UPROPERTY(EditAnywhere, Category = "DH|Input")    float GamepadLookRate = 160.f;
	UPROPERTY(EditAnywhere, Category = "DH|Input")    bool bInvertMouseY = false;
	UPROPERTY(EditAnywhere, Category = "DH|Camera")   float HipFov = 90.f;
	/** Touch: degrees per screen height swiped (x100). */
	float TouchSensitivity = 1.f;
	/** Touch players get aim assist (friction over targets, snap on ADS). */
	bool bTouchAimAssist = false;
	/** Touch auto-fire (setting): the trigger pulls itself while the crosshair is on a living infected. */
	bool bTouchAutoFire = false;
	/** Auto-fire is on and the crosshair rests on an infected (the HUD tints the crosshair). */
	bool IsAutoFireOnTarget() const { return bTouchAutoFire && bAutoOnTarget; }
	/** Gamepad players get the same aim assist while they use the gamepad. */
	bool bGamepadAimAssist = false;
	/** Right stick speed multiplier (settings). */
	float GamepadSensitivity = 1.f;
	/** Gamepad rumble (only while the gamepad is the active device). */
	/** Gamepad rumble. bPhone: also buzz the phone (touch play, setting on) for what hits you, softer and shorter. */
	void Rumble(float Intensity, float Duration, bool bPhone = false) const;
	/** Touch: turn the camera by a finger swipe (pixels moved, viewport height in pixels). */
	void AddTouchLook(const FVector2D& Delta, float ViewHeight);
	/** Forward input of the move stick / keys (-1..1). */
	float GetForwardInput() const { return ForwardInput; }

	// ---------------- Public API (used by HUD / touch controls / game mode) ----------------
	const FDHWeaponDef& CurrentWeapon() const;
	int32 CurrentMag() const { return MagAmmo[ActiveSlot]; }
	int32 ReserveAmmo() const;
	float CurrentSpread() const;
	float GetAdsAlpha() const { return AdsAlpha; }
	/** Looking through a sniper scope: the HUD draws the scope overlay, the gun is hidden. */
	bool IsScoped() const;
	/** The weapon model has real iron sights / optics lined up with the camera (no crosshair needed). */
	bool HasRealSights() const { return bArmsMode; }
	/** 0..1 breath left while holding it in the scope. */
	float GetBreath() const { return Breath; }
	bool IsHoldingBreath() const { return bHoldBreath && Breath > 0.f; }
	float GetReloadProgress() const;
	bool IsBuildMode() const { return bBuildMode; }
	EDHBuildPiece GetBuildPiece() const { return BuildPiece; }
	EDHBuildCategory GetBuildCategory() const { return DHData::GetBuild(BuildPiece).Category; }
	/** The pieces of a build menu page, in menu order. */
	static TArray<EDHBuildPiece> PiecesIn(EDHBuildCategory Category);
	bool IsBuildPlacementValid() const { return bGhostValid; }
	ADHLootContainer* GetFocusedLoot() const { return FocusedLoot; }
	ADHWorkbench* GetFocusedBench() const { return FocusedBench; }
	ADHTrader* GetFocusedTrader() const { return FocusedTrader; }
	/** The built piece in front of you that does something on [F] (turret, door, campfire, planter...). */
	ADHBuildable* GetFocusedPiece() const { return FocusedPiece; }
	/** The chest whose screen is open. */
	ADHBuildable* GetOpenChest() const { return OpenChest.Get(); }

	// ---------------- Progression ----------------
	/** Level of a perk of the survivor driving this pawn (0 without a player state). */
	int32 GetPerk(EDHPerk Perk) const;
	/** Server: max health / stamina from the perks (after spawn and every pick). */
	void ApplyPerks();
	/** Local: shakes the view (explosions, boss slams, heavy hits). */
	void AddCameraShake(float Strength);
	int32 GrenadeCount() const;
	/** What the grenade key throws: the picked throwable, or the next one you still have. */
	EDHItem GetThrowable() const;
	/** [H]: the next throwable you carry. */
	void CycleThrowable();
	void SelectThrowable(EDHItem Item);
	/** The equipped melee weapon if it is still in the bag, None for the rifle butt. */
	EDHItem GetMeleeItem() const;
	/** Local: a flashbang went off in front of you. */
	void Blind(float Seconds);
	/** 0..1 white-out of the screen. */
	float GetBlindAlpha() const;
	FVector GetCameraLocation() const;
	FVector GetCameraForward() const;
	/** The KA-5C GL is out and has 40mm grenades: the grenade key fires the launcher instead. */
	bool HasLauncherReady() const;
	int32 LauncherAmmo() const;

	// ---------------- Weapon editor (workbench) ----------------
	bool IsWeaponEditorOpen() const { return bEditorOpen; }
	EDHModSlot GetEditorSlot() const { return EditorSlot; }
	/** What the editor shows (installed parts with the selection previewed). */
	const FDHWeaponMods& GetPreviewMods() const { return PreviewMods; }
	const FDHWeaponMods& GetInstalledMods() const { return Mods[ActiveSlot < 2 ? ActiveSlot : 0]; }
	EDHWeaponId GetActiveWeaponId() const { return Slots[ActiveSlot < 2 ? ActiveSlot : 0]; }
	void OpenWeaponEditor();
	void CloseWeaponEditor();
	void EditorStepSlot(int32 Dir);
	void EditorStepChoice(int32 Dir);
	void EditorInstall();
	/** Buttons of the editor panel (mouse click and touch): EdSlot<i>, EdPrev<i>, EdNext<i>, EdInstall, EdClose. */
	void HandleEditorButton(FName Action);

	// ---------------- Inventory and map screen ----------------
	enum class EDHScreen : uint8 { None, Inventory, Map, Craft, Chest };
	EDHScreen GetScreen() const { return Screen; }
	bool IsScreenOpen() const { return Screen != EDHScreen::None; }
	/** The workbench editor or the inventory / map screen is up: no shooting, looking or walking. */
	bool IsPanelOpen() const { return bEditorOpen || Screen != EDHScreen::None; }
	void OpenScreen(EDHScreen Page);
	void CloseScreen();
	/** I / Tab / the BAG touch button. */
	void ToggleInventory();
	/** M / tapping the minimap. */
	void ToggleMap();
	/** Gamepad VIEW: a tap opens the screen, holding it toggles "ready". */
	void ViewPressed();
	void ViewReleased();
	/** Items in the inventory screen, in the order it lists them (cash is never stored). */
	TArray<FDHItemStack> GetInventoryList() const;
	int32 GetInventoryCursor() const { return InvCursor; }
	/** Columns of the inventory grid (the HUD draws it, the stick walks it). */
	static constexpr int32 InventoryColumns = 5;
	/** Buttons of the screen (mouse click and touch): ScrItem<i>, ScrUse, ScrDrop, ScrClose, ScrTabInv, ScrTabMap,
	 *  ScrTabCraft, ScrTabChest, ScrRecipe<i>, ScrBag<i>, ScrBox<i>. */
	void HandleScreenButton(FName Action);
	/** K / the CRAFT tab. */
	void ToggleCraft();
	/** [F] at a chest: its screen with the backpack beside it. */
	void OpenChestScreen(ADHBuildable* Chest);
	int32 GetCraftCursor() const { return CraftCursor; }
	/** Ingredients and (if needed) a workbench are there. OutWhy says what is missing. */
	bool CanCraft(int32 Recipe, FString* OutWhy = nullptr) const;
	/** Chest screen: the cursor is in the chest column (else in the backpack column). */
	bool IsChestSide() const { return bChestSide; }
	int32 GetChestCursor() const { return ChestCursor; }
	/** What the open chest holds, sorted like the backpack. */
	TArray<FDHItemStack> GetStashList() const;

	/** Fresh vitals and the DHKit's weapons and items (a new run, or a respawn online). */
	void GiveStarterKit(uint8 Kit = 0);
	/** Last Stand: a pistol, a knife and two grenades; everything else is bought with points. */
	void ArenaStartKit();
	void OnRep_Weapons_Public() { OnRep_Weapons(); }
	/** Tests: what others see of a shot from this survivor. */
	void TestFireFX(const FVector& From, const FVector& To) { MulticastFireFX(From, To); }
	/** Server: picking up a weapon from loot. */
	void ReceiveWeapon(EDHWeaponId Id);

	// ---------------- Last Stand ----------------
	/** Server: a gun bought in the arena, with a full magazine and spare ones: into a free slot, else in place of
	 *  the one in your hands. */
	void ArenaGiveWeapon(EDHWeaponId Id);
	/** Server: fills the spare ammo of a gun you carry; false when it is full already. */
	bool ArenaRefillAmmo(EDHWeaponId Id);
	/** Server: the forge makes the gun in your hands a Mk IV and fills it up; false when there is nothing to forge. */
	bool ArenaForge();
	/** Server, the ammo cache power-up: spare ammo of both guns full, four grenades. */
	void ArenaFillUp();
	bool HasBoost(EDHBoost Boost) const { return (Boosts & (1 << (uint8)Boost)) != 0; }
	/** Server. */
	void GiveBoost(EDHBoost Boost);
	/** Last Stand boosts from the injectors (bits of EDHBoost); a new pawn starts without. */
	UPROPERTY(ReplicatedUsing = OnRep_Boosts) uint8 Boosts = 0;
	/** The arena station or breach in front of you. */
	ADHArenaStation* GetFocusedStation() const { return FocusedStation; }
	ADHArenaBreach* GetFocusedBreach() const { return FocusedBreach; }

	// ---------------- Campaign ----------------
	/** Server: a pistol, a knife and some pistol ammo (everyone starts a campaign with it). */
	void CampaignStartKit();
	/** Server: a gun taken from a table, full: a sidearm into the first slot, any other gun into the second. */
	void CampaignGiveWeapon(EDHWeaponId Id);
	/** Server: spare ammo of both guns full; false when it was full already. */
	bool CampaignRefill();
	/** Down but not out (campaign): on the ground with the sidearm, bleeding out, until someone helps them up. */
	UPROPERTY(ReplicatedUsing = OnRep_Downed) bool bDowned = false;
	/** What is left of a downed survivor (DownMax when they go down, it bleeds away; hits take it too). */
	UPROPERTY(Replicated) float DownHealth = 0.f;
	/** How often they went down since the last medkit: the third time kills. */
	UPROPERTY(Replicated) uint8 DownCount = 0;
	/** Who is helping them up (themselves with a medkit), since when (server time). */
	UPROPERTY(Replicated) TObjectPtr<ADHCharacter> Reviver = nullptr;
	UPROPERTY(Replicated) float ReviveStart = 0.f;
	static constexpr float DownMax = 300.f;
	static constexpr float ReviveTime = 4.f;
	static constexpr float SelfReviveTime = 6.f;
	/** Server: down instead of dead; false when it would be the third time (then they die). */
	bool GoDown();
	/** Server: back on their feet with this much health. */
	void GetUp(float NewHealth);
	/** 0..1 how far helping them up has got (0 while nobody does). */
	float GetReviveAlpha() const;
	/** The downed teammate close in front of you: [F] helps them up. */
	ADHCharacter* GetFocusedDowned() const { return FocusedDowned; }
	/** Server: this one starts helping Target up (close enough, nobody else at it already). */
	void BeginRevive(ADHCharacter* Target);
	/** Standing on their own feet: alive and not down. */
	bool IsStanding() const { return !bDead && !bDowned; }
	/** Server: called by survival component / damage when health hits zero. */
	void Die(AController* Killer);

	// Input actions (also called by the mobile touch HUD)
	void FirePressed();
	void FireReleased();
	void AimPressed();
	void AimReleased();
	void ToggleAim();
	void ReloadPressed();
	void InteractPressed();
	void JumpPressed();
	void JumpReleased();
	void SprintPressed();
	void SprintReleased();
	void CrouchPressed();
	void MeleePressed();
	void SelectSlot0() { SelectSlot(0); }
	void SelectSlot1() { SelectSlot(1); }
	void SwapWeapon();
	void CycleSpareWeapon();
	void ToggleBuildMode();
	void NextBuildPiece();
	void PrevBuildPiece();
	/** X / RB in build mode: the next build menu page. */
	void NextBuildCategory();
	void RotateBuildPiece();
	void ToggleFlashlight();
	void UseFood()     { RequestUseItem(EDHItem::Food); }
	void UseWater()    { RequestUseItem(EDHItem::Water); }
	void UseBandage()  { RequestUseItem(EDHItem::Bandage); }
	void UseMedkit()   { RequestUseItem(EDHItem::Medkit); }
	void UseAntibiotics() { RequestUseItem(EDHItem::Antibiotics); }
	void UseBestHeal();
	/** D-pad left: the most urgent supply (bandage, cure, medkit, food or water); rotates the piece in build mode. */
	void UseSuppliesPad();
	/** Tab: closes the workbench or the screen, otherwise opens the inventory. */
	void CloseMenuPressed();
	void ThrowGrenade();
	/** Toggles "ready" to skip the rest of the day. */
	void ReadyPressed();
	/** Opens the perk pick when a level up is waiting. */
	void PerksPressed();
	/** Opens the trader menu when standing at one. */
	void OpenShop();

protected:
	// Axes
	void MoveForward(float Value);
	void MoveRight(float Value);
	void TurnMouse(float Value);
	void LookUpMouse(float Value);
	void TurnRate(float Value);
	void LookUpRate(float Value);
	void AddLook(float YawDelta, float PitchDelta);

	void SelectSlot(uint8 Slot);
	void RequestUseItem(EDHItem Item);
	void UpdateMoveSpeed();
	void FireOnce();
	void StopSprintInternal();

	void TickAim(float DeltaSeconds);
	void TickFire(float DeltaSeconds);
	void TickWeaponVisual(float DeltaSeconds);
	void TickBuildGhost();
	void TickInteractTrace();
	void TickAimAssist(float DeltaSeconds);
	FVector AimAssistPoint(const class ADHZombie* Z) const;
	TWeakObjectPtr<class ADHZombie> AssistTarget;
	float NextAssistScan = 0.f;
	/** Look speed multiplier while the crosshair is on a target. */
	float AssistFriction = 1.f;
	/** How long the right stick has been held all the way sideways (turn boost). */
	float TurnBoostTime = 0.f;
	void TickSlide();

	bool ComputeBuildTransform(FVector& OutLocation, float& OutYaw) const;
	bool CanAffordPiece(EDHBuildPiece Piece) const;

	void ApplyWeaponVisuals();
	void ApplyAttachmentVisuals(bool bHasWeapon, bool bPrimitiveGun, float BodyLen, float BarrelLen);
	void UpdateAttachment(UStaticMeshComponent* Comp, EDHMod Mod, bool bFirstPerson, bool bPrimitiveGun, float BodyLen, float BarrelLen);
	void ApplySkin(uint8 Skin);
	void ClickEditorAt(const FVector2D& ScreenPos);
	void FinishReload();
	void SpawnTracer(const FVector& Start, const FVector& End) const;
	void ApplyCharacterArt();
	FVector GetMuzzleLocation(bool bFirstPerson) const;
	void PlayWeaponSound(bool bReload) const;
	UDHFPAnimInstance* GetArmsAnim() const;
	/** World transform of the sight line point (optic or iron sight), X down the barrel. */
	bool GetAimPoint(FTransform& OutWorld, bool bOptic = true) const;
	/** WeaponRoot transforms (camera space) for the hip and for aiming down the sights. */
	void ComputeSightRoots(FTransform& OutHip, FTransform& OutAds);
	void TickScopeSway(float DeltaSeconds);
	void SpawnFireFX(bool bFirstPerson) const;
	void SpawnImpactFX(const FVector& Location, const FVector& Normal, bool bFlesh) const;

	UFUNCTION() void OnRep_Weapons();
	UFUNCTION() void OnRep_Flashlight();
	UFUNCTION() void OnRep_Dead();
	UFUNCTION() void OnRep_Boosts() { UpdateMoveSpeed(); }
	UFUNCTION() void OnRep_Downed();
	/** Server: bleeding out and being helped up. */
	void TickDowned(float DeltaSeconds);

	// ---------------- RPCs ----------------
	UFUNCTION(Server, Reliable) void ServerFire(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, float Spread, int32 Seed);
	UFUNCTION(NetMulticast, Unreliable) void MulticastFireFX(FVector_NetQuantize Start, FVector_NetQuantize End);
	/** The Arc Caster's bolt for everyone: from the muzzle through each body it leapt to. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastArcFX(const TArray<FVector_NetQuantize>& Points);
	/** Server: the Arc Caster's bolt leaps on from First (hit for Damage) to the nearest infected it can see, a
	 *  little weaker each time; returns the kills. */
	int32 ArcLeap(AActor* First, const FVector& FirstPoint, float Damage, const FVector& Dir);
	UFUNCTION(Server, Reliable) void ServerReload();
	UFUNCTION(Server, Reliable) void ServerSelectSlot(uint8 Slot);
	UFUNCTION(Server, Reliable) void ServerSetSprint(bool bNew);
	UFUNCTION(Server, Reliable) void ServerSetAim(bool bNew);
	UFUNCTION(Server, Reliable) void ServerSlide();
	UFUNCTION(Server, Reliable) void ServerMelee(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir);
	UFUNCTION(Server, Reliable) void ServerInteract(ADHLootContainer* Container);
	UFUNCTION(Server, Reliable) void ServerUseItem(EDHItem Item);
	UFUNCTION(Server, Reliable) void ServerBuild(EDHBuildPiece Piece, FVector_NetQuantize Location, float Yaw);
	UFUNCTION(Server, Reliable) void ServerSetFlashlight(bool bOn);
	UFUNCTION(Server, Reliable) void ServerCycleSpare();
	/** Inventory screen: a spare weapon goes into an empty slot or replaces the one in your hands. */
	UFUNCTION(Server, Reliable) void ServerEquipItem(EDHItem Item);
	/** Inventory screen: the whole stack goes into a backpack at your feet (others can pick it up). */
	UFUNCTION(Server, Reliable) void ServerDropItem(EDHItem Item);
	UFUNCTION(Server, Reliable) void ServerInstallMod(uint8 WeaponSlot, EDHModSlot Slot, uint8 Value);
	UFUNCTION(NetMulticast, Unreliable) void MulticastCraftFX();
	/** One of DHFoley: eating, drinking, a bandage, dropping a bag, an attachment going on or off. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastFoley(uint8 Kind);
	UFUNCTION(Server, Reliable) void ServerThrowGrenade(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir, EDHItem Item);
	UFUNCTION(NetMulticast, Unreliable) void MulticastMeleeHit(FVector_NetQuantize At, FVector_NetQuantizeNormal Dir, bool bFlesh);
	UFUNCTION(NetMulticast, Unreliable) void MulticastThrowFX();
	UFUNCTION(Server, Reliable) void ServerFireLauncher(FVector_NetQuantize Start, FVector_NetQuantizeNormal Dir);
	UFUNCTION(NetMulticast, Unreliable) void MulticastLauncherFX(FVector_NetQuantize Muzzle);

private:
	// local-only gunplay state
	bool bTriggerHeld = false;
	/** A tap on the trigger fires one shot until then, even when the finger is gone before the gun is ready (sprint-out, fire rate). */
	float ShotPendingUntil = 0.f;
	/** Lets go of the trigger and drops a pending tap shot. */
	void ReleaseTrigger() { bTriggerHeld = false; ShotPendingUntil = 0.f; }
	/** Auto-fire is holding the trigger (a press of FIRE takes it over); the crosshair is looked at ten times a second. */
	bool bAutoTrigger = false;
	bool bAutoOnTarget = false;
	float NextAutoScan = 0.f;
	void TickAutoFire(float Now);
	bool bAimToggled = false;
	float LastFireTime = -100.f;
	/** Rounds left of the burst under way (BR-3). */
	int32 BurstLeft = 0;
	float ServerLastFireTime = -100.f;
	float LastMeleeTime = -100.f;
	float ServerLastMeleeTime = -100.f;
	float SprintEndTime = -100.f;
	EDHItem SelectedThrowable = EDHItem::Grenade;
	float BlindUntil = 0.f;
	float BlindLength = 1.f;
	/** First person melee swing: gun put away, the melee weapon in hand until then. */
	float MeleeSwingEnd = 0.f;
	bool bMeleeSwinging = false;
	void StartMeleeSwing(const struct FDHMeleeDef& Def, float HoldAt = -1.f);
public:
	/** Tests: the equipped melee weapon in hand, the swing frozen at Seconds. */
	void DebugMeleeHold(float Seconds);
private:
	void EndMeleeSwing();
	float Bloom = 0.f;
	float AdsAlpha = 0.f;
	float RecoilDebt = 0.f;
	float KickBack = 0.f;
	float MuzzleFlashTimer = 0.f;
	float ReloadStartTime = 0.f;
	float ForwardInput = 0.f;
	float RightInput = 0.f;
	FVector2D LookDelta = FVector2D::ZeroVector;
	FVector2D Sway = FVector2D::ZeroVector;
	float BobTime = 0.f;
	/** Distance walked since the last footstep sound. */
	float StrideLeft = 0.f;
	/** Local: heartbeat at low health, panting when out of breath. */
	float NextHeartbeatTime = 0.f;
	float NextBreathTime = 0.f;
	int32 BreathIndex = 0;
	void TickBodySounds(float Now);
	/** Local, not in the world: the click of an empty gun, drawing a weapon, raising the sights. */
	void PlayLocal(const TSoftObjectPtr<USoundBase>& Sound, float Volume) const;
	/** The body plays the bandit's rifle animations (UDHNPCAnimInstance), see bPlayerRifleAnims. */
	bool bRifleBody = false;
	bool bBodyReloading = false;
	/** Player id the body colour was picked by (-1 = not yet: picked when the player state arrives). */
	int32 BodyTintId = -1;
	class UDHNPCAnimInstance* RifleAnim() const;
	/** Rifle body: the gun's transform at the hand socket, its barrel turned like the bandit rifle's. */
	FTransform RifleGrip(const UStaticMesh* SM, const USkeletalMesh* SK, FName MuzzleSocket) const;
	bool bSliding = false;
	float SlideEndTime = 0.f;

	// build mode (local)
	bool bBuildMode = false;
	EDHBuildPiece BuildPiece = EDHBuildPiece::WoodWall;
	float BuildYawOffset = 0.f;
	bool bGhostValid = false;

	UPROPERTY() ADHLootContainer* FocusedLoot = nullptr;
	UPROPERTY() ADHWorkbench* FocusedBench = nullptr;
	UPROPERTY() ADHTrader* FocusedTrader = nullptr;
	UPROPERTY() ADHBuildable* FocusedPiece = nullptr;
	UPROPERTY() ADHArenaStation* FocusedStation = nullptr;
	UPROPERTY() ADHArenaBreach* FocusedBreach = nullptr;
	UPROPERTY() ADHCharacter* FocusedDowned = nullptr;
	UFUNCTION(Server, Reliable) void ServerRevive(ADHCharacter* Target);
	UFUNCTION(Server, Reliable) void ServerUseStation(ADHArenaStation* Target);
	UFUNCTION(Server, Reliable) void ServerRepairBreach(ADHArenaBreach* Target);
	UFUNCTION(Server, Reliable) void ServerUsePiece(ADHBuildable* Target);
	UFUNCTION(Server, Reliable) void ServerCraft(int32 Recipe);
	/** Chest screen: a whole stack into the chest (bStore) or out of it. */
	UFUNCTION(Server, Reliable) void ServerStashMove(ADHBuildable* Chest, EDHItem Item, bool bStore);
	TWeakObjectPtr<ADHBuildable> OpenChest;
	int32 CraftCursor = 0;
	int32 ChestCursor = 0;
	bool bChestSide = false;
	void MouseWheelUp()   { if (bBuildMode) PrevBuildPiece(); }
	void MouseWheelDown() { if (bBuildMode) NextBuildPiece(); }
	void BuildCategoryKey() { if (bBuildMode) NextBuildCategory(); }
	UFUNCTION(NetMulticast, Unreliable) void MulticastDeployFX(FVector_NetQuantize Location);

	// grenades / camera shake (local)
	float LastGrenadeTime = -100.f;
	float ServerLastGrenadeTime = -100.f;
	float ThrowAnim = 0.f;
	float ShakeAmount = 0.f;
	float ShakeTime = 0.f;
	FVector2D ShakePrev = FVector2D::ZeroVector;
	void TickCameraShake(float DeltaSeconds);

	// inventory / map screen (local)
	EDHScreen Screen = EDHScreen::None;
	/** The page the gamepad VIEW button opens. */
	EDHScreen LastScreen = EDHScreen::Inventory;
	int32 InvCursor = 0;
	float ViewPressTime = -1.f;
	void ScreenStep(int32 DX, int32 DY);
	void ScreenUseSelected();
	void ScreenDropSelected();
	void ScreenNextTab();
	void ScreenClickAt(const FVector2D& ScreenPos);
	/** D-pad walks the inventory grid while the screen is open. */
	void PadUp()    { if (Screen != EDHScreen::None) ScreenStep(0, -1); }
	void PadDown()  { if (Screen != EDHScreen::None) ScreenStep(0, 1); }
	void PadLeft()  { if (Screen != EDHScreen::None) ScreenStep(-1, 0); }
	void PadRight() { if (Screen != EDHScreen::None) ScreenStep(1, 0); }

	// weapon editor (local)
	bool bEditorOpen = false;
	EDHModSlot EditorSlot = EDHModSlot::Optic;
	FDHWeaponMods PreviewMods;
	bool bNavHeldY = false;
	bool bNavHeldX = false;
	float InspectAlpha = 0.f;
	/** CurrentWeapon() result: base stats with the active weapon's attachments. */
	mutable FDHWeaponDef CachedWeapon;
	FTimerHandle ReloadTimer;
	bool bHasCustomBody = false;
	bool bHasCustomWeapon = false;

	// first person arms / aiming down sights (local)
	bool bArmsMode = false;
	bool bAimCached = false;
	FTransform AimCache[2]; // iron sight, optic (arms space)
	EDHWeaponId LastVisualWeapon = EDHWeaponId::None;
	EDHMod LastVisualOptic = EDHMod::None;
	bool bWasReloading = false;
	float SprintVis = 0.f;
	float ScopeSwayTime = 0.f;
	FVector2D ScopeSwayPrev = FVector2D::ZeroVector;
	bool bHoldBreath = false;
	float Breath = 1.f;
	bool bBreathExhausted = false;
};
