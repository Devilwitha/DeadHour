#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "DHPlayerState.generated.h"

UCLASS()
class DEADHOUR_API ADHPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly) int32 PlayerKills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ZombieKills = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 Deaths = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 NightsSurvived = 0;
};
