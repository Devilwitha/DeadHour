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

/** Local (non replicated) sky + sun/moon driven by the replicated time of day. */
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

private:
	float SkyRecaptureTimer = 0.f;
	/** Night event look (fog, blood moon, toxic), faded in and out. */
	float EventBlend = 0.f;
	EDHNightEvent ShownEvent = EDHNightEvent::None;
};
