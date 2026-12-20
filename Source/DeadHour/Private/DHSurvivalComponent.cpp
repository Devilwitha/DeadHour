#include "DHSurvivalComponent.h"

#include "DHCharacter.h"
#include "DHGameState.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"

UDHSurvivalComponent::UDHSurvivalComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
	SetIsReplicatedByDefault(true);
}

void UDHSurvivalComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UDHSurvivalComponent, Health);
	DOREPLIFETIME_CONDITION(UDHSurvivalComponent, Hunger, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDHSurvivalComponent, Thirst, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UDHSurvivalComponent, Stamina, COND_OwnerOnly);
	DOREPLIFETIME(UDHSurvivalComponent, Armor);
	DOREPLIFETIME(UDHSurvivalComponent, MaxHealthRep);
	DOREPLIFETIME(UDHSurvivalComponent, bBleeding);
	DOREPLIFETIME_CONDITION(UDHSurvivalComponent, bInfected, COND_OwnerOnly);
}

void UDHSurvivalComponent::ResetVitals()
{
	Health = MaxHealth;
	Hunger = 100.f;
	Thirst = 100.f;
	Stamina = 100.f;
	bBleeding = false;
	bInfected = false;
	Armor = 0.f;
	MaxHealthRep = MaxHealth;
}

void UDHSurvivalComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || IsDead())
	{
		return;
	}

	// Last Stand and the campaign: no hunger or thirst, no bleeding out; in Last Stand health comes back a few
	// seconds after the last hit (in the campaign only medkits and bandages heal)
	if (ADHGameState::IsArcade(Owner))
	{
		Hunger = 100.f;
		Thirst = 100.f;
		bBleeding = false;
		bInfected = false;
		const ADHCharacter* Char = Cast<ADHCharacter>(Owner);
		if (ADHGameState::IsWaves(Owner) && Char && Owner->GetWorld()->GetTimeSeconds() - Char->LastHitTime > 4.f)
		{
			Heal(20.f * DeltaTime);
		}
		if (!ADHGameState::IsWaves(Owner))
		{
			// stamina still runs out when sprinting, nothing else wears them down
			if (bDrainStamina)
			{
				Stamina = FMath::Max(0.f, Stamina - 16.f * StaminaDrainScale * DeltaTime);
				StaminaRegenDelay = 1.0f;
			}
			else if (StaminaRegenDelay > 0.f)
			{
				StaminaRegenDelay -= DeltaTime;
			}
			else
			{
				Stamina = FMath::Min(100.f, Stamina + 15.f * DeltaTime);
			}
			return;
		}
	}

	const float Drain = ADHGameState::DifficultyOf(Owner).Drain;
	const float HungerMult = bInfected ? 1.6f : 1.f;
	Hunger = FMath::Max(0.f, Hunger - (100.f / HungerDuration) * HungerMult * Drain * DeltaTime);
	Thirst = FMath::Max(0.f, Thirst - (100.f / ThirstDuration) * (bDrainStamina ? 1.5f : 1.f) * Drain * DeltaTime);

	// Stamina: drains while sprinting, regenerates after a short delay. Low thirst slows regen.
	if (bDrainStamina)
	{
		Stamina = FMath::Max(0.f, Stamina - 16.f * StaminaDrainScale * DeltaTime);
		StaminaRegenDelay = 1.0f;
	}
	else if (StaminaRegenDelay > 0.f)
	{
		StaminaRegenDelay -= DeltaTime;
	}
	else
	{
		const float Regen = Thirst > 20.f ? 15.f : 6.f;
		Stamina = FMath::Min(100.f, Stamina + Regen * DeltaTime);
	}

	float HealthDelta = 0.f;
	if (Hunger <= 0.f) HealthDelta -= 1.0f;
	if (Thirst <= 0.f) HealthDelta -= 1.5f;
	if (bBleeding)     HealthDelta -= 1.2f;
	if (bInfected)     HealthDelta -= 0.35f;
	if (HealthDelta == 0.f && Hunger > 60.f && Thirst > 60.f)
	{
		HealthDelta += 0.6f; // well fed -> slow regen
	}

	if (HealthDelta < 0.f)
	{
		ApplyDamage(-HealthDelta * DeltaTime, LastInstigator.Get());
	}
	else if (HealthDelta > 0.f)
	{
		Heal(HealthDelta * DeltaTime);
	}
}

bool UDHSurvivalComponent::ApplyDamage(float Amount, AController* InstigatedBy)
{
	if (IsDead() || Amount <= 0.f)
	{
		return false;
	}
	if (InstigatedBy)
	{
		LastInstigator = InstigatedBy;
	}
	Health = FMath::Max(0.f, Health - Amount);
	if (IsDead())
	{
		if (ADHCharacter* Char = Cast<ADHCharacter>(GetOwner()))
		{
			// a campaign: down first, dead the third time (GoDown leaves them 1 health)
			if (Char->GoDown())
			{
				return false;
			}
			Char->Die(LastInstigator.Get());
		}
		return true;
	}
	return false;
}

void UDHSurvivalComponent::SetMaxHealth(float NewMax)
{
	MaxHealth = FMath::Max(1.f, NewMax);
	MaxHealthRep = MaxHealth;
	Health = FMath::Min(Health, MaxHealth);
}

void UDHSurvivalComponent::Heal(float Amount)
{
	if (!IsDead())
	{
		Health = FMath::Min(MaxHealth, Health + Amount);
	}
}
