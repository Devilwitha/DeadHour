#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UVolumetricCloudComponent;
class USceneCaptureComponent2D;
class UParticleSystemComponent;
class UAudioComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class USoundBase;

/** Local (non replicated) sky + sun/moon driven by the replicated time of day, and the weather
 *  (clouds, mist, rain that stays out from under roofs, thunder and lightning, rain and wind sounds). */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHEnvironment : public AActor
{
	GENERATED_BODY()

public:
	ADHEnvironment();
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere) UDirectionalLightComponent* Sun;
	UPROPERTY(VisibleAnywhere) USkyAtmosphereComponent* Sky;
	UPROPERTY(VisibleAnywhere) USkyLightComponent* SkyLight;
	UPROPERTY(VisibleAnywhere) UExponentialHeightFogComponent* Fog;
	UPROPERTY(VisibleAnywhere) UPostProcessComponent* PostProcess;
	UPROPERTY(VisibleAnywhere) UVolumetricCloudComponent* Clouds;
	/** Looks straight down over the camera: what is above each raindrop (the rain materials read it). */
	UPROPERTY(VisibleAnywhere) USceneCaptureComponent2D* RainDepth;

protected:
	virtual void BeginPlay() override;

private:
	void SetupWeather();
	void TickWeather(float DeltaSeconds, const class ADHGameState* GS, const FVector& CameraLocation);
	void UpdateRainMask(const FVector& CameraLocation, bool bForce);

	/** Drops close by with splashes on the ground (CPU, collides), the curtain of rain further out (GPU),
	 *  and drifting mist for storms and fog. */
	UPROPERTY() UParticleSystemComponent* RainFX = nullptr;
	UPROPERTY() UParticleSystemComponent* HeavyFX = nullptr;
	UPROPERTY() UParticleSystemComponent* MistFX = nullptr;
	bool bMobileWeather = false;
	UPROPERTY() UAudioComponent* RainSound = nullptr;
	UPROPERTY() UAudioComponent* WindSound = nullptr;
	/** The city's own sound under the weather: birds, breeze, night wind. */
	UPROPERTY() UAudioComponent* BirdSound = nullptr;
	UPROPERTY() UAudioComponent* BreezeSound = nullptr;
	UPROPERTY() UAudioComponent* NightSound = nullptr;
	/** The birds fall silent while the horde is out and come back slowly after it. */
	float BirdsFade = 1.f;
	float NextAmbientShot = 0.f;
	UPROPERTY() UMaterialInstanceDynamic* CloudMID = nullptr;
	UPROPERTY() class UStaticMeshComponent* Dome = nullptr;
	UPROPERTY() UMaterialInstanceDynamic* DomeMID = nullptr;
	UPROPERTY() UMaterialParameterCollection* RainParams = nullptr;
	/** 0 under the open sky .. 1 under a roof (muffles rain and wind). */
	float Indoor = 0.f;
	float IndoorTarget = 0.f;
	float IndoorCheckTimer = 0.f;
	FVector LastMaskCapture = FVector(1e9f);
	float MaskCaptureTimer = 0.f;
	float NextThunder = 0.f;
	float ThunderAt = -1.f;
	float ThunderVolume = 1.f;
	bool bThunderFar = false;
	float FlashStart = -10.f;
	bool bWeatherReady = false;

	float SkyRecaptureTimer = 0.f;
	/** Night event look (fog, blood moon, toxic), faded in and out. */
	float EventBlend = 0.f;
	/** How far the moon has risen (0 while the sun lights the world). */
	float MoonFade = 0.f;
	EDHNightEvent ShownEvent = EDHNightEvent::None;
};
