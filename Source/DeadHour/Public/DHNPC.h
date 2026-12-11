#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "DHNPC.generated.h"

class UAnimSequence;
class UCapsuleComponent;
class USphereComponent;
class USkeletalMeshComponent;
struct FDHNPCVisual;

/** One sampled animation of an NPC with its blend weight. */
struct FDHNPCLayer
{
	UAnimSequence* Seq = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	bool bLoop = true;
};

/**
 * NPC bodies without an Animation Blueprint: idle (with an occasional alternative), up to three gaits
 * blended by speed (the fastest one with strafing by direction), a combat stance, and one full-body
 * action (attack, reload, hit) on top. The owner sets the animations once and Speed / Direction each frame.
 */
UCLASS(Transient, NotBlueprintable)
class DEADHOUR_API UDHNPCAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UPROPERTY() TObjectPtr<UAnimSequence> Idle;
	UPROPERTY() TObjectPtr<UAnimSequence> IdleAlt;
	UPROPERTY() TObjectPtr<UAnimSequence> Combat;
	UPROPERTY() TObjectPtr<UAnimSequence> Walk;
	UPROPERTY() TObjectPtr<UAnimSequence> Run;
	UPROPERTY() TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY() TObjectPtr<UAnimSequence> RunBack;
	UPROPERTY() TObjectPtr<UAnimSequence> RunLeft;
	UPROPERTY() TObjectPtr<UAnimSequence> RunRight;
	float WalkSpeed = 120.f;
	float RunSpeed = 300.f;
	float SprintSpeed = 0.f;

	void SetAnims(const FDHNPCVisual& Visual);

	// set by the owner every frame
	float Speed = 0.f;
	/** Velocity relative to where the body faces (degrees, + = right). */
	float Direction = 0.f;
	bool bCombat = false;
	/** Standing about: play IdleAlt instead of Idle (e.g. a deer grazing). */
	bool bAltIdle = false;

	/** Full-body animation on top; BlendOut before its end it fades back. */
	void PlayAction(UAnimSequence* Seq, float Rate = 1.f, float BlendIn = 0.08f, float BlendOut = 0.2f);
	bool IsActing() const { return Action != nullptr; }

	/** Copied by the proxy before evaluation. */
	TArray<FDHNPCLayer, TInlineAllocator<10>> Layers;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	UPROPERTY() TObjectPtr<UAnimSequence> Action;
	float ActionTime = 0.f;
	float ActionRate = 1.f;
	float ActionWeight = 0.f;
	float ActionBlendIn = 0.08f;
	float ActionBlendOut = 0.2f;
	float IdleTime = 0.f;
	float AltTime = 0.f;
	float AltWeight = 0.f;
	float CombatWeight = 0.f;
	/** 0..1 along the gait cycle, shared by the gaits so their feet stay in step. */
	float Phase = 0.f;
	float SmoothSpeed = 0.f;
	float SmoothDir = 0.f;
};

UENUM()
enum class EDHNPCKind : uint8
{
	Deer,
	/** A deer that charges back when hurt or crowded. */
	Stag,
	Bandit
};

/**
 * Something alive in the city that is neither a survivor nor infected: wildlife and bandits.
 * The server thinks (steering without a navmesh, like the infected); everyone animates from the
 * replicated movement. Dies into a ragdoll and leaves a bag with what it carried.
 */
UCLASS(Abstract)
class DEADHOUR_API ADHNPC : public ACharacter
{
	GENERATED_BODY()

public:
	ADHNPC();

	UPROPERTY(Replicated, BlueprintReadOnly) float Health = 100.f;
	UPROPERTY(ReplicatedUsing = OnRep_Dead, BlueprintReadOnly) bool bDead = false;
	UPROPERTY(Replicated) EDHNPCKind Kind = EDHNPCKind::Deer;

	/** Hit boxes: body and head (tagged "Head" like the survivors' and the infected ones). */
	UPROPERTY(VisibleAnywhere, Category = "DH") UCapsuleComponent* BodyBox;
	UPROPERTY(VisibleAnywhere, Category = "DH") USphereComponent* HeadBox;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server: a shot or explosion was heard there. */
	virtual void HearNoise(const FVector& Location) {}
	bool IsHostile() const { return Kind != EDHNPCKind::Deer; }
	/** Test screenshots: stands still and does not think. */
	bool bFrozenForTest = false;

