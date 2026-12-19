#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DHCookList.generated.h"

/**
 * Brings the art that Dead Hour Assets points at into the packaged game. Those settings live in config, which the
 * cooker does not follow; it does follow soft references of the packages it cooks. This asset sits in /Game/DeadHour
 * (always cooked) and lists every asset path the config files name, so exactly those get cooked, with their
 * dependencies, instead of whole pack folders. Scripts/SetupAssets.py fills it in; nothing loads it in game.
 */
UCLASS(BlueprintType)
class DEADHOUR_API UDHCookList : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Cook")
	TArray<FSoftObjectPath> Assets;
};
