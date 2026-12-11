#include "DHFire.h"

#include "DHAssetSettings.h"
#include "DHTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
	UStaticMesh* FirePlaneMesh()
	{
		static UStaticMesh* Plane = nullptr;
		if (!Plane)
		{
			Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
			if (Plane)
			{
				Plane->AddToRoot();
			}
		}
		return Plane;
	}
}

UDHFireComponent::UDHFireComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDHFireComponent::Setup(float InSize, bool bInJet, float LightIntensity, float LightRadius)
{
	if (bBuilt || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	bBuilt = true;
	Size = InSize;
	bJet = bInJet;
	LightPower = LightIntensity;
	UMaterialInterface* Mat = DHAssets::Load(UDHAssetSettings::Get()->FireMaterial);
	UStaticMesh* Plane = FirePlaneMesh();
	if (!Plane)
	{
		return;
	}

	// The plane is 100 x 100 in X/Y facing +Z. A card stands up with roll 90 (its Y becomes height);
	// the material scrolls the flames along the plane's V so they rise.
	auto AddCard = [&](const FRotator& Rot, const FVector& Loc, const FVector& Scale)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(GetOwner());
		C->SetupAttachment(this);
		C->SetStaticMesh(Plane);
		DHAssets::MakeVisualOnly(C);
		C->SetCastShadow(false);
		C->RegisterComponent();
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(Scale);
		if (Mat)
		{
			C->SetMaterial(0, Mat);
		}
		else
		{
			DHAssets::Tint(C, FLinearColor(1.f, 0.45f, 0.1f));
		}
		C->SetVisibility(bLit);
		Cards.Add(C);
		BaseScales.Add(Scale);
	};
	if (bJet)
	{
		// two cards along +X, the flames scroll away from the nozzle
		const float W = Size * 0.28f;
		AddCard(FRotator(0.f, 90.f, 0.f), FVector(Size * 0.5f, 0.f, 0.f), FVector(W / 100.f, Size / 100.f, 1.f));
		AddCard(FRotator(90.f, 90.f, 0.f), FVector(Size * 0.5f, 0.f, 0.f), FVector(W / 100.f, Size / 100.f, 1.f));
	}
	else
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float W = Size * (i == 0 ? 0.8f : 0.65f);
			AddCard(FRotator(0.f, i * 60.f, 90.f), FVector(0.f, 0.f, Size * 0.5f), FVector(W / 100.f, Size / 100.f, 1.f));
		}
	}
	if (LightPower > 0.f)
	{
		Light = NewObject<UPointLightComponent>(GetOwner());
		Light->SetupAttachment(this);
		Light->RegisterComponent();
		Light->SetRelativeLocation(bJet ? FVector(Size * 0.4f, 0.f, 10.f) : FVector(0.f, 0.f, Size * 0.6f));
		Light->SetLightColor(FLinearColor(1.f, 0.5f, 0.18f));
		Light->SetAttenuationRadius(LightRadius);
		Light->SetCastShadows(false);
		Light->SetIntensity(0.f);
	}
	Time = FMath::FRand() * 10.f;
}

void UDHFireComponent::SetBurning(bool bBurning)
{
	bLit = bBurning;
	for (UStaticMeshComponent* C : Cards)
	{
		if (C)
		{
			C->SetVisibility(bLit);
		}
	}
	if (Light)
	{
		Light->SetIntensity(bLit ? LightPower : 0.f);
	}
	SetComponentTickEnabled(bLit && Cards.Num() > 0);
}

void UDHFireComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Time += DeltaTime;
	for (int32 i = 0; i < Cards.Num(); ++i)
	{
		if (!Cards[i])
		{
			continue;
		}
		const float F = 1.f + 0.13f * FMath::Sin(Time * 11.f + i * 2.1f) + 0.07f * FMath::Sin(Time * 23.f + i);
		const FVector S = BaseScales[i];
		Cards[i]->SetRelativeScale3D(FVector(S.X * (2.f - F * 0.9f + 0.1f), S.Y * F, S.Z));
	}
	if (Light)
	{
		const float N = 0.82f + 0.12f * FMath::Sin(Time * 17.f) + 0.06f * FMath::Sin(Time * 41.f);
		Light->SetIntensity(LightPower * N);
	}
}