	static const TCHAR* KindName(EDHNPCKind Kind);

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server AI, called every Think interval. */
	virtual void Think(float Now) {}
	/** Server: what it drops when it dies. */
	virtual void DropLoot() {}
	/** Server: reward for whoever killed it. */
	virtual void PayKiller(AController* Killer, bool bHead) {}
	virtual void OnHurt(AActor* From) {}
	/** Plays an action on every machine: 0 attack, 1 reload, 2 hit, 3 alert call. */
	UFUNCTION(NetMulticast, Unreliable) void MulticastAction(uint8 Which, float Rate);
	virtual void PlayActionLocal(uint8 Which, float Rate);

	const FDHNPCVisual& Visual() const;
	UDHNPCAnimInstance* NPCAnim() const;
	void SetupBody();

	/** Steering: Desired turned aside when a wall or car is in the way; false if boxed in. */
	bool SteerAround(FVector& Desired, float LookAhead);
	void Die(AController* Killer, bool bHead, const FVector& Push);
	UFUNCTION() void OnRep_Dead();
	void GoRagdoll(const FVector& Push);

	float NextThink = 0.f;
	FVector MoveDir = FVector::ZeroVector;
	float DesiredSpeed = 0.f;
	FVector LastPush = FVector::ZeroVector;
	float AvoidUntil = 0.f;
	FVector AvoidDir = FVector::ZeroVector;
	/** Server: turned to face this every frame (instead of where it walks). */
	TWeakObjectPtr<AActor> FaceTarget;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> GearParts;
};

/** Grazes, wanders and bolts from survivors, the infected and gunfire. Leaves raw meat. */
UCLASS()
class DEADHOUR_API ADHDeer : public ADHNPC
{
	GENERATED_BODY()

public:
	ADHDeer();
	virtual void HearNoise(const FVector& Location) override;

protected:
	virtual void BeginPlay() override;
	virtual void Think(float Now) override;
	virtual void DropLoot() override;
	virtual void PayKiller(AController* Killer, bool bHead) override;
	virtual void OnHurt(AActor* From) override;

private:
	void Flee(const FVector& From, float Seconds);
	FVector FleeFrom = FVector::ZeroVector;
	float FleeUntil = 0.f;
	float StandUntil = 0.f;
	float NextAttack = 0.f;
	TWeakObjectPtr<AActor> ChargeTarget;
	float ChargeUntil = 0.f;
	UPROPERTY(Replicated) bool bGrazing = false;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};

/**
 * Armed survivors gone bad, out hunting in small groups by day. They stop to fire bursts at anyone
 * in sight (survivors first, the infected when those get close), reload behind a new spot and
 * follow what they hear. Leaves ammo, cash and sometimes their rifle.
 */
UCLASS()
class DEADHOUR_API ADHBandit : public ADHNPC
{
	GENERATED_BODY()

public:
	ADHBandit();
	virtual void HearNoise(const FVector& Location) override;
	/** Where the group heads while nobody is in sight. */
	FVector PatrolGoal = FVector::ZeroVector;

protected:
	virtual void BeginPlay() override;
	virtual void Think(float Now) override;
	virtual void DropLoot() override;
	virtual void PayKiller(AController* Killer, bool bHead) override;
	virtual void OnHurt(AActor* From) override;
	virtual void PlayActionLocal(uint8 Which, float Rate) override;

private:
	AActor* FindTarget(float& OutDist) const;
	bool CanSee(const AActor* Other) const;
	void FireAt(AActor* Target, float Dist);
	UFUNCTION(NetMulticast, Unreliable) void MulticastShot(FVector_NetQuantize End);

	UPROPERTY(VisibleAnywhere, Category = "DH") USkeletalMeshComponent* Gun;
	TWeakObjectPtr<AActor> Target;
	FVector LastSeen = FVector::ZeroVector;
	float LastSeenTime = -100.f;
	/** When the current target was first seen: aim settles over the first seconds. */
	float EngagedSince = 0.f;
	bool bHasNoise = false;
	FVector NoiseAt = FVector::ZeroVector;
	int32 Mag = 30;
	int32 BurstLeft = 0;
	float NextShot = 0.f;
	float ReloadUntil = 0.f;
	float RepositionUntil = 0.f;
	FVector RepositionDir = FVector::ZeroVector;
	UPROPERTY(Replicated) bool bEngaging = false;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
