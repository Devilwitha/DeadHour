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
	/** Picks one of the kind's models (Container Models), rolled when it spawns. */
	UPROPERTY(ReplicatedUsing = OnRep_State) uint8 Look = 0;

	/** Server only. */
	UPROPERTY() TArray<FDHItemStack> Contents;

	void Refill();
	void LootBy(ADHCharacter* Looter);
	/** Server only: empties it (looks searched) and hands over what was inside, for NPCs that ransack it. */
	TArray<FDHItemStack> TakeAll();
	/** Server only: puts these in (it no longer looks searched), for NPCs that bring loot home. */
	void Stock(const TArray<FDHItemStack>& Items);
	FString GetLabel() const;

	static ADHLootContainer* SpawnBag(UWorld* World, const FVector& Location, const TArray<FDHItemStack>& Items);
	/** InLook picks the model (Container Models) instead of a random one. */
	static ADHLootContainer* SpawnContainer(UWorld* World, EDHContainer Kind, const FTransform& Xform, int32 InLook = -1);
	/** Half its height: containers are placed by their center, this far above the floor. */
	static float HalfHeight(EDHContainer Kind);

protected:
	UFUNCTION() void OnRep_State();
	void ApplyVisuals();
	void Roll(EDHItem Item, float Chance, int32 Min, int32 Max);
	/** One kind of seeds. */
	void RollSeeds(float Chance);
};
