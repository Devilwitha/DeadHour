#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHCityGenerator.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Procedural ruined city, built from instanced engine cubes so it costs a handful of draw calls.
 * The seed replicates; every machine builds identical geometry, only the server spawns loot/spawns.
 * Layout: grid of blocks with buildings, alleys, wrecked cars, a fortified military zone in the center
 * (best loot -> PvP hotspot) and open outskirts where the horde gathers.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHCityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ADHCityGenerator();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server: pick seed, build geometry, spawn gameplay actors. */
	void ServerGenerate(int32 InSeed);
	float GetHalfExtent() const;

	UPROPERTY(EditAnywhere, Category = "City") int32 GridSize = 7;
	UPROPERTY(EditAnywhere, Category = "City") float BlockSize = 4200.f;
	UPROPERTY(EditAnywhere, Category = "City") float StreetWidth = 1400.f;

protected:
	UFUNCTION() void OnRep_Seed();
	void BuildGeometry();
	void SpawnGameplayActors();
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, bool bCollision);
	void AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, float Yaw = 0.f);
	/** Instanced component for a custom model, created on demand. */
	UInstancedStaticMeshComponent* GetCustomISM(UStaticMesh* Mesh);
	/** Places a custom model fitted (uniformly) into a footprint, bottom at BottomCenter. */
	void AddFitted(UStaticMesh* Mesh, const FVector& BottomCenter, const FVector& Footprint, float Yaw);

	UPROPERTY(ReplicatedUsing = OnRep_Seed) int32 Seed = 0;

	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* GroundISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* RoadISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* LineISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* SidewalkISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_A;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_B;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_C;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* WindowISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* CarISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* DebrisISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* MilitaryISM;

	bool bGenerated = false;

	UPROPERTY() TArray<UInstancedStaticMeshComponent*> CustomISMs;
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> CustomISMLookup;
	TArray<UStaticMesh*> BuildingModels;
	TArray<UStaticMesh*> CarModels;

	// Filled by BuildGeometry (deterministic), consumed by the server for gameplay actors
	struct FLootSpot { FTransform Xform; uint8 Kind; };
	TArray<FLootSpot> LootSpots;
	TArray<FVector> PlayerSpawnSpots;
	/** Weapon workbenches (floor transforms). */
	TArray<FTransform> WorkbenchSpots;
	/** Explosive barrels beside some car wrecks (bottom of the barrel). */
	TArray<FTransform> BarrelSpots;
};
