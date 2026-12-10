#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTypes.h"
#include "DHCityGenerator.generated.h"

class UInstancedStaticMeshComponent;
class UPrimitiveComponent;
class UStaticMesh;

/**
 * Procedural ruined city, built from instanced meshes so it costs a handful of draw calls.
 * The seed replicates; every machine builds identical geometry, only the server spawns loot/spawns.
 * Layout: a grid of blocks, each one a district: a fortified military base in the center (best loot,
 * PvP hotspot), downtown towers around it, then houses you can walk into, a hospital, a gas station,
 * an industrial container yard, construction sites and parks. Streets carry wrecks, roadblocks
 * (always with a gap) and street lamps; open outskirts are where the horde gathers.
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

	enum class EDistrict : uint8 { Military, Downtown, Residential, Industrial, Construction, Park, Hospital, GasStation };
	/** Center of the first block of that district; false if this city has none. */
	bool FindDistrict(EDistrict Kind, FVector& OutCenter) const;
	/** Center of the first house the city placed (ground level); false if there is none. */
	bool FindHouse(FVector& OutCenter, float& OutYaw) const;

	/** Top view footprint of something big, for the map (filled while the city is built, on every machine). */
	struct FMapShape { FVector2D Center; FVector2D Half; float Yaw = 0.f; uint8 Kind = 0; };
	enum EMapKind : uint8 { MapBuilding, MapHouse, MapMilitary, MapIndustrial, MapGreen, MapHospital, MapFrame };
	const TArray<FMapShape>& GetMapShapes() const { return MapShapes; }
	/** District of block (bx, by); Residential when out of range or not built yet. */
	EDistrict GetDistrict(int32 bx, int32 by) const;
	bool IsGenerated() const { return bGenerated; }
	/** The city of this world, if there is one. */
	static ADHCityGenerator* Find(const UWorld* World);

	UPROPERTY(EditAnywhere, Category = "City") int32 GridSize = 7;
	UPROPERTY(EditAnywhere, Category = "City") float BlockSize = 4200.f;
	UPROPERTY(EditAnywhere, Category = "City") float StreetWidth = 1400.f;

protected:
	UFUNCTION() void OnRep_Seed();
	void BuildGeometry();
	void SpawnGameplayActors();
	/** Server, a moment after the build (physics has the houses then): loot on the floors inside the houses. */
	void SpawnInteriorLoot();
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, bool bCollision);
	void AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Center, const FVector& Size, float Yaw = 0.f);
	/** Instanced component for a custom model, created on demand (collision copied from CollisionFrom if given). */
	UInstancedStaticMeshComponent* GetCustomISM(UStaticMesh* Mesh, const UPrimitiveComponent* CollisionFrom = nullptr);
	/** Places a custom model fitted (uniformly) into a footprint, bottom at BottomCenter. */
	void AddFitted(UStaticMesh* Mesh, const FVector& BottomCenter, const FVector& Footprint, float Yaw);

	// ---- building blocks of the layout (all deterministic, driven by Rng) ----
	void AssignDistricts();
	void BuildMilitary(const FVector& C);
	void BuildDowntown(float MinX, float MinY, float DistFromCenter);
	void BuildResidential(const FVector& C);
	void BuildIndustrial(const FVector& C);
	void BuildConstruction(const FVector& C);
	void BuildPark(const FVector& C);
	void BuildHospital(const FVector& C);
	void BuildGasStation(const FVector& C);
	void BuildStreetFurniture(const FVector& C, EDistrict District);
	void BuildStreets();
	/** A plain building (box + window bands) with 1-2 loot spots along its front. */
	void AddBoxBuilding(const FVector& BottomCenter, const FVector& Size, float Yaw, UInstancedStaticMeshComponent* ISM, int32 NumLoot);
	/** Set dressing at its own size, bottom-center at Location. */
	void AddProp(EDHProp Prop, const FVector& Location, float Yaw, float Scale = 1.f, float Roll = 0.f);
	/** A wrecked car; Tilt leans it over, bFlip puts it on its roof. */
	void AddCar(const FVector& Center, float Yaw, float Tilt = 0.f, bool bFlip = false);
	/** Street lamp at the sidewalk, arm pointing along Out. */
	void AddLamp(const FVector& Base, const FVector& Out, bool bBroken);
	void AddTree(const FVector& Base, float Size);
	void AddLoot(const FVector& Location, float Yaw, EDHContainer Kind);
	void AddMapShape(const FVector& Center, const FVector2D& Size, float Yaw, uint8 Kind);

	// ---- enterable houses ----
	struct FKitPart { UStaticMesh* Mesh = nullptr; FTransform Xform; const UPrimitiveComponent* Template = nullptr; };
	struct FKit
	{
		TArray<FKitPart> Parts;
		/** Unit-cube transforms of the stair ramps (invisible collision). */
		TArray<FTransform> Ramps;
		const UPrimitiveComponent* RampTemplate = nullptr;
		FBox Bounds = FBox(ForceInit);
		/** Walkable floor slabs (kit space). */
		TArray<FBox> Floors;
	};
	void LoadKits();
	/** Footprint of a kit turned by Yaw (multiples of 90). */
	FVector2D KitFootprint(const FKit& Kit, float Yaw) const;
	/** Places a kit, its footprint centered on BottomCenter. */
	void AddKit(const FKit& Kit, const FVector& BottomCenter, float Yaw);

	UPROPERTY(ReplicatedUsing = OnRep_Seed) int32 Seed = 0;

	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* GroundISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* RoadISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* PatchISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* LineISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* CrosswalkISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* SidewalkISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* GrassISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_A;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_B;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* BuildingISM_C;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* HospitalISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* WindowISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* CarISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* DebrisISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* ConcreteISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* MilitaryISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* MetalISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* RedISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* LightISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* TrunkISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* CrownISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* PropISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* RampISM;

	bool bGenerated = false;
	FRandomStream Rng;

	UPROPERTY() TArray<UInstancedStaticMeshComponent*> CustomISMs;
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> CustomISMLookup;
	TArray<UStaticMesh*> BuildingModels;
	TArray<UStaticMesh*> CarModels;
	TMap<EDHProp, UStaticMesh*> PropModels;
	/** Keeps the house Blueprints (and so their part templates) loaded. */
	UPROPERTY() TArray<UClass*> KitClasses;
	TArray<FKit> Kits;

	TArray<uint8> BlockDistricts;
	TArray<FMapShape> MapShapes;

	// Filled by BuildGeometry (deterministic), consumed by the server for gameplay actors
	struct FLootSpot { FTransform Xform; uint8 Kind; };
	TArray<FLootSpot> LootSpots;
	TArray<FVector> PlayerSpawnSpots;
	/** Weapon workbenches (floor transforms). */
	TArray<FTransform> WorkbenchSpots;
	/** Explosive barrels beside some car wrecks (bottom of the barrel). */
	TArray<FTransform> BarrelSpots;
	/** Floors inside the houses (world): loot goes there once physics knows the houses. */
	struct FFloorSpot { FTransform Xform; FVector2D Half; int32 Count; };
	TArray<FFloorSpot> InteriorFloors;
	/** Ground-level center and yaw of every house. */
	TArray<FTransform> HouseSpots;
	/** Street spots kept clear of wrecks (roadblock gaps). */
	TArray<FVector> ClearSpots;
	FTimerHandle InteriorTimer;
};
