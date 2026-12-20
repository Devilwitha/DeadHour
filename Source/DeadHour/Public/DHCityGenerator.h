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
 * PvP hotspot), downtown towers around it, then houses, a hospital, a police station, a shopping street,
 * a gas station, an industrial container yard, construction sites and parks. Every building can be
 * entered: they are put together from modular walls, window and door frames with a stairwell up to the
 * roof (Survival Game Kit V2 build parts). Streets carry wrecks, roadblocks (always with a gap) and
 * street lamps; open outskirts are where the horde gathers.
 */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHCityGenerator : public AActor
{
	GENERATED_BODY()

public:
	ADHCityGenerator();
	/** Tag of the player starts the city puts on its outer ring. */
	static inline const FName CityStartTag = TEXT("DHCityStart");
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** Clients: moves the street lights to the working lamps around the camera at night. */
	virtual void Tick(float DeltaSeconds) override;

	/** Server: pick seed, build geometry, spawn gameplay actors. */
	void ServerGenerate(int32 InSeed);
	float GetHalfExtent() const;

	enum class EDistrict : uint8 { Military, Downtown, Residential, Industrial, Construction, Park, Hospital, GasStation, Police, Shops };
	/** Center of the first block of that district; false if this city has none. */
	bool FindDistrict(EDistrict Kind, FVector& OutCenter) const;
	/** Center of the first house the city placed (ground level); false if there is none. */
	bool FindHouse(FVector& OutCenter, float& OutYaw) const;
	/** Ground center, yaw and size of the Index-th walk-in building; false past the last one. */
	bool FindWalkIn(int32 Index, FVector& OutCenter, float& OutYaw, FVector& OutSize) const;
	int32 NumWalkIns() const { return WalkIns.Num(); }
	/** Shanty camps outside the city (center on the ground, yaw); looters live there. */
	const TArray<FTransform>& GetCampSpots() const { return CampSpots; }

	/** Top view footprint of something big, for the map (filled while the city is built, on every machine). */
	struct FMapShape { FVector2D Center; FVector2D Half; float Yaw = 0.f; uint8 Kind = 0; };
	enum EMapKind : uint8 { MapBuilding, MapHouse, MapMilitary, MapIndustrial, MapGreen, MapHospital, MapFrame };
	const TArray<FMapShape>& GetMapShapes() const { return MapShapes; }
	/** District of block (bx, by); Residential when out of range or not built yet. */
	EDistrict GetDistrict(int32 bx, int32 by) const;
	bool IsGenerated() const { return bGenerated; }
	/** The city of this world, if there is one. */
	static ADHCityGenerator* Find(const UWorld* World);

	// ---------------- Last Stand ----------------
	/** Server, before ServerGenerate: the walled arena of Last Stand takes the middle block's place. */
	void SetArena(bool bInArena) { bArena = bInArena; }
	bool IsArena() const { return bArena; }
	/** A barred gate in an inner wall, between the yards ZoneA and ZoneB; Normal points from A into B. */
	struct FArenaGate { FVector Center = FVector::ZeroVector; FVector Normal = FVector::ForwardVector; int32 ZoneA = 0; int32 ZoneB = 0; int32 Price = 0; };
	/** A hole in the outer wall where the infected climb in; Inward points into the yard. */
	struct FArenaBreach { FVector Center = FVector::ZeroVector; FVector Inward = FVector::ForwardVector; int32 Zone = 0; };
	/** Where a station stands (on the floor, facing into its yard). */
	struct FArenaSpot { FTransform Xform; EDHStation Kind = EDHStation::WallWeapon; EDHWeaponId Weapon = EDHWeaponId::None; EDHBoost Boost = EDHBoost::Tough; int32 Price = 0; int32 Zone = 0; };
	struct FArenaLayout
	{
		/** Half the size of the square the outer walls enclose. */
		float Half = 0.f;
		TArray<FArenaGate> Gates;
		TArray<FArenaBreach> Breaches;
		TArray<FArenaSpot> Spots;
		/** Yard of a point: 0 south-west (the start), 1 south-east, 2 north-west, 3 north-east; -1 outside the walls. */
		int32 ZoneOf(const FVector& P) const
		{
			if (FMath::Abs(P.X) > Half || FMath::Abs(P.Y) > Half) return -1;
			return (P.X >= 0.f ? 2 : 0) + (P.Y >= 0.f ? 1 : 0);
		}
	};
	/** Filled while the arena is built, on every machine. */
	const FArenaLayout& GetArena() const { return Arena; }

	UPROPERTY(EditAnywhere, Category = "City") int32 GridSize = 7;
	UPROPERTY(EditAnywhere, Category = "City") float BlockSize = 4200.f;
	UPROPERTY(EditAnywhere, Category = "City") float StreetWidth = 1400.f;

	/** Grid of the walk-in buildings: one wall piece wide, one storey high. */
	static constexpr float Module = 350.f;
	static constexpr float Storey = 280.f;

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
	/** A wrecked car; Tilt leans it over, bFlip puts it on its roof. Stream picks the model (the layout's Rng if null). */
	void AddCar(const FVector& Center, float Yaw, float Tilt = 0.f, bool bFlip = false, FRandomStream* Stream = nullptr);

	// ---- dressing: detail on top of the layout, from its own random stream (Deco) so adding to it never
	//      moves the buildings, streets or loot of a seed ----
	/** Set dressing at any scale (stretched cables and pipes); wall pieces are placed by their pivot. */
	void AddPropAt(EDHProp Prop, const FVector& Location, float Yaw, const FVector& Scale);
	/** One of the models of a kind of set dressing, picked by where it goes; null if it has none. */
	UStaticMesh* PickPropModel(EDHProp Prop, const FVector& Spot) const;
	/** Instanced component of a model for set dressing (created on demand). */
	UInstancedStaticMeshComponent* GetDecoISM(UStaticMesh* Mesh, bool bCollision, bool bShadow, float CullDistance);
	/** Flames (and on PC a warm light) standing on Base; drawn only, on every machine but a dedicated server. */
	void AddFire(const FVector& Base, float Size, float LightIntensity);
	/** Highways with the jams of the people who tried to leave, roadblocks, woods, rocks, shanty camps, the
	 *  skyline of the next city and mountains all around. */
	void BuildOutskirts();
	/** Cables across the shopping streets, burning wrecks, smoke over the city. */
	void DressStreets();
	/** Street lamp at the sidewalk, arm pointing along Out. */
	void AddLamp(const FVector& Base, const FVector& Out, bool bBroken);
	void AddTree(const FVector& Base, float Size);
	void AddLoot(const FVector& Location, float Yaw, EDHContainer Kind);
	void AddMapShape(const FVector& Center, const FVector2D& Size, float Yaw, uint8 Kind);
	void BuildPolice(const FVector& C);
	void BuildShops(const FVector& C);
	/** Last Stand: clears the middle of the city (small pieces only: the roads stay) and builds the arena there. */
	void BuildArena();
	/** Removes every small instance, fire and working lamp whose center lies within Extent of the city's center. */
	void ClearMiddle(float Extent);
	/** A street lamp that always works, its arm pointing along Out. */
	void AddArenaLamp(const FVector& Base, const FVector& Out);

	// ---- walk-in buildings ----
	enum class EStyle : uint8 { Stone, Wood, Metal, Bare };
	/** What a building is for: picks its loot and furniture. */
	enum class EUse : uint8 { General, Office, Home, Medical, Food, Police, Weapons, Military };
	enum class EPiece : uint8 { Wall, Window, Door, ShortWall };
	struct FWalkIn
	{
		/** Footprint center on the ground. */
		FVector Center = FVector::ZeroVector;
		/** Multiples of 90. */
		float Yaw = 0.f;
		/** Size in cells of Module. */
		int32 NX = 3;
		int32 NY = 3;
		int32 Storeys = 1;
		EStyle Style = EStyle::Stone;
		EUse Use = EUse::General;
		uint8 MapKind = MapBuilding;
		float WindowChance = 0.55f;
		/** The stairwell goes on up to the roof (with a parapet around it). */
		bool bRoofAccess = false;
		/** Only slabs, pillars and stairs (an unfinished building). */
		bool bShell = false;
		int32 LootPerStorey = 2;
		/** Sides that get a door on the ground floor: bit 0 -X, 1 +X, 2 -Y, 3 +Y (building space). */
		uint8 DoorSides = 0xF;
	};
	/** Builds a walk-in building: walls, windows and doors around every storey, floors, a stairwell in the
	 *  +Y/-X corner, furniture by use and floor spots for its loot. */
	void AddWalkIn(const FWalkIn& B);
	/** One wall piece standing on Bottom (world), running along the building's Y axis turned by Yaw. */
	void AddPiece(EStyle Style, EPiece Piece, const FVector& Bottom, float Yaw);
	/** Drawn-only instances of a custom model (floor tiles), no collision. */
	UInstancedStaticMeshComponent* GetVisualISM(UStaticMesh* Mesh);
	/** Tinted boxes standing in for a style's pieces (and its corner posts). */
	UInstancedStaticMeshComponent* StyleISM(EStyle Style) const;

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
	/** Static mesh parts of a Blueprint (its parents' parts first, overridden templates applied). */
	static void GatherBlueprintParts(UClass* Class, bool bSkipDoorLeaves, FKit& Kit);
	/** Footprint of a kit turned by Yaw (multiples of 90). */
	FVector2D KitFootprint(const FKit& Kit, float Yaw) const;
	/** Places a kit, its footprint centered on BottomCenter. */
	void AddKit(const FKit& Kit, const FVector& BottomCenter, float Yaw);

	UPROPERTY(ReplicatedUsing = OnRep_Seed) int32 Seed = 0;
	/** Replicates with the seed (same bunch), so clients build the arena too. */
	UPROPERTY(Replicated) bool bArena = false;
	FArenaLayout Arena;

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
	/** Walk-in buildings: hidden walkable slabs and stair ramps, the visible steps and the fallback walls. */
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* SlabISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* StepISM;
	UPROPERTY(VisibleAnywhere) UInstancedStaticMeshComponent* FloorISM;

	bool bGenerated = false;
	FRandomStream Rng;
	FRandomStream Deco;
	/** District of the block being built (walk-ins dress their fronts by it). */
	EDistrict CurrentDistrict = EDistrict::Residential;
	UPROPERTY() TArray<class UDHFireComponent*> Fires;
	/** Where the light comes out of the street lamps that still work. A few real lights (LampPool) follow the
	 *  camera from lamp to lamp at night; a light per lamp would cost too much, above all on phones. */
	TArray<FVector> LampLights;
	UPROPERTY(Transient) TArray<TObjectPtr<class USpotLightComponent>> LampPool;
	TArray<int32> LampPoolIndex;
	float LampAssignTimer = 0.f;

	UPROPERTY() TArray<UInstancedStaticMeshComponent*> CustomISMs;
	/** Material Swaps from the settings, loaded on first use. */
	UPROPERTY(Transient) TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> LoadedSwaps;
	bool bSwapsLoaded = false;
	/** Gives a new model's slots their swapped materials. */
	void ApplyMaterialSwaps(UInstancedStaticMeshComponent* ISM);
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> CustomISMLookup;
	TMap<UStaticMesh*, UInstancedStaticMeshComponent*> VisualISMLookup;
	/** Loaded pieces per EStyle (null = box stand-in). */
	struct FStyleMeshes { UStaticMesh* Pieces[4] = { nullptr, nullptr, nullptr, nullptr }; UStaticMesh* Floor = nullptr; };
	TArray<FStyleMeshes> Styles;
	/** Vehicle wrecks from Car Blueprints. */
	TArray<FKit> CarKits;
	TArray<UStaticMesh*> BuildingModels;
	TArray<UStaticMesh*> CarModels;
	TMap<EDHProp, TArray<UStaticMesh*>> PropModels;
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
	struct FFloorSpot { FTransform Xform; FVector2D Half; int32 Count; uint8 Use = 0; };
	TArray<FFloorSpot> InteriorFloors;
	/** Ground-level center and yaw of every house. */
	TArray<FTransform> HouseSpots;
	/** Ground center, yaw and size (X, Y, height) of every walk-in building. */
	struct FWalkInSpot { FTransform Xform; FVector Size; };
	TArray<FWalkInSpot> WalkIns;
	/** Street spots kept clear of wrecks (roadblock gaps). */
	TArray<FVector> ClearSpots;
	TArray<FTransform> CampSpots;
	FTimerHandle InteriorTimer;
};
