#include "DHEnvironment.h"

#include "DHGameState.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/World.h"

ADHEnvironment::ADHEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetIntensity(6.f);
	Sun->SetDynamicShadowDistanceMovableLight(9000.f);

	Sky = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Sky"));
	Sky->SetupAttachment(RootComponent);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);
	Fog->SetFogDensity(0.02f);
	// no haze inside rooms: the fog starts a street's width away
	Fog->SetStartDistance(1200.f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(RootComponent);
	PostProcess->bUnbound = true;
	// Clamp auto exposure so nights actually get dark (flashlights matter)
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = 0.8f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 3.f;
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.5f;
	PostProcess->Settings.bOverride_ColorSaturation = true;
	PostProcess->Settings.ColorSaturation = FVector4(0.85f, 0.85f, 0.85f, 1.f); // washed-out post-apocalyptic grade
}

void ADHEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const ADHGameState* GS = GetWorld()->GetGameState<ADHGameState>();
	const float T = GS ? GS->TimeOfDay : 12.f;
	const bool bDay = T >= 6.f && T < 18.f;

	// Day: sun from horizon (6h) over zenith (12h) to horizon (18h). Night: a dim blue moon on the same arc.
	const float Arc = bDay ? (T - 6.f) / 12.f : FMath::Fmod(T + 6.f, 24.f) / 12.f;
	const float Pitch = -FMath::Sin(Arc * PI) * 75.f - 2.f;
	const float Yaw = FMath::Lerp(-90.f, 90.f, Arc);
	Sun->SetWorldRotation(FRotator(Pitch, Yaw, 0.f));

	// Smooth intensity around dusk/dawn
	const float SunUp = FMath::Clamp(FMath::Sin(Arc * PI) * 3.f, 0.f, 1.f);
	if (bDay)
	{
		Sun->SetIntensity(FMath::Lerp(0.6f, 6.f, SunUp));
		Sun->SetLightColor(FLinearColor::LerpUsingHSV(FLinearColor(1.f, 0.55f, 0.3f), FLinearColor(1.f, 0.96f, 0.9f), SunUp));
		SkyLight->SetIntensity(FMath::Lerp(0.3f, 1.f, SunUp));
		// by day the eye adapts when you step into a building; nights stay dark
		PostProcess->Settings.AutoExposureMinBrightness = FMath::Lerp(0.8f, 0.15f, SunUp);
		Fog->SetFogDensity(0.02f);
		Fog->SetFogInscatteringColor(FLinearColor(0.45f, 0.5f, 0.55f));
	}
	else
	{
		Sun->SetIntensity(0.25f);
		Sun->SetLightColor(FLinearColor(0.45f, 0.55f, 1.f));
		SkyLight->SetIntensity(0.08f);
		PostProcess->Settings.AutoExposureMinBrightness = 0.8f;
		Fog->SetFogDensity(0.045f);
		Fog->SetFogInscatteringColor(FLinearColor(0.02f, 0.03f, 0.05f));
	}

	// Horde night gets a red tinted fog
	if (GS && GS->Phase == EDHPhase::Horde)
	{
		Fog->SetFogInscatteringColor(FLinearColor(0.08f, 0.015f, 0.01f));
	}

	// night events
	const bool bEventTime = GS && (GS->Phase == EDHPhase::Dusk || GS->Phase == EDHPhase::Horde);
	const EDHNightEvent Event = bEventTime ? GS->NightEvent : EDHNightEvent::None;
	EventBlend = FMath::FInterpConstantTo(EventBlend, Event != EDHNightEvent::None ? 1.f : 0.f, DeltaSeconds, 0.25f);
	if (Event != EDHNightEvent::None)
	{
		ShownEvent = Event;
	}
	if (EventBlend > 0.f)
	{
		switch (ShownEvent)
		{
		case EDHNightEvent::Fog:
			// a thick grey wall: they come out of it as black shapes
			Fog->SetFogDensity(FMath::Lerp(Fog->FogDensity, 0.3f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.05f, 0.055f, 0.06f), EventBlend));
			break;
		case EDHNightEvent::BloodMoon:
			Sun->SetLightColor(FMath::Lerp(Sun->GetLightColor(), FLinearColor(0.95f, 0.2f, 0.1f), EventBlend));
			Sun->SetIntensity(FMath::Lerp(Sun->Intensity, 0.6f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.08f, 0.01f, 0.006f), EventBlend));
			break;
		case EDHNightEvent::Toxic:
			Fog->SetFogDensity(FMath::Lerp(Fog->FogDensity, 0.08f, EventBlend));
			Fog->SetFogInscatteringColor(FMath::Lerp(Fog->FogInscatteringLuminance, FLinearColor(0.05f, 0.09f, 0.01f), EventBlend));
			break;
		default:
			break;
		}
	}
}
