#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DHTypes.h"
#include "DHZombie.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USkeletalMeshComponent;
class UMaterialInterface;
class ADHCharacter;
class ADHBuildable;

/** Body parts of the gore zombie, in the order of UDHAssetSettings::GoreZombieLimbs. Cutting one takes the parts below along. */
enum class EDHLimb : uint8
{
	Head, ArmL, ForeArmL, HandL, ArmR, ForeArmR, HandR, LegL, KneeL, FootL, LegR, KneeR, FootR, Num
};

/**
 * Infected. Lightweight steering AI (no navmesh needed) so hundreds can run at once:
 * seek target + separation from the pack + wall avoidance. Blocked by a player barricade -> smash it.
 * Hordes flow through the streets like in a "Days Gone" freaker horde.
 * Special infected: Spitter (ranged acid), Bloater (explodes), Screamer (calls and enrages the horde),
 * Armored (only headshots hurt), Leaper (jumps at you) and two bosses: the Behemoth (charge, ground slam)
 * and the Matriarch (acid volleys, calls runners).
 */
UCLASS()
class DEADHOUR_API ADHZombie : public ACharacter
{
	GENERATED_BODY()

public:
	ADHZombie();

	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;
	/** A boss that leaves without dying (fell out of the world, cleaned up) takes its health bar along. */
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* BodyMesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* HeadMesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* ArmL;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* ArmR;
	/** Riot vest, bloater belly. */
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Extra;
	/** Bloater pulse, spitter / boss eyes. */
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;

	UPROPERTY(ReplicatedUsing = OnRep_Type) EDHZombieType Type = EDHZombieType::Shambler;
	/** Gore zombie: limbs shot off, one bit per EDHLimb. Declared before bDead so clients cut before the ragdoll starts. */
	UPROPERTY(ReplicatedUsing = OnRep_Severed) uint16 Severed = 0;
	/** Where the last cut piece flies (cm/s). */
	UPROPERTY(Replicated) FVector_NetQuantize10 SeverPush = FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing = OnRep_Dead) bool bDead = false;
	/** Bloater about to blow. */
	UPROPERTY(Replicated) bool bFuseLit = false;
	/** Burning (flame trap, molotov): takes damage over time. */
	UPROPERTY(ReplicatedUsing = OnRep_OnFire) bool bOnFire = false;

	/** Server: configure after spawn. Night scales health and damage. */
	void Init(EDHZombieType InType, bool bInHorde, int32 Night = 1);
	/** Server: the difficulty changed while it was alive (main menu over a fresh city). */
	void ScaleStats(float HealthFactor, float DamageFactor);
	/** Server: something loud happened. */
	void HearNoise(const FVector& Location);
	/** Server: sunrise. */
	void Burn();
	/** Server: a screamer's call - faster for a while. */
	void Enrage(float Seconds);
	/** Server: sets it on fire for Seconds (DamagePerSecond, the kill goes to Credit). */
	void Ignite(float Seconds, float DamagePerSecond, AController* Credit);
	/** Server: a flashbang blinded it - it reels about, sees no one and does not attack. */
	void Flash(float Seconds);
	bool IsBlinded() const;

	bool IsHorde() const { return bHorde; }
	/** Server: it watches a supply drop and stays there instead of drifting toward the living. */
	void MakeGuard() { bGuard = true; }
	/** Last Stand: the breach it means to climb in through (-1 none yet). */
	int32 ArenaBreach = -1;
	bool IsBoss() const { return Type == EDHZombieType::Boss || Type == EDHZombieType::Matriarch; }
	/** Server: cut a limb and everything below it off; Push throws the piece. No-op without the gore model. */
	void Sever(EDHLimb Limb, const FVector& Push);
	bool IsGore() const { return bGore; }
	bool HasLimb(EDHLimb Limb) const { return (Severed & (1 << (int32)Limb)) == 0; }

	/** Server: Blood Moon makes them faster. */
	void BoostSpeed(float Scale) { MoveSpeed *= Scale; }
	/** Last Stand: the wave decides how fast it goes (walk, jog or run). */
	void SetMoveSpeed(float Speed);
	float GetMoveSpeed() const { return MoveSpeed; }
	float GetHealthPct() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

	/** Index into UDHAssetSettings::ZombieMeshes, -1 = placeholder shapes. Replicated so every client shows the same model.
	 *  With the gore model its bits pick skin, clothes and shirt; from SlimIndexBase on it is a slim infected's seed. */
	UPROPERTY(ReplicatedUsing = OnRep_Type) int32 MeshIndex = -1;
	static constexpr int32 SlimIndexBase = 1 << 16;
	/** A dead survivor (mannequin body, survivor gear) rather than a Big Zombie: does not come apart. */
	bool IsSlim() const { return MeshIndex >= SlimIndexBase; }

