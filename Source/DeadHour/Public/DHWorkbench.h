#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHWorkbench.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UPointLightComponent;

/**
 * Weapon workbench: press [F] to open the weapon editor and craft attachments
 * (optics, suppressor, laser, extended mag) and paint jobs from scrap and wood.
 * Built from engine shapes; a custom model can be set in Dead Hour Assets > World > Workbench Mesh.
 */
UCLASS()
class DEADHOUR_API ADHWorkbench : public AActor
{
	GENERATED_BODY()

public:
	ADHWorkbench();
	virtual void BeginPlay() override;

	/** How close a player must stand to use it (cm). */
	static constexpr float UseRange = 350.f;
	/** True if a workbench is within UseRange of Location. */
	static bool IsNearAny(const UWorld* World, const FVector& Location);
	static ADHWorkbench* Spawn(UWorld* World, const FTransform& Xform);
	/** Built by a player (the solo save keeps it), not one of the town's. */
	bool bPlayerBuilt = false;

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Top;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Visual;
	UPROPERTY(VisibleAnywhere) UPointLightComponent* Lamp;

protected:
	UStaticMeshComponent* AddPart(const TCHAR* Name, const FVector& Location, const FVector& Size, int32 Shape, const FLinearColor& Color);
	UPROPERTY() TArray<UStaticMeshComponent*> PlaceholderParts;
	// filled by the constructor, which runs for every instance
	TArray<FLinearColor> PartColors;
	TArray<uint8> PartShapes;
};
