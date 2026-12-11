#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "DHFire.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Cheap flames: crossed cards of the engine plane with the additive Fire Material (Dead Hour Assets > Base),
 * flickering, with an optional warm light. Campfires, flame traps, burning infected and molotov fires use it.
 * Bottom center at the component's origin; a jet points along +X.
 */
UCLASS()
class DEADHOUR_API UDHFireComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UDHFireComponent();

	/** Build the cards: Size is the flame height (or jet length), LightIntensity 0 = no light. */
	void Setup(float Size, bool bJet = false, float LightIntensity = 0.f, float LightRadius = 900.f);
	void SetBurning(bool bBurning);
	bool IsBurning() const { return bLit; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	UPROPERTY() TArray<UStaticMeshComponent*> Cards;
	UPROPERTY() UPointLightComponent* Light = nullptr;
	TArray<FVector> BaseScales;
	float Size = 100.f;
	float LightPower = 0.f;
	float Time = 0.f;
	bool bJet = false;
	bool bLit = false;
	bool bBuilt = false;
};