protected:
	UFUNCTION() void OnRep_Type();
	UFUNCTION() void OnRep_Dead();
	UFUNCTION() void OnRep_Severed(uint16 OldSevered);
	UFUNCTION() void OnRep_OnFire();
	UPROPERTY() class UDHFireComponent* BurnFX = nullptr;
	TWeakObjectPtr<AController> FireCredit;
	float FireUntil = 0.f;
	float FireDPS = 0.f;
	float FireDebt = 0.f;
	void TickFire(float DeltaSeconds);
	void ApplyVisuals();

	// ---------- gore zombie ----------
	/** Whole body (one mesh) until the first cut, then the torso plus one follower per part. */
	bool bGore = false;
	UPROPERTY(Transient) TArray<USkeletalMeshComponent*> PartComps;
	UPROPERTY(Transient) USkeletalMeshComponent* Shirt = nullptr;
	UPROPERTY(Transient) UMaterialInterface* SkinMat = nullptr;
	UPROPERTY(Transient) UMaterialInterface* ClothesMat = nullptr;
	/** Bits already cut on this machine (visuals). */
	uint16 ShownSevered = 0;
	/** Damage each limb has taken (server). */
	float LimbDamage[(int32)EDHLimb::Num] = {};
	void ApplyGoreVisuals();
	void ApplyGoreMaterials(USkeletalMeshComponent* C) const;
	/** Head sphere and forearm cylinders on the current model's bones; bGoreHead sizes the head by the gore head part. */
	void FitGoreHitboxes(bool bGoreHead = true);
	void BuildParts();

	// ---------- slim infected ----------
	/** Body, animations, gear and skin of a slim infected; false when it has no body set up. */
	bool ApplySlimVisuals();
	class UDHNPCAnimInstance* SlimAnim() const;
	UPROPERTY(Transient) TArray<USkeletalMeshComponent*> SlimGear;
	void ShowSevered();
	/** Server: the limb a shot along Dir that touched At went through, Num for the torso. */
	EDHLimb LimbAlongShot(const FVector& At, const FVector& Dir) const;
	/** Server: cuts, maiming and gibbing after a hit. */
	void HandleLimbHit(EDHLimb Limb, float Applied, const FVector& Dir, bool bBlast, const AActor* Causer, bool bKilled);
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackFX();
	UFUNCTION(NetMulticast, Unreliable) void MulticastScream();
	/** Slim infected: a hit reaction when a heavy hit makes them stumble. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastFlinch();
	/** A cry when a hit does not kill (the server sends at most one a second or so). */
	UFUNCTION(NetMulticast, Unreliable) void MulticastPain();
	bool bHasCustomMesh = false;
	float NextGrowlTime = 0.f;
	float NextPainTime = 0.f;
	/** Client: was running at someone last frame (the first chase growl comes right away), distance to the next step. */
	bool bWasChasing = false;
	float StrideLeft = 0.f;
	/** Client: its voice, pitched by type and a little by zombie, if it is close enough and the horde's voice budget allows. */
	float VoicePitch() const;
	void PlayVoice(const TArray<TSoftObjectPtr<USoundBase>>& Pool, float Falloff, float Volume, int32 MaxVoices, float Pitch = 0.f);
	void TickSounds(float Now, float DeltaSeconds);
	void Think();
	void ThinkSpecial(float Now, float Dist, bool bSees, FVector& Desired);
	void Die(AController* Killer);
	void BlowUp(AController* Credit);
	void DropLoot(AController* Killer);
	bool IsBlocked(const FVector& Dir, AActor*& OutBlocker) const;
	bool CanSee(const AActor* Other) const;
	float CurrentSpeed() const;

	float Health = 100.f;
	float MaxHealth = 100.f;
	float Damage = 18.f;
	float MoveSpeed = 250.f;
	bool bHorde = false;
	bool bGuard = false;
	bool bExploded = false;
	bool bLastHitHead = false;
	bool bLastHitMelee = false;
	bool bLastHitBlast = false;
	/** Gun that landed the last hit (contracts), None for melee, explosions and turrets. */
	EDHWeaponId LastHitWeapon = EDHWeaponId::None;

	TWeakObjectPtr<ADHCharacter> Target;
	/** Wildlife or a bandit to go for while no survivor is around. */
	TWeakObjectPtr<class ADHNPC> Prey;
	TWeakObjectPtr<AActor> SmashTarget;
	FVector NoiseLocation = FVector::ZeroVector;
	bool bHasNoise = false;
	FVector MoveDir = FVector::ZeroVector;
	FVector WanderDir = FVector::ZeroVector;
	float NextThinkTime = 0.f;
	float NextAttackTime = 0.f;
	float AvoidUntil = 0.f;
	FVector AvoidDir = FVector::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	float StuckTime = 0.f;
	float AnimTime = 0.f;

	// special infected
	float NextSpecialTime = 0.f;
	float FuseTime = 0.f;
	float EnragedUntil = 0.f;
	float StaggerUntil = 0.f;
	float BlindUntil = 0.f;
	float HoldUntil = 0.f;      // screamer / spitter stand still while acting
	float ChargeUntil = 0.f;
	FVector ChargeDir = FVector::ZeroVector;
	bool bChargeHit = false;
	float LeapUntil = 0.f;      // leaper in the air
	bool bLeapHit = false;
	float NextSummonTime = 0.f; // matriarch
	void Leap(const FVector& ToTarget, float Dist);
};
