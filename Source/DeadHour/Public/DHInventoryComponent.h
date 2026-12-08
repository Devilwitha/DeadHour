#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DHTypes.h"
#include "DHInventoryComponent.generated.h"

/** Simple stack based inventory, replicated to the owning client. */
UCLASS(ClassGroup = (DeadHour), meta = (BlueprintSpawnableComponent))
class DEADHOUR_API UDHInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDHInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Inventory")
	TArray<FDHItemStack> Items;

	UFUNCTION(BlueprintPure, Category = "Inventory")
	int32 GetCount(EDHItem Item) const;

	/** Server only. */
	void Add(EDHItem Item, int32 Count);
	/** Server only. Removes up to Count, returns how many were removed. */
	int32 Remove(EDHItem Item, int32 Count);
	bool Has(EDHItem Item, int32 Count) const { return GetCount(Item) >= Count; }
	/** First weapon item in the bag or None. */
	EDHItem FirstSpareWeapon() const;
};
