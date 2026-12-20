#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHArena.generated.h"

class ADHCharacter;
class ADHPlayerState;
class UBoxComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

/** Last Stand: what an infected leaves behind now and then (ADHGameMode::ArenaZombieDied). */
UENUM()
enum class EDHPowerUp : uint8
{
	AmmoCache,     // spare ammo full and four grenades, for everyone
	Killshot,      // 30 s: every hit kills
	DoubleScore,   // 30 s: points count twice
	Shockwave,     // every infected about drops
	BoardUp,       // every breach boarded up again
	MAX UMETA(Hidden)
};

/**
 * Last Stand: something in the arena that sells for points ([F] in front of it). A gun on the wall (or ammo for
 * it), a barred gate between two yards, the lucky crate, a boost injector or the forge. Built from tinted boxes
 * and the weapon models, so it needs no assets of its own.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHArenaStation : public AActor
{
	GENERATED_BODY()

public:
	ADHArenaStation();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server. Xform: on the floor, facing into its yard. GateIndex: which of the arena's gates it bars (a campaign
	 *  safe door: 0 the start room's, 1 the end room's). Item: what a campaign crate hands out (Price of them). */
	static ADHArenaStation* Spawn(UWorld* World, EDHStation Kind, const FTransform& Xform, int32 Price, EDHWeaponId Weapon, EDHBoost Boost, int32 GateIndex = -1, EDHItem Item = EDHItem::None);

	/** What [F] does for Char right now ("Buy M870 - 1200"), empty when it does nothing for them. */
	FString GetPrompt(const ADHCharacter* Char) const;
	/** Server: Char pressed [F] in front of it. */
	void Use(ADHCharacter* Char);

	static FString BoostName(EDHBoost Boost);
	static FString BoostInfo(EDHBoost Boost);

	UPROPERTY(ReplicatedUsing = OnRep_Look) EDHStation Kind = EDHStation::WallWeapon;
	UPROPERTY(ReplicatedUsing = OnRep_Look) EDHWeaponId Weapon = EDHWeaponId::None;
	UPROPERTY(ReplicatedUsing = OnRep_Look) EDHBoost Boost = EDHBoost::Tough;
	UPROPERTY(ReplicatedUsing = OnRep_Count) int32 Price = 0;
	int32 GateIndex = -1;

	// ---------------- Campaign ----------------
	/** A crate's supplies. */
	UPROPERTY(ReplicatedUsing = OnRep_Look) EDHItem Item = EDHItem::None;
	/** A safe door standing open, the alarm gate going up (or up), the radio used. */
	UPROPERTY(ReplicatedUsing = OnRep_Open) bool bOpen = false;
	/** The alarm gate: when it started to go up (server time) and how long it takes. */
	UPROPERTY(Replicated) float RiseStart = 0.f;
	UPROPERTY(Replicated) float RiseTime = 40.f;
	/** Server: the door opens or shuts (the game mode hears of it unless bQuiet). */
	void SetOpen(bool bNew, ADHCharacter* By = nullptr, bool bQuiet = false);
	/** The alarm gate is all the way up (the way is free). */
	bool IsGateUp() const;
	/** 0..1 how far the alarm gate is up. */
	float GateAlpha() const;
	/** Campaign: a sidearm goes into the first slot, everything else into the second. */
	static bool IsSidearm(EDHWeaponId Id);
	/** Campaign: how many of an item a survivor may carry (medkit 1, bandages 2, each throwable 2). */
	static int32 CarryLimit(EDHItem Item);

	/** The lucky crate: 0 waiting, 1 rolling, 2 offering CrateGun to CrateOwner. */
	UPROPERTY(ReplicatedUsing = OnRep_Crate) uint8 CrateState = 0;
	UPROPERTY(ReplicatedUsing = OnRep_Crate) EDHWeaponId CrateGun = EDHWeaponId::None;
	UPROPERTY(Replicated) TObjectPtr<APlayerState> CrateOwner = nullptr;

