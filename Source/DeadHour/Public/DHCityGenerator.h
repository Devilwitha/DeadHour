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
	/** Server, before ServerGenerate: the walled arena of Last Stand takes the middle block's place; Map picks
	 *  its floor plan (DHArenaMap). */
	void SetArena(bool bInArena, uint8 InMap = 0) { bArena = bInArena; ArenaMap = InMap; }
	bool IsArena() const { return bArena; }
	/** A barred gate in an inner wall, between the yards ZoneA and ZoneB; Normal points from A into B. Price 0: an
	 *  open doorway (no bars, never shut). */
	struct FArenaGate { FVector Center = FVector::ZeroVector; FVector Normal = FVector::ForwardVector; int32 ZoneA = 0; int32 ZoneB = 0; int32 Price = 0; };
	/** A hole in the outer wall where the infected climb in; Inward points into the yard. */
	struct FArenaBreach { FVector Center = FVector::ZeroVector; FVector Inward = FVector::ForwardVector; int32 Zone = 0; };
	/** Where a station stands (on the floor, facing into its yard). */
	struct FArenaSpot { FTransform Xform; EDHStation Kind = EDHStation::WallWeapon; EDHWeaponId Weapon = EDHWeaponId::None; EDHBoost Boost = EDHBoost::Tough; int32 Price = 0; int32 Zone = 0; };
	/** The arena stands on a square of 16 x 16 cells of one wall piece (Module); every cell belongs to a yard or
	 *  lies outside. */
	static constexpr int32 ArenaCells = 16;
	static constexpr int32 MaxArenaZones = 16;
	struct FArenaLayout
	{
		/** Half the size of the square of cells. */
		float Half = 0.f;
		/** Which floor plan (DHArenaMap). */
		uint8 Map = 0;
		int32 NumZones = 0;
		/** Yard of every cell (Cells[X * ArenaCells + Y], X and Y counted from the -X/-Y corner); -1 outside the walls.
		 *  Yard 0 is where the survivors start. */
		int8 Cells[ArenaCells * ArenaCells];
		TArray<FArenaGate> Gates;
		TArray<FArenaBreach> Breaches;
		TArray<FArenaSpot> Spots;
		FArenaLayout() { FMemory::Memset(Cells, 0xFF, sizeof(Cells)); }
		/** Yard of a point; -1 outside the walls. */
		int32 ZoneOf(const FVector& P) const
		{
			if (Half <= 0.f) return -1;
			const int32 X = FMath::FloorToInt((P.X + Half) / (2.f * Half) * ArenaCells);
			const int32 Y = FMath::FloorToInt((P.Y + Half) / (2.f * Half) * ArenaCells);
			if (X < 0 || Y < 0 || X >= ArenaCells || Y >= ArenaCells) return -1;
			return Cells[X * ArenaCells + Y];
		}
	};
	/** Filled while the arena is built, on every machine. */
	const FArenaLayout& GetArena() const { return Arena; }

	// ---------------- Campaign ----------------
	/** Server, before ServerGenerate: this city is a chapter of a campaign (DHCampaign): a route through the streets
	 *  from one safe room to the next, side streets barricaded. */
	void SetCampaign(bool bOn, uint8 InCampaign, uint8 InChapter) { bCampaign = bOn; CampaignId = InCampaign; ChapterId = InChapter; }
	bool IsCampaign() const { return bCampaign; }
	/** Something the game mode puts along the route (a station of a campaign kind). */
	struct FCampaignSpot { FTransform Xform; EDHStation Kind = EDHStation::GunTable; EDHWeaponId Weapon = EDHWeaponId::None; EDHItem Item = EDHItem::None; int32 Count = 1; int32 Tag = 0; };
	struct FCampaignLayout
	{
		uint8 Campaign = 0;
		uint8 Chapter = 0;
		bool bFinale = false;
		/** Street centre line from the start room's door to the end room's door (the finale: to its crossing). */
		TArray<FVector> Route;
		/** Distance along the route at each of its points. */
		TArray<float> RouteS;
		float Length = 0.f;
		/** The crossings it runs through, in grid steps (for the map and the logs). */
		TArray<FIntPoint> Nodes;
		/** Safe rooms: what is inside (on the floor up to the ceiling), and the door (centre on the floor, X out of
		 *  the room). The finale has no end room. */
		FBox StartBox = FBox(ForceInit);
		FBox EndBox = FBox(ForceInit);
		FTransform StartDoor;
		FTransform EndDoor;
		/** Finale: the crossing where the rescue comes in (and the open street it comes along). */
		FVector FinaleCenter = FVector::ZeroVector;
		FVector RescueFrom = FVector::ForwardVector;
		/** The alarm gate across the road, as a distance along the route (-1: none). */
		float GateS = -1.f;
		/** When the lead survivor gets this far, the big one comes. */
		float TankS = 0.f;
		TArray<FCampaignSpot> Spots;
		/** Distance along the route of the point nearest to P; OutPoint gets that point, OutDist how far P is from it. */
		float Project(const FVector& P, FVector* OutPoint = nullptr, float* OutDist = nullptr) const;
		/** The route's point at a distance along it (clamped to its ends). */
		FVector PointAt(float S) const;
		/** Which way the route runs at S. */
		FVector DirAt(float S) const;
		/** Index of the route point the stretch around S starts at. */
		int32 SegmentAt(float S) const;
	};
	/** Filled while a campaign chapter is built, on every machine. */
	const FCampaignLayout& GetCampaign() const { return Campaign; }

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
	/** The first floor plan: four yards in a square (DHArenaMap::Yard). */
	void BuildArenaYard(float Z, FRandomStream& R);
	/** The other floor plans, drawn on the cell grid: rooms of yards, walls wherever two yards meet (ArenaWalls). */
	void BuildArenaFactory(float Z, FRandomStream& R);
	void BuildArenaOldTown(float Z, FRandomStream& R);
	void BuildArenaBunker(float Z, FRandomStream& R);
	/** One rectangle of cells (inclusive) of yard Zone, its floor drawn with Floor. */
	void ArenaRoom(int32 Zone, int32 X0, int32 Y0, int32 X1, int32 Y1, UInstancedStaticMeshComponent* Floor, float Z);
	/** Center of a cell on the floor, and of the middle of one of its sides (0 -X, 1 +X, 2 -Y, 3 +Y). */
	FVector ArenaCell(int32 X, int32 Y, float Z) const;
	FVector ArenaEdge(int32 X, int32 Y, int32 Side, float Z) const;
	/** A breach in the outer wall on Side of cell X,Y (the cell is inside). */
	void ArenaBreachAt(int32 X, int32 Y, int32 Side, float Z, FRandomStream& R);
	/** A gate on Side of cell X,Y, into the yard on the other side. */
	void ArenaGateAt(int32 X, int32 Y, int32 Side, int32 Price, float Z);
	/** A station against the wall on Side of cell X,Y, facing into the cell. */
	void ArenaSpotAt(int32 X, int32 Y, int32 Side, EDHStation Kind, int32 Price, float Z, EDHWeaponId Weapon = EDHWeaponId::None, EDHBoost Boost = EDHBoost::Tough);
	/** Key of the cell side between X,Y and its neighbour on Side (the same from both cells). */
	static int32 ArenaEdgeKey(int32 X, int32 Y, int32 Side);
	/** Sides left open (breaches, gates) while the arena is built. */
	TSet<int32> ArenaOpenings;
	/** Removes every small instance, fire and working lamp whose center lies within Extent of the city's center. */
	void ClearMiddle(float Extent);
	/** A street lamp that always works, its arm pointing along Out. */
	void AddArenaLamp(const FVector& Base, const FVector& Out);

	// ---- campaign (DHCityCampaign.cpp) ----
	/** Picks the route of this chapter through the street grid and builds what goes with it: the safe rooms, the
	 *  barricades across the side streets, the alarm gate, the supplies. */
	void BuildCampaign();
	/** Centre of the crossing of grid lines I and J on the street. */
	FVector CampaignNode(int32 I, int32 J) const;
	/** A safe room on the street at Center, its door in the wall towards Out (the room is 2 x 3 cells, the long side
	 *  along Out); walls close the street beside it. Returns the inside box; OutDoor the door. */
	FBox BuildSafeRoom(const FVector& Center, const FVector& Out, FTransform& OutDoor);
	/** Removes every small instance (wrecks, barriers, lamps) whose centre lies in the box (the room and walls go
	 *  there). */
	void ClearBox(const FBox& Box);
	/** While the campaign is built, ClearBox only notes its boxes; FlushClears then takes out every instance that was
	 *  there before (not the campaign's own) in one go per mesh: many small removals right after the city went in
	 *  can leave the GPU's instance culling reading stale data. */
	void FlushClears();
	bool bDeferClears = false;
	TArray<FBox> PendingClears;
	TMap<UInstancedStaticMeshComponent*, int32> ClearBase;
	/** A light that is always on (safe rooms), on every machine that draws. */
	void AddRoomLight(const FVector& At, const FLinearColor& Color, float Intensity);
	/** A station spot on the asphalt, Side cm from the street's centre line at a distance S along the route, facing
	 *  the centre line. */
	FTransform CurbSpot(float S, float Side) const;
	UPROPERTY(Transient) TArray<TObjectPtr<class UPointLightComponent>> RoomLights;

	// ---- walk-in buildings ----
	enum class EStyle : uint8 { Stone, Wood, Metal, Bare };
	/** What a building is for: picks its loot and furniture. */
	enum class EUse : uint8 { General, Office, Home, Medical, Food, Police, Weapons, Military };
	enum class EPiece : uint8 { Wall, Window, Door, ShortWall };
	/** Last Stand: walls along every side where two yards (or a yard and the outside) meet, open where a breach or
	 *  a gate is; posts where walls turn or end. Call once the rooms, breaches and gates are in. */
	void ArenaWalls(EStyle Outer, EStyle Inner, float Z);
	/** Campaign: a wall of pieces across the street at Center (facing along Normal), WidthCells wide; GapCell >= 0
	 *  leaves that cell open. */
	void BuildRoadWall(const FVector& Center, const FVector& Normal, int32 WidthCells, int32 GapCell, EStyle Style, FRandomStream& R);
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
	/** Which floor plan (DHArenaMap); replicates with the seed too. */
	UPROPERTY(Replicated) uint8 ArenaMap = 0;
	FArenaLayout Arena;
	/** A campaign chapter (replicates with the seed, so clients build the route too). */
	UPROPERTY(Replicated) bool bCampaign = false;
	UPROPERTY(Replicated) uint8 CampaignId = 0;
	UPROPERTY(Replicated) uint8 ChapterId = 0;
	FCampaignLayout Campaign;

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
