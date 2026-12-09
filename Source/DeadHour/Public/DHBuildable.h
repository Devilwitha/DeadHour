#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHBuildable.generated.h"

class UStaticMeshComponent;

/** Player-built defence: walls block zombies (they have to break through), spikes damage everything walking over them. */
UCLASS()
class DEADHOUR_API ADHBuildable : public AActor
{
	GENERATED_BODY()

public:
	ADHBuildable();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;
	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Visual;

	UPROPERTY(ReplicatedUsing = OnRep_Piece, BlueprintReadOnly) EDHBuildPiece Piece = EDHBuildPiece::WoodWall;
	UPROPERTY(ReplicatedUsing = OnRep_Health, BlueprintReadOnly) float Health = 100.f;
	float MaxHealth = 100.f;
	/** Engineer perk: more health than the plain piece. */
	UPROPERTY(Replicated) float HealthScale = 1.f;

	bool BlocksPath() const { return DHData::GetBuild(Piece).bBlocksPath; }

protected:
	UFUNCTION() void OnRep_Piece();
	UFUNCTION() void OnRep_Health();
	void ApplyVisuals();
	float SpikeTimer = 0.f;
};
