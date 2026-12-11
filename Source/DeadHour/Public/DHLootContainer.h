#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHLootContainer.generated.h"

class UStaticMeshComponent;
class ADHCharacter;

/** Searchable container. Restocks every morning. Death bags use the same class. */
UCLASS()
class DEADHOUR_API ADHLootContainer : public AActor
{
	GENERATED_BODY()

public:
	ADHLootContainer();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	/** Custom model from Dead Hour Assets (Mesh stays as invisible collision box). */
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Visual;

	UPROPERTY(ReplicatedUsing = OnRep_State, EditAnywhere, BlueprintReadOnly) EDHContainer Kind = EDHContainer::Crate;
	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly) bool bEmpty = false;

	/** Server only. */
	UPROPERTY() TArray<FDHItemStack> Contents;

	void Refill();
	void LootBy(ADHCharacter* Looter);
	FString GetLabel() const;

	static ADHLootContainer* SpawnBag(UWorld* World, const FVector& Location, const TArray<FDHItemStack>& Items);
	static ADHLootContainer* SpawnContainer(UWorld* World, EDHContainer Kind, const FTransform& Xform);

protected:
	UFUNCTION() void OnRep_State();
	void ApplyVisuals();
	void Roll(EDHItem Item, float Chance, int32 Min, int32 Max);
	/** One kind of seeds. */
	void RollSeeds(float Chance);
};
