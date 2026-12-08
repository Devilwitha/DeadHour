#include "DHInventoryComponent.h"

#include "Net/UnrealNetwork.h"

UDHInventoryComponent::UDHInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDHInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UDHInventoryComponent, Items, COND_OwnerOnly);
}

int32 UDHInventoryComponent::GetCount(EDHItem Item) const
{
	for (const FDHItemStack& Stack : Items)
	{
		if (Stack.Item == Item)
		{
			return Stack.Count;
		}
	}
	return 0;
}

void UDHInventoryComponent::Add(EDHItem Item, int32 Count)
{
	if (Item == EDHItem::None || Count <= 0)
	{
		return;
	}
	for (FDHItemStack& Stack : Items)
	{
		if (Stack.Item == Item)
		{
			Stack.Count += Count;
			return;
		}
	}
	Items.Add(FDHItemStack(Item, Count));
}

int32 UDHInventoryComponent::Remove(EDHItem Item, int32 Count)
{
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		if (Items[i].Item == Item)
		{
			const int32 Taken = FMath::Min(Count, Items[i].Count);
			Items[i].Count -= Taken;
			if (Items[i].Count <= 0)
			{
				Items.RemoveAt(i);
			}
			return Taken;
		}
	}
	return 0;
}

EDHItem UDHInventoryComponent::FirstSpareWeapon() const
{
	for (const FDHItemStack& Stack : Items)
	{
		if (DHData::WeaponFromItem(Stack.Item) != EDHWeaponId::None && Stack.Count > 0)
		{
			return Stack.Item;
		}
	}
	return EDHItem::None;
}
