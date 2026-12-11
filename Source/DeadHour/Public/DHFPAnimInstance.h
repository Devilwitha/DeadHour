#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "DHFPAnimInstance.generated.h"

class UAnimSequence;

/** One sampled animation of the first person arms with its blend weight. */
struct FDHFPLayer
{
	UAnimSequence* Seq = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	bool bLoop = true;
};

/**
 * First person arms without an Animation Blueprint: holds the weapon's ironsight pose at the hip and when
 * aiming (idle / walk only for sets without one), blends in sprint and plays shot / reload / equip on top.
 * The sequences come from an anim set prefix, e.g. "/Game/FPS/Animations/FPP/AR/A_FPP_AR_".
 */
UCLASS(Transient, NotBlueprintable)
class DEADHOUR_API UDHFPAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Loads <Prefix>Idle, Walk, Run, Tactical_Sprint, Ironsight(_Pose), Shot, Ironsight_Shot, Reload, Equip. */
	void SetAnimSet(const FString& Prefix);
	bool HasAnims() const { return Idle != nullptr; }

	// Driven by the character every frame (0..1)
	float MoveAlpha = 0.f;
	float SprintAlpha = 0.f;
	float AdsAlpha = 0.f;

	void PlayShot(bool bAds);
	void PlayReload(float Duration);
	void PlayEquip();
	/** A melee swing from another set: holds Base (that set's idle) and plays From..To of Seq on it
	 *  (To 0 = to the end) in Duration seconds. Base places the arms itself. */
	void PlayMelee(UAnimSequence* Base, UAnimSequence* Seq, float From, float To, float Duration);
	void StopMelee();
	void StopAction();

	/** True while only the ironsight pose is shown (no shot/reload/equip, no sprint); the hip uses it too. */
	bool IsPureIronsight() const;

	/** How much a sprint / reload / equip animation is showing, which places the gun itself (0..1). */
	float GetOwnPlacementAlpha() const;

	/** Copied by the proxy before evaluation. */
	TArray<FDHFPLayer, TInlineAllocator<8>> Layers;

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	void PlayAction(UAnimSequence* Seq, float Rate, float BlendIn);

	UPROPERTY() TObjectPtr<UAnimSequence> Idle;
	UPROPERTY() TObjectPtr<UAnimSequence> Walk;
	UPROPERTY() TObjectPtr<UAnimSequence> Sprint;
	UPROPERTY() TObjectPtr<UAnimSequence> Ads;
	UPROPERTY() TObjectPtr<UAnimSequence> Shot;
	UPROPERTY() TObjectPtr<UAnimSequence> AdsShot;
	UPROPERTY() TObjectPtr<UAnimSequence> Reload;
	UPROPERTY() TObjectPtr<UAnimSequence> Equip;
	UPROPERTY() TObjectPtr<UAnimSequence> Action;
	UPROPERTY() TObjectPtr<UAnimSequence> MeleeBase;
	float MeleeLeft = 0.f;
	float MeleeWeight = 0.f;
	float MeleeTime = 0.f;

	FString LoadedPrefix;
	float LoopTime = 0.f;
	float WalkTime = 0.f;
	float SprintTime = 0.f;
	float ActionTime = 0.f;
	/** Where the action stops (0 = its end). */
	float ActionEnd = 0.f;
	float ActionRate = 1.f;
	float ActionWeight = 0.f;
	float ActionBlendIn = 0.1f;
};
