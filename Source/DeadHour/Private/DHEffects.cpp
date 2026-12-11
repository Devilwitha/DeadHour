#include "DHEffects.h"
#include "DHAssetSettings.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	// decals cost fill rate: phones keep fewer, and the oldest one goes when a new one comes.
	// Bullet holes have their own budget so a magazine into a wall does not wipe the blood away.
	struct FDecalBudget
	{
		TArray<TWeakObjectPtr<UDecalComponent>> Live;
		int32 Phone = 0;
		int32 PC = 0;
	};
	FDecalBudget GStains{ {}, 28, 80 };
	FDecalBudget GHoles{ {}, 32, 96 };
	double GLastFleshSound = -1.0;

	UWorld* CosmeticWorld(const UObject* WorldContext)
	{
		UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
		return World && World->GetNetMode() != NM_DedicatedServer ? World : nullptr;
	}

	UMaterialInterface* Pick(const TArray<TSoftObjectPtr<UMaterialInterface>>& List)
	{
		return List.Num() > 0 ? DHAssets::Load(List[FMath::RandHelper(List.Num())]) : nullptr;
	}

	/**
	 * A decal of Radius on the surface at At (Normal points out of it), fading away over the last quarter of Life.
	 * With AttachTo it moves along with that component (a door, a barricade) and goes when it does.
	 */
	void PutDecal(UWorld* World, UMaterialInterface* Material, const FVector& At, const FVector& Normal, float Radius, float Life,
		FDecalBudget& Budget = GStains, USceneComponent* AttachTo = nullptr)
	{
		if (!Material)
		{
			return;
		}
		FRotator Rotation = (-Normal).Rotation();
		Rotation.Roll = FMath::FRandRange(-180.f, 180.f);
		// shallow for small marks, so a hole near a corner does not wrap around it
		const FVector Size(FMath::Max(Radius * 0.4f, FMath::Min(10.f, Radius)), Radius, Radius);
		UDecalComponent* Decal = AttachTo
			? UGameplayStatics::SpawnDecalAttached(Material, Size, AttachTo, NAME_None, At, Rotation, EAttachLocation::KeepWorldPosition, 0.f)
			: UGameplayStatics::SpawnDecalAtLocation(World, Material, Size, At, Rotation, 0.f);
		if (!Decal)
		{
			return;
		}
		Decal->SetFadeScreenSize(Radius < 10.f ? 0.0015f : 0.003f);
		Decal->SetFadeOut(Life * 0.75f, Life * 0.25f, false);
		Budget.Live.RemoveAll([](const TWeakObjectPtr<UDecalComponent>& D) { return !D.IsValid(); });
		Budget.Live.Add(Decal);
		const int32 Max = (PLATFORM_ANDROID || PLATFORM_IOS) ? Budget.Phone : Budget.PC;
		while (Budget.Live.Num() > Max)
		{
			if (UDecalComponent* Oldest = Budget.Live[0].Get())
			{
				Oldest->DestroyComponent();
			}
			Budget.Live.RemoveAt(0);
		}
	}

	/** The FPS blood spray loops: stop emitting after a moment and let the drops finish (the component then goes away). */
	void StopAfter(UWorld* World, UParticleSystemComponent* Spray, float Seconds)
	{
		if (!Spray)
		{
			return;
		}
		TWeakObjectPtr<UParticleSystemComponent> Weak(Spray);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
		{
			if (UParticleSystemComponent* PSC = Weak.Get())
			{
				PSC->Deactivate();
			}
		}), Seconds, false);
	}

	/** First wall, floor or prop between From and To (bodies and pawns are skipped). */
	bool TraceSurface(UWorld* World, const FVector& From, const FVector& To, FHitResult& Hit)
	{
		FCollisionObjectQueryParams Objects(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(DHBlood), false);
		return World->LineTraceSingleByObjectType(Hit, From, To, Objects, Params) && !Cast<APawn>(Hit.GetActor());
	}
}

