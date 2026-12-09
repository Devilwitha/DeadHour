#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"
#include "DHDamageTypes.generated.h"

/** Knife / rifle butt: Iron Fist doubles the cash for melee kills. */
UCLASS()
class DEADHOUR_API UDHMeleeDamage : public UDamageType
{
	GENERATED_BODY()
};

/** Grenades, bloaters, the Behemoth's slam: ignores the Armored zombie's riot gear. */
UCLASS()
class DEADHOUR_API UDHBlastDamage : public UDamageType
{
	GENERATED_BODY()
};
