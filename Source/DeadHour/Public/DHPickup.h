#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHPickup.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class ADHCharacter;

UENUM()
enum class EDHPickupKind : uint8
{
	/** A magazine for each weapon you carry. */
	Ammo,
	Health,
	Cash,
	Grenade,
	Armor
};

/** Glowing supplies the infected drop. Walk over them to take them. Vanish after a while. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHPickup : public AActor
{
	GENERATED_BODY()

public:
	ADHPickup();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server. Amount: cash in $, health in HP, armor points (ammo / grenades ignore it). */
	static ADHPickup* Spawn(UWorld* World, EDHPickupKind Kind, const FVector& Location, int32 Amount = 0);

	UPROPERTY(VisibleAnywhere) USphereComponent* Trigger;
	/** Spins and bobs; the mesh is fitted inside it. */
	UPROPERTY(VisibleAnywhere) USceneComponent* Spinner;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Glow;

	UPROPERTY(ReplicatedUsing = OnRep_Kind) EDHPickupKind Kind = EDHPickupKind::Ammo;
	int32 Amount = 0;

protected:
	UFUNCTION() void OnRep_Kind();
	UFUNCTION() void OnOverlap(UPrimitiveComponent* Comp, AActor* Other, UPrimitiveComponent* OtherComp, int32 BodyIndex, bool bFromSweep, const FHitResult& Sweep);
	void ApplyLook();
	bool GiveTo(ADHCharacter* Char);

	float Age = 0.f;
	FVector BaseLocation = FVector::ZeroVector;
	bool bTaken = false;
};
