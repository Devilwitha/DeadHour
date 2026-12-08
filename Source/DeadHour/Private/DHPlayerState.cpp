#include "DHPlayerState.h"

#include "Net/UnrealNetwork.h"

void ADHPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADHPlayerState, PlayerKills);
	DOREPLIFETIME(ADHPlayerState, ZombieKills);
	DOREPLIFETIME(ADHPlayerState, Deaths);
	DOREPLIFETIME(ADHPlayerState, NightsSurvived);
}
