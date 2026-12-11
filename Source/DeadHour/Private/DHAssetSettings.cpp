#include "DHAssetSettings.h"

#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogDHSound, Log, All);

UDHAssetSettings::UDHAssetSettings()
{
	CategoryName = TEXT("Game");
	SectionName = TEXT("Dead Hour Assets");
}

const FDHWeaponVisual* UDHAssetSettings::FindWeapon(EDHWeaponId Id) const
{
	const FDHWeaponVisual* V = Weapons.Find(Id);
	if (V && (!V->StaticMesh.IsNull() || !V->SkeletalMesh.IsNull()))
	{
		return V;
	}
	return nullptr;
}

namespace DHAssets
{
	FTransform FitMesh(const UStaticMesh* Mesh, const FVector& Size, bool bUniform)
	{
		if (!Mesh)
		{
			return FTransform::Identity;
		}
		const FBox Box = Mesh->GetBoundingBox();
		const FVector Extent = Box.GetSize().ComponentMax(FVector(1.f));
		// Stretched pieces (walls, barriers) are turned 90 degrees when the model's long side
		// runs across the target's long side, so a Y-long barrier still fills an X-long wall.
		const bool bTurn = !bUniform && ((Extent.X > Extent.Y) != (Size.X > Size.Y));
		const FVector LocalTarget = bTurn ? FVector(Size.Y, Size.X, Size.Z) : Size;
		FVector Scale = LocalTarget / Extent;
		if (bUniform)
		{
			const float S = FMath::Min(Scale.X, Scale.Y);
			Scale = FVector(S);
		}
		const FQuat Rot = bTurn ? FRotator(0.f, 90.f, 0.f).Quaternion() : FQuat::Identity;
		// move the mesh so its bounds' bottom-center is at the origin
		const FVector Center = Box.GetCenter();
		FVector Offset = -Rot.RotateVector(FVector(Center.X * Scale.X, Center.Y * Scale.Y, 0.f));
		Offset.Z = -Box.Min.Z * Scale.Z;
		return FTransform(Rot, Offset, Scale);
	}

	void PlaySound3D(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float FalloffDistance, float Volume, float Pitch)
	{
		if (!Sound || !WorldContext)
		{
			return;
		}
		// one rooted attenuation object per falloff distance (rounded to 500cm)
		static TMap<int32, USoundAttenuation*> Cache;
		const int32 Key = FMath::Max(1, FMath::RoundToInt(FalloffDistance / 500.f));
		USoundAttenuation*& Att = Cache.FindOrAdd(Key);
		if (!Att)
		{
			Att = NewObject<USoundAttenuation>();
			Att->AddToRoot();
			Att->Attenuation.bAttenuate = true;
			Att->Attenuation.bSpatialize = true;
			Att->Attenuation.FalloffDistance = Key * 500.f;
		}
		UE_LOG(LogDHSound, Verbose, TEXT("3D %s vol %.2f pitch %.2f falloff %.0f"), *Sound->GetName(), Volume, Pitch, FalloffDistance);
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, Pitch, 0.f, Sound->AttenuationSettings ? nullptr : Att);
	}

	void PlaySound2D(const UObject* WorldContext, USoundBase* Sound, float Volume, float Pitch)
	{
		if (!Sound || !WorldContext)
		{
			return;
		}
		UE_LOG(LogDHSound, Verbose, TEXT("2D %s vol %.2f pitch %.2f"), *Sound->GetName(), Volume, Pitch);
		UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume, Pitch);
	}

	USoundBase* LoadRandom(const TArray<TSoftObjectPtr<USoundBase>>& Sounds)
	{
		return Sounds.Num() > 0 ? Load(Sounds[FMath::RandHelper(Sounds.Num())]) : nullptr;
	}
}