protected:
	UFUNCTION() void OnRep_Look();
	UFUNCTION() void OnRep_Crate();
	UFUNCTION() void OnRep_Open();
	UFUNCTION() void OnRep_Count();
	/** Puts the door leaf / the gate where bOpen and the time say. */
	void ApplyOpen();
	/** Campaign stations: what Use does (false when it is none of them). */
	bool UseCampaign(ADHCharacter* Char);
	FString CampaignPrompt(const ADHCharacter* Char) const;
	void ApplyLook();
	/** Puts a gun model on the gun mount (None hides it). */
	void ShowGun(EDHWeaponId Id);
	/** Takes Amount points from Char's survivor; tells them if they do not have enough. */
	bool Pay(ADHCharacter* Char, int32 Amount) const;
	void Tell(ADHCharacter* Char, const FString& Text, const FLinearColor& Color) const;
	UStaticMeshComponent* AddPart(const FVector& Center, const FVector& Size, const FLinearColor& Color, USceneComponent* Parent = nullptr);
	void CrateTimeUp();
	/** A purchase everyone nearby hears (0 a gun, 1 the gate or the forge, 2 an injector). */
	UFUNCTION(NetMulticast, Unreliable) void MulticastSound(uint8 Which, FVector_NetQuantize At, float Radius);

	UPROPERTY(VisibleAnywhere) USceneComponent* Root;
	/** What [F] looks at (and what a gate blocks with). */
	UPROPERTY(VisibleAnywhere) UBoxComponent* Body;
	UPROPERTY(VisibleAnywhere) USceneComponent* GunMount;
	/** What moves: a safe door's leaf (turns on its hinge), the alarm gate (rises). */
	UPROPERTY(VisibleAnywhere) USceneComponent* Leaf;
	UPROPERTY(VisibleAnywhere) USkeletalMeshComponent* GunSkeletal;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* GunStatic;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;
	/** What it is and what it costs, painted above it. */
	UPROPERTY(VisibleAnywhere) UTextRenderComponent* Label;
	void SetLabel(const FString& Text, const FVector& At, float Yaw = 0.f, float Size = 22.f);
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	bool bLookApplied = false;
	/** Clients: the crate's guns flick by while it rolls. */
	float RollFlip = 0.f;
	float RollStart = 0.f;
	FTimerHandle CrateTimer;
	/** A safe door's leaf: how far it has swung (0 shut, -100 open). */
	float DoorYaw = 0.f;
};

/**
 * Last Stand: a hole in the arena's outer wall. The infected tear the boards off it and climb in; survivors nail
 * them back on ([F], a few points a board). Survivors cannot leave through it, the infected walk through
 * (they ignore its Blocker when they move).
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHArenaBreach : public AActor
{
	GENERATED_BODY()

public:
	ADHArenaBreach();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Server. Xform: the hole's center on the floor, X pointing into the yard. */
	static ADHArenaBreach* Spawn(UWorld* World, const FTransform& Xform, int32 Zone);

	static constexpr int32 MaxBoards = 5;
	/** Server: one board back on. False when there is no room or it is too soon after the last one. */
	bool Repair(ADHCharacter* By);
	bool CanRepair() const { return Boards < MaxBoards; }
	/** The infected walk through the holes (they ignore every Blocker when they move); also on clients, where
	 *  their movement is simulated between updates. */
	static void LetThrough(ACharacter* Infected);
	/** Server, tests: this many boards on. */
	void SetBoards(int32 N) { Boards = FMath::Clamp(N, 0, MaxBoards); ApplyBoards(); }

	UPROPERTY(ReplicatedUsing = OnRep_Boards) int32 Boards = MaxBoards;
	int32 Zone = 0;
	/** Survivors only: the infected ignore it. */
	UPROPERTY(VisibleAnywhere) UBoxComponent* Blocker;

protected:
	UFUNCTION() void OnRep_Boards();
	void ApplyBoards();

	UPROPERTY(VisibleAnywhere) USceneComponent* Root;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Board[5];
	/** Keeps everyone out while any board is on (the boards themselves are only drawn). */
	UPROPERTY(VisibleAnywhere) UBoxComponent* BoardBlock;
	float BoardHealth = 0.f;
	float NextRepair = 0.f;
	/** Boards on screen (-1 before the first time: a player joining mid-wave hears nothing). */
	int32 ShownBoards = -1;
};

/**
 * Last Stand: a power-up floating over the floor where an infected fell. A survivor walking into it takes it for
 * everyone (ADHGameMode::ArenaPowerUpTaken); after Lifetime seconds it is gone (it blinks in the last few).
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHArenaPowerUp : public AActor
{
	GENERATED_BODY()

public:
	ADHArenaPowerUp();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server. Feet: the floor under it. */
	static ADHArenaPowerUp* Spawn(UWorld* World, EDHPowerUp Kind, const FVector& Feet);
	static FString PowerUpName(EDHPowerUp Kind);
	static FLinearColor PowerUpColor(EDHPowerUp Kind);
	static constexpr float Lifetime = 26.f;

	UPROPERTY(ReplicatedUsing = OnRep_Kind) EDHPowerUp Kind = EDHPowerUp::AmmoCache;

protected:
	UFUNCTION() void OnRep_Kind();
	void ApplyLook();
	UFUNCTION(NetMulticast, Unreliable) void MulticastTaken();

	UPROPERTY(VisibleAnywhere) USceneComponent* Root;
	/** Bobs and turns: the glowing block on it. */
	UPROPERTY(VisibleAnywhere) USceneComponent* Spinner;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Core;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Inner;
	/** A glowing ring on the floor under it. */
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Halo;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;
	UPROPERTY(VisibleAnywhere) UTextRenderComponent* Label;
	float Born = 0.f;
	bool bTaken = false;
};
