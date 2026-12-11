#pragma once

#include "CoreMinimal.h"

class USoundBase;
class USceneComponent;
class USkeletalMeshComponent;

/** Cosmetic blood, decals and one-shot sounds. Everything here does nothing on a dedicated server. */
namespace DHFX
{
	/** A bullet in a body: spray, the wet thud, splatter on the wall or floor behind (ShotDir) and drops below. */
	DEADHOUR_API void BloodHit(const UObject* WorldContext, const FVector& At, const FVector& ShotDir, float Scale = 1.f, bool bSound = true);
	/** A burst that follows a bone (a limb coming off). */
	DEADHOUR_API void BloodBurstAttached(USceneComponent* Parent, FName Bone, float Scale = 1.6f);
	/** A pool spreading on the ground under At, Radius in cm. */
	DEADHOUR_API void BloodPool(const UObject* WorldContext, const FVector& At, float Radius);
	/** A hole where a bullet hit a wall, floor or prop (Normal points back out of it, roughly). */
	DEADHOUR_API void BulletHole(const UObject* WorldContext, const FVector& At, const FVector& Normal);
	/** Soot on the ground around an explosion. */
	DEADHOUR_API void Scorch(const UObject* WorldContext, const FVector& At, float Radius);
	/** A body going down: the thud when it lands, then blood spreading under its hips. */
	DEADHOUR_API void Corpse(USkeletalMeshComponent* Body, float PoolRadius);
	/** One of Sounds, at random, in 3D. */
	DEADHOUR_API void PlayRandom(const UObject* WorldContext, const TArray<TSoftObjectPtr<USoundBase>>& Sounds, const FVector& At, float Falloff, float Volume);
}
