#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DHSurvivalComponent.generated.h"

class AController;

/** DayZ-style vitals: health, hunger, thirst, stamina, bleeding and infection. Server authoritative. */
UCLASS(ClassGroup = (DeadHour), meta = (BlueprintSpawnableComponent))
class DEADHOUR_API UDHSurvivalComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDHSurvivalComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float Health = 100.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float Hunger = 100.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float Thirst = 100.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float Stamina = 100.f;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") bool bBleeding = false;
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") bool bInfected = false;
	/** Armor vest (0..100): soaks 60% of incoming damage until used up. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float Armor = 0.f;
	/** Max health replicated for the HUD (Juggernaut perk raises it). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Survival") float MaxHealthRep = 100.f;

	UPROPERTY(EditAnywhere, Category = "Survival") float MaxHealth = 100.f;
	/** Seconds until hunger is fully drained. */
	UPROPERTY(EditAnywhere, Category = "Survival") float HungerDuration = 1500.f;
	/** Seconds until thirst is fully drained. */
	UPROPERTY(EditAnywhere, Category = "Survival") float ThirstDuration = 1000.f;

	/** Set by the owning character every frame on the server while sprinting. */
	bool bDrainStamina = false;
	/** Marathon perk: < 1 drains slower. */
	float StaminaDrainScale = 1.f;

	void SetMaxHealth(float NewMax);

	bool IsDead() const { return Health <= 0.f; }

	/** Server only. Returns true if this damage killed the owner. */
	bool ApplyDamage(float Amount, AController* InstigatedBy);
	void Heal(float Amount);
	void Eat(float Amount)   { Hunger = FMath::Min(100.f, Hunger + Amount); }
	void Drink(float Amount) { Thirst = FMath::Min(100.f, Thirst + Amount); }
	void StopBleeding()      { bBleeding = false; }
	void Cure()              { bInfected = false; }
	void ResetVitals();

private:
	float StaminaRegenDelay = 0.f;
	TWeakObjectPtr<AController> LastInstigator;
};
