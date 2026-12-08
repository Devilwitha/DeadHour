#include "DHAssetSettings.h"

#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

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
		FVector Scale = Size / Extent;
		if (bUniform)
		{
			const float S = FMath::Min(Scale.X, Scale.Y);
			Scale = FVector(S);
		}
		const FVector Center = Box.GetCenter();
		// move the mesh so its bounds' bottom-center is at the origin
		const FVector Offset(-Center.X * Scale.X, -Center.Y * Scale.Y, -Box.Min.Z * Scale.Z);
		return FTransform(FQuat::Identity, Offset, Scale);
	}

	void PlaySound3D(const UObject* WorldContext, USoundBase* Sound, const FVector& Location, float FalloffDistance, float Volume)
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
		UGameplayStatics::PlaySoundAtLocation(WorldContext, Sound, Location, Volume, 1.f, 0.f, Sound->AttenuationSettings ? nullptr : Att);
	}
}