namespace DHFX
{
	void BloodHit(const UObject* WorldContext, const FVector& At, const FVector& ShotDir, float Scale, bool bSound)
	{
		UWorld* World = CosmeticWorld(WorldContext);
		if (!World)
		{
			return;
		}
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		const FVector Dir = ShotDir.GetSafeNormal();
		if (UParticleSystem* Spray = DHAssets::Load(Art->BloodHitFX))
		{
			// the spray leaves the body on the far side, along the shot
			StopAfter(World, UGameplayStatics::SpawnEmitterAtLocation(World, Spray, At, Dir.Rotation(), FVector(Scale), true, EPSCPoolMethod::AutoRelease), 0.25f);
		}
		else if (UNiagaraSystem* Fallback = DHAssets::Load(Art->FleshImpactFX))
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Fallback, At, (-Dir).Rotation(), FVector(Scale), true);
		}
		const double Now = World->GetRealTimeSeconds();
		if (bSound && Now - GLastFleshSound > 0.05)
		{
			GLastFleshSound = Now;
			DHAssets::PlaySound3D(World, DHAssets::Load(Art->FleshHitSound), At, 1800.f, 0.7f);
		}
		// splatter on what is behind, up to 2.5 m away, and drops on the floor below
		FHitResult Hit;
		if (!Dir.IsNearlyZero() && TraceSurface(World, At + Dir * 20.f, At + Dir * 250.f * Scale, Hit))
		{
			const float Near = 1.f - Hit.Time;
			PutDecal(World, Pick(Art->BloodSplatDecals), Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(35.f, 70.f) * Scale * (0.6f + 0.6f * Near), 45.f);
		}
		if (FMath::FRand() < 0.6f && TraceSurface(World, At, At - FVector(0.f, 0.f, 400.f), Hit))
		{
			PutDecal(World, Pick(Art->BloodSplatDecals), Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(20.f, 40.f) * Scale, 45.f);
		}
	}

	void BloodBurstAttached(USceneComponent* Parent, FName Bone, float Scale)
	{
		UWorld* World = Parent ? CosmeticWorld(Parent) : nullptr;
		if (!World)
		{
			return;
		}
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		if (UParticleSystem* Spray = DHAssets::Load(Art->BloodHitFX))
		{
			// the stump pumps for a while
			StopAfter(World, UGameplayStatics::SpawnEmitterAttached(Spray, Parent, Bone, FVector::ZeroVector, FRotator(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(0.f, 360.f), 0.f),
				FVector(Scale), EAttachLocation::SnapToTarget, true, EPSCPoolMethod::None), 1.2f);
		}
		else if (UNiagaraSystem* Fallback = DHAssets::Load(Art->GoreFX.IsNull() ? Art->FleshImpactFX : Art->GoreFX))
		{
			UNiagaraFunctionLibrary::SpawnSystemAttached(Fallback, Parent, Bone, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale),
				EAttachLocation::SnapToTarget, true, ENCPoolMethod::None);
		}
	}

	void BloodPool(const UObject* WorldContext, const FVector& At, float Radius)
	{
		UWorld* World = CosmeticWorld(WorldContext);
		FHitResult Hit;
		if (World && TraceSurface(World, At + FVector(0.f, 0.f, 60.f), At - FVector(0.f, 0.f, 300.f), Hit))
		{
			PutDecal(World, Pick(UDHAssetSettings::Get()->BloodPoolDecals), Hit.ImpactPoint, Hit.ImpactNormal, Radius * FMath::FRandRange(0.8f, 1.2f), 90.f);
		}
	}

	void BulletHole(const UObject* WorldContext, const FVector& At, const FVector& Normal)
	{
		UWorld* World = CosmeticWorld(WorldContext);
		const UDHAssetSettings* Art = UDHAssetSettings::Get();
		if (!World || Art->BulletHoleDecals.Num() == 0 || Normal.IsNearlyZero())
		{
			return;
		}
		// the caller may only know the shot direction: find the real surface and its normal
		const FVector N = Normal.GetSafeNormal();
		FHitResult Hit;
		if (TraceSurface(World, At + N * 8.f, At - N * 12.f, Hit) && Hit.GetComponent())
		{
			PutDecal(World, Pick(Art->BulletHoleDecals), Hit.ImpactPoint, Hit.ImpactNormal, FMath::FRandRange(5.5f, 7.5f), 40.f, GHoles, Hit.GetComponent());
		}
	}

	void Scorch(const UObject* WorldContext, const FVector& At, float Radius)
	{
		UWorld* World = CosmeticWorld(WorldContext);
		FHitResult Hit;
		if (World && TraceSurface(World, At + FVector(0.f, 0.f, 80.f), At - FVector(0.f, 0.f, 300.f), Hit))
		{
			PutDecal(World, DHAssets::Load(UDHAssetSettings::Get()->ScorchDecal), Hit.ImpactPoint, Hit.ImpactNormal, Radius, 120.f);
		}
	}

	void Corpse(USkeletalMeshComponent* Body, float PoolRadius)
	{
		UWorld* World = Body ? CosmeticWorld(Body) : nullptr;
		if (!World)
		{
			return;
		}
		// a ragdoll leaves its component behind: follow the hips
		TWeakObjectPtr<USkeletalMeshComponent> Weak(Body);
		auto Hips = [Weak]() -> TOptional<FVector>
		{
			USkeletalMeshComponent* Mesh = Weak.Get();
			if (!Mesh)
			{
				return {};
			}
			return Mesh->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? Mesh->GetBoneLocation(TEXT("pelvis")) : Mesh->Bounds.Origin;
		};
		FTimerHandle Thud, Pool;
		World->GetTimerManager().SetTimer(Thud, FTimerDelegate::CreateLambda([Hips, Weak]()
		{
			if (const TOptional<FVector> At = Hips())
			{
				PlayRandom(Weak.Get(), UDHAssetSettings::Get()->BodyFallSounds, *At, 1600.f, 0.8f);
			}
		}), 0.45f, false);
		World->GetTimerManager().SetTimer(Pool, FTimerDelegate::CreateLambda([Hips, Weak, PoolRadius]()
		{
			if (const TOptional<FVector> At = Hips())
			{
				BloodPool(Weak.Get(), *At, PoolRadius);
			}
		}), 1.4f, false);
	}

	void PlayRandom(const UObject* WorldContext, const TArray<TSoftObjectPtr<USoundBase>>& Sounds, const FVector& At, float Falloff, float Volume)
	{
		if (Sounds.Num() > 0 && CosmeticWorld(WorldContext))
		{
			DHAssets::PlaySound3D(WorldContext, DHAssets::Load(Sounds[FMath::RandHelper(Sounds.Num())]), At, Falloff, Volume);
		}
	}
}
