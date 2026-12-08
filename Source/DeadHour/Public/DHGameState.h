#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "DHTypes.h"
#include "DHGameState.generated.h"

UCLASS()
class DEADHOUR_API ADHGameState : public AGameState
{
	GENERATED_BODY()

public:
	ADHGameState();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** 0..24 hours. Clients extrapolate locally between replication updates. */
	UPROPERTY(Replicated, BlueprintReadOnly) float TimeOfDay = 8.f;
	/** In-game hours per real second, set by the game mode for the current phase. */
	UPROPERTY(Replicated, BlueprintReadOnly) float HoursPerSecond = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) EDHPhase Phase = EDHPhase::Day;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 DayNumber = 1;
	UPROPERTY(Replicated, BlueprintReadOnly) float PhaseTimeRemaining = 0.f;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 ZombiesAlive = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) int32 HordeRemaining = 0;
	UPROPERTY(Replicated, BlueprintReadOnly) bool bBuildingAllowed = false;

	bool IsNight() const { return TimeOfDay >= 19.5f || TimeOfDay < 5.5f; }

	/** Kill feed / phase announcements to everyone. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastAnnounce(const FString& Text, FLinearColor Color);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastHordeStart();
};
