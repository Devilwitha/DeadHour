#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHCampaignActors.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Campaign finale: the rescue (a helicopter that comes down, or an armored truck that drives up). It comes in from
 * From to To over FlyTime seconds; every machine works out where it is from the replicated start time, so it
 * moves smoothly without movement updates. A ring of lights on the ground marks where to get in.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHRescueVehicle : public AActor
{
	GENERATED_BODY()

public:
	ADHRescueVehicle();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Server. Kind: 0 helicopter, 1 armored truck (DHCampaign::RescueKind). */
	static ADHRescueVehicle* Spawn(UWorld* World, uint8 Kind, const FVector& From, const FVector& To, float Seconds);
	/** It is down (or parked): survivors in the ring get away. */
	bool HasArrived() const { return Alpha() >= 1.f; }
	/** Survivors this close to To are in. */
	static constexpr float ZoneRadius = 650.f;

	UPROPERTY(ReplicatedUsing = OnRep_Look) uint8 Kind = 0;
	UPROPERTY(Replicated) FVector_NetQuantize From = FVector::ZeroVector;
	UPROPERTY(ReplicatedUsing = OnRep_Look) FVector_NetQuantize To = FVector::ZeroVector;
	UPROPERTY(Replicated) float ArriveStart = 0.f;
	UPROPERTY(Replicated) float FlyTime = 12.f;

protected:
	UFUNCTION() void OnRep_Look();
	void ApplyLook();
	/** 0..1 how far along the way in it is. */
	float Alpha() const;
	void Place();
	UStaticMeshComponent* AddPart(USceneComponent* Parent, const FVector& Center, const FVector& Size, const FLinearColor& Color, EDHShape Shape = EDHShape::Cube, const FRotator& Rotation = FRotator::ZeroRotator);

	UPROPERTY(VisibleAnywhere) USceneComponent* Root;
	/** The vehicle itself (the ring stays on the ground). */
	UPROPERTY(VisibleAnywhere) USceneComponent* Body;
	UPROPERTY(VisibleAnywhere) USceneComponent* Rotor;
	UPROPERTY(VisibleAnywhere) USceneComponent* Ring;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Beacon;
	UPROPERTY() TArray<UStaticMeshComponent*> Parts;
	bool bLookApplied = false;
	float Spin = 0.f;
};
