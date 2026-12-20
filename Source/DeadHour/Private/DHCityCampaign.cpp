// Campaign chapters: a route through the city's streets from one safe room to the next (DHCampaign).
#include "DHCityGenerator.h"

#include "DHFire.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"

// ----------------------------------------------------------------------------
// The route as a line along the streets
// ----------------------------------------------------------------------------

float ADHCityGenerator::FCampaignLayout::Project(const FVector& P, FVector* OutPoint, float* OutDist) const
{
	float BestS = 0.f;
	float BestD2 = TNumericLimits<float>::Max();
	FVector BestP = Route.Num() > 0 ? Route[0] : P;
	for (int32 i = 0; i + 1 < Route.Num(); ++i)
	{
		const FVector A = Route[i];
		const FVector AB(Route[i + 1].X - A.X, Route[i + 1].Y - A.Y, 0.f);
		const float Len2 = AB.SizeSquared();
		const float T = Len2 > 1.f ? FMath::Clamp(FVector::DotProduct(FVector(P.X - A.X, P.Y - A.Y, 0.f), AB) / Len2, 0.f, 1.f) : 0.f;
		const FVector Q = A + AB * T;
		const float D2 = FVector::DistSquared2D(P, Q);
		if (D2 < BestD2)
		{
			BestD2 = D2;
			BestS = RouteS[i] + FMath::Sqrt(Len2) * T;
			BestP = Q;
		}
	}
	if (OutPoint) *OutPoint = BestP;
	if (OutDist) *OutDist = FMath::Sqrt(FMath::Max(0.f, BestD2));
	return BestS;
}

int32 ADHCityGenerator::FCampaignLayout::SegmentAt(float S) const
{
	if (Route.Num() < 2)
	{
		return 0;
	}
	int32 i = 0;
	while (i + 2 < Route.Num() && RouteS[i + 1] <= S)
	{
		++i;
	}
	return i;
}

FVector ADHCityGenerator::FCampaignLayout::PointAt(float S) const
{
	if (Route.Num() == 0)
	{
		return FVector::ZeroVector;
	}
	if (Route.Num() == 1)
	{
		return Route[0];
	}
	S = FMath::Clamp(S, 0.f, Length);
	const int32 i = SegmentAt(S);
	const float Len = FMath::Max(1.f, RouteS[i + 1] - RouteS[i]);
	return FMath::Lerp(Route[i], Route[i + 1], FMath::Clamp((S - RouteS[i]) / Len, 0.f, 1.f));
}

FVector ADHCityGenerator::FCampaignLayout::DirAt(float S) const
{
	if (Route.Num() < 2)
	{
		return FVector::ForwardVector;
	}
	const int32 i = SegmentAt(FMath::Clamp(S, 0.f, Length));
	return (Route[i + 1] - Route[i]).GetSafeNormal2D();
}

// ----------------------------------------------------------------------------
// Building blocks
// ----------------------------------------------------------------------------

namespace
{
	/** One crossing over: +X, -X, +Y, -Y. */
	const FIntPoint GRouteStep[4] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };

	/** A wall piece runs along its own Y: the yaw that lays it along V (V along an axis). */
	float YawAlong(const FVector& V)
	{
		return FMath::Abs(V.X) > 0.5f ? 90.f : 0.f;
	}

	/** Axis-aligned box around a centre, Along cm each way along A and Across cm each way along B (A, B on axes). */
	FBox AxisBox(const FVector& Center, const FVector& A, float Along, const FVector& B, float Across, float ZTop = 600.f)
	{
		const FVector Ext(FMath::Abs(A.X) * Along + FMath::Abs(B.X) * Across, FMath::Abs(A.Y) * Along + FMath::Abs(B.Y) * Across, 0.f);
		return FBox(FVector(Center.X - Ext.X, Center.Y - Ext.Y, -100.f), FVector(Center.X + Ext.X, Center.Y + Ext.Y, ZTop));
	}

	/** Every way from Start to Goal over the street grid (no crossing twice), up to MaxLen steps. */
	struct FRouteSearch
	{
		int32 G = 7;
		FIntPoint Goal;
		int32 MaxLen = 9;
		FRandomStream* R = nullptr;
		TArray<FIntPoint> Path;
		TArray<TArray<FIntPoint>> Found;
		int32 Budget = 40000;

		void Walk(const FIntPoint& At)
		{
			if (--Budget <= 0 || Found.Num() >= 80)
			{
				return;
			}
			if (At == Goal)
			{
				Found.Add(Path);
				return;
			}
			const int32 Left = MaxLen - (Path.Num() - 1);
			if (FMath::Abs(Goal.X - At.X) + FMath::Abs(Goal.Y - At.Y) > Left)
			{
				return;
			}
			int32 Order[4] = { 0, 1, 2, 3 };
			for (int32 i = 3; i > 0; --i)
			{
				Swap(Order[i], Order[R->RandRange(0, i)]);
			}
			for (const int32 k : Order)
			{
				const FIntPoint N = At + GRouteStep[k];
				if (N.X < 0 || N.Y < 0 || N.X > G || N.Y > G || Path.Contains(N))
				{
					continue;
				}
				Path.Add(N);
				Walk(N);
				Path.Pop();
			}
		}
	};
}

FVector ADHCityGenerator::CampaignNode(int32 I, int32 J) const
{
	const float Half = GetHalfExtent();
	const float Pitch = BlockSize + StreetWidth;
	return FVector(-Half + StreetWidth * 0.5f + I * Pitch, -Half + StreetWidth * 0.5f + J * Pitch, 0.f);
}

void ADHCityGenerator::ClearBox(const FBox& Box)
{
	auto Inside = [&Box](const FVector& P) { return P.X > Box.Min.X && P.X < Box.Max.X && P.Y > Box.Min.Y && P.Y < Box.Max.Y && P.Z < Box.Max.Z; };
	TArray<UInstancedStaticMeshComponent*> ISMs;
	if (bDeferClears)
	{
		PendingClears.Add(Box);
	}
	else
	{
		GetComponents(ISMs);
	}
	for (UInstancedStaticMeshComponent* ISM : ISMs)
	{
		// the street itself stays: asphalt, its lines and patches, the sidewalks and the ground
		if (ISM == RoadISM || ISM == LineISM || ISM == CrosswalkISM || ISM == PatchISM || ISM == SidewalkISM || ISM == GroundISM || ISM == GrassISM)
		{
			continue;
		}
		const UStaticMesh* Mesh = ISM->GetStaticMesh();
		if (!Mesh)
		{
			continue;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		TArray<int32> Remove;
		for (int32 i = 0; i < ISM->GetInstanceCount(); ++i)
		{
			FTransform X;
			ISM->GetInstanceTransform(i, X, true);
			const FBox World = Bounds.TransformBy(X);
			const FVector Size = World.GetSize();
			if (FMath::Max(Size.X, Size.Y) < 1500.f && Inside(World.GetCenter()))
			{
				Remove.Add(i);
			}
		}
		if (Remove.Num() > 0)
		{
			ISM->RemoveInstances(Remove);
		}
	}
	for (int32 i = Fires.Num() - 1; i >= 0; --i)
	{
		if (Fires[i] && Inside(Fires[i]->GetComponentLocation()))
		{
			Fires[i]->DestroyComponent();
			Fires.RemoveAt(i);
		}
	}
	LampLights.RemoveAll([&](const FVector& L) { return Inside(FVector(L.X, L.Y, 0.f)); });
	LootSpots.RemoveAll([&](const FLootSpot& S) { return Inside(S.Xform.GetLocation()); });
	BarrelSpots.RemoveAll([&](const FTransform& S) { return Inside(S.GetLocation()); });
}

void ADHCityGenerator::FlushClears()
{
	bDeferClears = false;
	auto InsideAny = [this](const FVector& P)
	{
		for (const FBox& Box : PendingClears)
		{
			if (P.X > Box.Min.X && P.X < Box.Max.X && P.Y > Box.Min.Y && P.Y < Box.Max.Y && P.Z < Box.Max.Z)
			{
				return true;
			}
		}
		return false;
	};
	for (const TPair<UInstancedStaticMeshComponent*, int32>& Base : ClearBase)
	{
		UInstancedStaticMeshComponent* ISM = Base.Key;
		const UStaticMesh* Mesh = IsValid(ISM) ? ISM->GetStaticMesh() : nullptr;
		if (!Mesh || PendingClears.Num() == 0)
		{
			continue;
		}
		const FBox Bounds = Mesh->GetBoundingBox();
		TArray<int32> Remove;
		// only what stood there before the campaign: its own rooms and walls were added after
		for (int32 i = 0; i < FMath::Min(Base.Value, ISM->GetInstanceCount()); ++i)
		{
			FTransform X;
			ISM->GetInstanceTransform(i, X, true);
			const FBox World = Bounds.TransformBy(X);
			const FVector Size = World.GetSize();
			if (FMath::Max(Size.X, Size.Y) < 1500.f && InsideAny(World.GetCenter()))
			{
				Remove.Add(i);
			}
		}
		if (Remove.Num() > 0)
		{
			ISM->RemoveInstances(Remove);
		}
	}
	PendingClears.Reset();
	ClearBase.Reset();
}

void ADHCityGenerator::AddRoomLight(const FVector& At, const FLinearColor& Color, float Intensity)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(GetRootComponent());
	L->RegisterComponent();
	L->SetWorldLocation(At);
	L->SetLightColor(Color);
	L->SetIntensity(Intensity);
	L->SetAttenuationRadius(900.f);
	L->SetCastShadows(false);
	RoomLights.Add(L);
}

FBox ADHCityGenerator::BuildSafeRoom(const FVector& Center, const FVector& Out, FTransform& OutDoor)
{
	const FVector F = Out.GetSafeNormal2D();      // the long side, towards the door
	const FVector S(-F.Y, F.X, 0.f);             // across the street
	const float HalfL = 1.5f * Module;
	const float HalfW = Module;
	const float YawF = F.Rotation().Yaw;
	// wrecks and barriers out of the way (the asphalt only: the blocks' buildings stay)
	ClearBox(AxisBox(Center, F, HalfL + 250.f, S, StreetWidth * 0.5f));

	// floor and roof, a post on every corner
	AddBox(FloorISM, Center + FVector(0.f, 0.f, 3.f), FVector(2.f * HalfL, 2.f * HalfW, 6.f), YawF);
	AddBox(ConcreteISM, Center + FVector(0.f, 0.f, Storey + 10.f), FVector(2.f * HalfL + 40.f, 2.f * HalfW + 40.f, 20.f), YawF);
	for (const float A : { -1.f, 1.f })
	{
		for (const float B : { -1.f, 1.f })
		{
			AddBox(ConcreteISM, Center + F * A * HalfL + S * B * HalfW + FVector(0.f, 0.f, Storey * 0.5f), FVector(40.f, 40.f, Storey + 10.f));
		}
	}
	// the long walls
	for (int32 k = -1; k <= 1; ++k)
	{
		for (const float B : { -1.f, 1.f })
		{
			AddPiece(EStyle::Metal, EPiece::Wall, Center + F * (k * Module) + S * B * HalfW, YawAlong(F));
		}
	}
	// the back wall, and the front with the door in its left cell (posts and a lintel round a 150 cm door: the door
	// itself is a station)
	const float YawS = YawAlong(S);
	AddPiece(EStyle::Metal, EPiece::Wall, Center - F * HalfL - S * (Module * 0.5f), YawS);
	AddPiece(EStyle::Metal, EPiece::Wall, Center - F * HalfL + S * (Module * 0.5f), YawS);
	AddPiece(EStyle::Metal, EPiece::Wall, Center + F * HalfL + S * (Module * 0.5f), YawS);
	const FVector Door = Center + F * HalfL - S * (Module * 0.5f);
	for (const float B : { -1.f, 1.f })
	{
		AddBox(MetalISM, Door + S * B * (Module * 0.5f - 50.f) + FVector(0.f, 0.f, 120.f), FVector(24.f, 100.f, 240.f), YawF);
	}
	AddBox(MetalISM, Door + FVector(0.f, 0.f, 260.f), FVector(24.f, Module, 40.f), YawF);
	// a red lamp over the door outside
	AddBox(RedISM, Door + F * 22.f + FVector(0.f, 0.f, 262.f), FVector(12.f, 46.f, 14.f), YawF);
	OutDoor = FTransform(F.Rotation(), Door);
	// the street beside the room is shut by walls in line with the door
	for (const float B : { -1.f, 1.f })
	{
		for (const float Off : { HalfW + Module * 0.5f, HalfW + Module * 1.5f })
		{
			AddPiece(EStyle::Metal, EPiece::Wall, Center + F * HalfL + S * B * Off, YawS);
		}
		AddBox(ConcreteISM, Center + F * HalfL + S * B * (HalfW + 2.f * Module) + FVector(0.f, 0.f, Storey * 0.5f), FVector(40.f, 40.f, Storey + 10.f));
	}
	AddMapShape(Center, FVector2D(2.f * HalfL, 2.f * HalfW), YawF, MapMilitary);
	// two lamps along the long side, so the whole room is lit whatever the weather outside
	for (const float B : { -0.5f, 0.5f })
	{
		AddRoomLight(Center + F * (B * HalfL) + FVector(0.f, 0.f, Storey - 40.f), FLinearColor(1.f, 0.85f, 0.65f), 5000.f);
	}
	// the inside, a little away from the walls
	const FVector Ext(FMath::Abs(F.X) * (HalfL - 15.f) + FMath::Abs(S.X) * (HalfW - 15.f), FMath::Abs(F.Y) * (HalfL - 15.f) + FMath::Abs(S.Y) * (HalfW - 15.f), 0.f);
	return FBox(Center - Ext, Center + Ext + FVector(0.f, 0.f, Storey));
}

void ADHCityGenerator::BuildRoadWall(const FVector& Center, const FVector& Normal, int32 WidthCells, int32 GapCell, EStyle Style, FRandomStream& R)
{
	const FVector N = Normal.GetSafeNormal2D();
	const FVector S(-N.Y, N.X, 0.f);
	const float Yaw = YawAlong(S);
	const float HalfWidth = WidthCells * Module * 0.5f;
	ClearBox(AxisBox(Center, N, 220.f, S, FMath::Min(HalfWidth, StreetWidth * 0.5f)));
	for (int32 c = 0; c < WidthCells; ++c)
	{
		if (c == GapCell)
		{
			continue;
		}
		AddPiece(Style, EPiece::Wall, Center + S * ((c - (WidthCells - 1) * 0.5f) * Module), Yaw);
	}
	for (const float B : { -1.f, 1.f })
	{
		AddBox(ConcreteISM, Center + S * B * HalfWidth + FVector(0.f, 0.f, Storey * 0.5f), FVector(50.f, 50.f, Storey + 10.f));
	}
	// barriers and tyres piled in front of it, on the side the survivors come from (-N)
	if (GapCell < 0)
	{
		const float BarrierYaw = N.Rotation().Yaw + 90.f;
		for (int32 n = 0; n < 2; ++n)
		{
			AddProp(EDHProp::JerseyBarrier, Center - N * 130.f + S * R.FRandRange(-480.f, 480.f), BarrierYaw + R.FRandRange(-12.f, 12.f));
		}
		AddProp(EDHProp::Tyre, Center - N * 90.f + S * R.FRandRange(-500.f, 500.f), R.FRandRange(0.f, 360.f));
	}
}

FTransform ADHCityGenerator::CurbSpot(float S, float Side) const
{
	const FVector P = Campaign.PointAt(S);
	const FVector D = Campaign.DirAt(S);
	const FVector Perp(-D.Y, D.X, 0.f);
	return FTransform((-Perp * FMath::Sign(Side)).Rotation(), FVector(P.X, P.Y, 0.f) + Perp * Side);
}

// ----------------------------------------------------------------------------
// The chapter
// ----------------------------------------------------------------------------

void ADHCityGenerator::BuildCampaign()
{
	const DHCampaign::FChapter& Def = DHCampaign::GetChapter(CampaignId, ChapterId);
	Campaign = FCampaignLayout();
	Campaign.Campaign = CampaignId;
	Campaign.Chapter = ChapterId;
	Campaign.bFinale = DHCampaign::IsFinale(ChapterId);
	PlayerSpawnSpots.Reset();
	FRandomStream R(Seed * 17 + 3 + ChapterId);   // its own stream: the city around stays the seed's city
	const int32 G = GridSize;
	// clear the street pieces once at the end (see FlushClears)
	{
		TArray<UInstancedStaticMeshComponent*> ISMs;
		GetComponents(ISMs);
		ClearBase.Reset();
		PendingClears.Reset();
		for (UInstancedStaticMeshComponent* ISM : ISMs)
		{
			// the street itself stays: asphalt, its lines and patches, the sidewalks and the ground
			if (ISM != RoadISM && ISM != LineISM && ISM != CrosswalkISM && ISM != PatchISM && ISM != SidewalkISM && ISM != GroundISM && ISM != GrassISM)
			{
				ClearBase.Add(ISM, ISM->GetInstanceCount());
			}
		}
		bDeferClears = true;
	}

	// where it heads: a block of the chapter's district (the base in the middle for the military)
	TArray<FIntPoint> Blocks;
	for (int32 by = 0; by < G; ++by)
	{
		for (int32 bx = 0; bx < G; ++bx)
		{
			if (BlockDistricts.IsValidIndex(by * G + bx) && BlockDistricts[by * G + bx] == Def.District)
			{
				Blocks.Add(FIntPoint(bx, by));
			}
		}
	}
	if (Blocks.Num() == 0)
	{
		Blocks.Add(FIntPoint(G / 2, G / 2));
	}
	auto OnGrid = [G](const FIntPoint& P) { return P.X >= 0 && P.Y >= 0 && P.X <= G && P.Y <= G; };
	auto Inner = [G](const FIntPoint& P) { return P.X > 0 && P.Y > 0 && P.X < G && P.Y < G; };

	// many ways there, from a start far enough away; the best of them by length, turns and how it keeps off the
	// city's edge
	TArray<FIntPoint> Best;
	float BestScore = -1e9f;
	for (int32 Try = 0; Try < 6; ++Try)
	{
		const FIntPoint Block = Blocks[R.RandRange(0, Blocks.Num() - 1)];
		const FIntPoint Corners[4] = { Block, Block + FIntPoint(1, 0), Block + FIntPoint(0, 1), Block + FIntPoint(1, 1) };
		const FIntPoint Goal = Corners[R.RandRange(0, 3)];
		TArray<FIntPoint> Starts;
		for (int32 i = 1; i < G; ++i)
		{
			for (int32 j = 1; j < G; ++j)
			{
				const int32 D = FMath::Abs(i - Goal.X) + FMath::Abs(j - Goal.Y);
				if (D >= 5 && D <= 7)
				{
					Starts.Add(FIntPoint(i, j));
				}
			}
		}
		if (Starts.Num() == 0)
		{
			continue;
		}
		const FIntPoint Start = Starts[R.RandRange(0, Starts.Num() - 1)];
		FRouteSearch Search;
		Search.G = G;
		Search.Goal = Goal;
		Search.MaxLen = FMath::Abs(Start.X - Goal.X) + FMath::Abs(Start.Y - Goal.Y) + 3;
		Search.R = &R;
		Search.Path.Add(Start);
		Search.Walk(Start);
		for (const TArray<FIntPoint>& P : Search.Found)
		{
			const int32 K = P.Num() - 1;
			if (K < 4)
			{
				continue;
			}
			// the start room goes on the street behind the start, the end room on the one beyond the end
			const FIntPoint Back = P[0] - (P[1] - P[0]);
			const FIntPoint Beyond = P[K] + (P[K] - P[K - 1]);
			if (!OnGrid(Back) || (!Campaign.bFinale && !OnGrid(Beyond)))
			{
				continue;
			}
			float Score = -FMath::Abs(K - 8) * 3.f;
			int32 Turns = 0;
			for (int32 i = 1; i < K; ++i)
			{
				Turns += (P[i + 1] - P[i]) != (P[i] - P[i - 1]) ? 1 : 0;
			}
			Score -= FMath::Abs(Turns - 3) * 2.f;
			for (int32 i = 0; i <= K; ++i)
			{
				Score -= Inner(P[i]) ? 0.f : 2.5f;
				// running beside itself one block over (round a single block) feels like a detour
				for (int32 j = 0; j + 1 < i; ++j)
				{
					if (FMath::Abs(P[i].X - P[j].X) + FMath::Abs(P[i].Y - P[j].Y) == 1)
					{
						Score -= 6.f;
					}
				}
			}
			Score += R.FRand();
			if (Score > BestScore)
			{
				BestScore = Score;
				Best = P;
			}
		}
	}
	if (Best.Num() < 2)
	{
		// (never seen) straight along the middle street
		for (int32 i = 1; i < G; ++i)
		{
			Best.Add(FIntPoint(i, G / 2));
		}
	}
	const int32 K = Best.Num() - 1;
	Campaign.Nodes = Best;
	TArray<FVector> NodePos;
	for (const FIntPoint& P : Best)
	{
		NodePos.Add(CampaignNode(P.X, P.Y));
	}
	auto Dir = [&](int32 From, int32 To) { return FVector((float)(Best[To].X - Best[From].X), (float)(Best[To].Y - Best[From].Y), 0.f); };

	// the safe rooms: on the street behind the first crossing and beyond the last one, 16 m from it
	const float RoomOff = 1600.f;
	const FVector D0 = Dir(0, 1);
	Campaign.StartBox = BuildSafeRoom(NodePos[0] - D0 * RoomOff, D0, Campaign.StartDoor);
	Campaign.Route.Add(Campaign.StartDoor.GetLocation() + D0 * 80.f);
	Campaign.Route.Append(NodePos);
	const FVector DK = Dir(K - 1, K);
	if (!Campaign.bFinale)
	{
		Campaign.EndBox = BuildSafeRoom(NodePos[K] + DK * RoomOff, -DK, Campaign.EndDoor);
		Campaign.Route.Add(Campaign.EndDoor.GetLocation() + DK * 80.f);
	}
	else
	{
		Campaign.FinaleCenter = NodePos[K];
	}
	Campaign.RouteS.SetNum(Campaign.Route.Num());
	Campaign.RouteS[0] = 0.f;
	for (int32 i = 1; i < Campaign.Route.Num(); ++i)
	{
		Campaign.RouteS[i] = Campaign.RouteS[i - 1] + FVector::Dist2D(Campaign.Route[i - 1], Campaign.Route[i]);
	}
	Campaign.Length = Campaign.RouteS.Last();
	// Route[0] is the start door, Route[i + 1] crossing i
	auto NodeS = [&](int32 i) { return Campaign.RouteS[i + 1]; };

	// every side street off the route is barricaded 10 m from its crossing (the finale's crossing stays open: the
	// horde comes down those streets)
	const float WallOff = 1050.f;
	for (int32 i = 0; i <= K; ++i)
	{
		if (Campaign.bFinale && i == K)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				const FIntPoint N = Best[i] + GRouteStep[k];
				if (OnGrid(N) && (i == 0 || N != Best[i - 1]))
				{
					Campaign.RescueFrom = FVector((float)GRouteStep[k].X, (float)GRouteStep[k].Y, 0.f);
				}
			}
			continue;
		}
		for (int32 k = 0; k < 4; ++k)
		{
			const FIntPoint N = Best[i] + GRouteStep[k];
			const bool bRoute = (i > 0 && N == Best[i - 1]) || (i < K && N == Best[i + 1]);
			const bool bRoom = (i == 0 && N == Best[0] - (Best[1] - Best[0])) || (i == K && !Campaign.bFinale && N == Best[K] + (Best[K] - Best[K - 1]));
			if (bRoute || bRoom || !OnGrid(N))
			{
				continue;
			}
			const FVector Out((float)GRouteStep[k].X, (float)GRouteStep[k].Y, 0.f);
			BuildRoadWall(NodePos[i] + Out * WallOff, Out, 6, -1, R.RandBool() ? EStyle::Metal : EStyle::Wood, R);
		}
	}

	// halfway, a rolling gate across the road: opening it sets off the alarm
	if (Def.bAlarmGate && K >= 4)
	{
		const int32 E = K / 2;
		const FVector Normal = Dir(E, E + 1);
		const FVector Mid = (NodePos[E] + NodePos[E + 1]) * 0.5f;
		BuildRoadWall(Mid, Normal, 6, 2, EStyle::Metal, R);
		const FVector Across(-Normal.Y, Normal.X, 0.f);
		FCampaignSpot Gate;
		Gate.Kind = EDHStation::AlarmGate;
		Gate.Xform = FTransform((-Normal).Rotation(), Mid + Across * ((2 - 2.5f) * Module));
		Campaign.Spots.Add(Gate);
		Campaign.GateS = Campaign.Project(Mid);
	}
	Campaign.TankS = Campaign.bFinale ? Campaign.Length * 2.f : Campaign.Length * R.FRandRange(0.55f, 0.72f);

	// what is put along the way (the game mode spawns it)
	auto Spot = [&](EDHStation Kind, const FTransform& X, EDHWeaponId Weapon = EDHWeaponId::None, EDHItem Item = EDHItem::None, int32 Count = 1, int32 Tag = 0)
	{
		FCampaignSpot S;
		S.Kind = Kind;
		S.Xform = X;
		S.Weapon = Weapon;
		S.Item = Item;
		S.Count = Count;
		S.Tag = Tag;
		Campaign.Spots.Add(S);
	};
	auto InRoom = [&](const FBox& Box, const FTransform& Door, float Along, float Across, float FaceYaw)
	{
		const FVector F = Door.GetRotation().GetForwardVector();
		const FVector S(-F.Y, F.X, 0.f);
		const FVector C(Box.GetCenter().X, Box.GetCenter().Y, 6.f);
		return FTransform(FRotator(0.f, F.Rotation().Yaw + FaceYaw, 0.f), C + F * Along + S * Across);
	};
	// the start room: two guns on tables at the back, ammo on one side, medkits on the other; the door (Tag 0)
	{
		const FBox& B = Campaign.StartBox;
		const FTransform& Dr = Campaign.StartDoor;
		Spot(EDHStation::SafeDoor, Dr, EDHWeaponId::None, EDHItem::None, 1, 0);
		Spot(EDHStation::GunTable, InRoom(B, Dr, -430.f, -150.f, 0.f), EDHWeaponId::Shotgun);
		Spot(EDHStation::GunTable, InRoom(B, Dr, -430.f, 150.f, 0.f), Def.StartGun);
		Spot(EDHStation::AmmoPile, InRoom(B, Dr, -60.f, -285.f, 90.f));
		Spot(EDHStation::ItemCrate, InRoom(B, Dr, -60.f, 285.f, -90.f), EDHWeaponId::None, EDHItem::Medkit, 4);
		for (int32 n = 0; n < 4; ++n)
		{
			const FVector F = Dr.GetRotation().GetForwardVector();
			const FVector S(-F.Y, F.X, 0.f);
			PlayerSpawnSpots.Add(FVector(B.GetCenter().X, B.GetCenter().Y, 110.f) + F * (n < 2 ? 120.f : -150.f) + S * (n % 2 == 0 ? -150.f : 150.f));
		}
	}
	if (!Campaign.bFinale)
	{
		const FBox& B = Campaign.EndBox;
		const FTransform& Dr = Campaign.EndDoor;
		Spot(EDHStation::SafeDoor, Dr, EDHWeaponId::None, EDHItem::None, 1, 1);
		Spot(EDHStation::AmmoPile, InRoom(B, Dr, -430.f, 0.f, 0.f));
		Spot(EDHStation::ItemCrate, InRoom(B, Dr, -100.f, 285.f, -90.f), EDHWeaponId::None, EDHItem::Medkit, 4);
	}
	// supply stops on the curb: a better gun, ammo and medkits before the gate, ammo and more after it
	auto CurbAt = [&](int32 Edge, float Frac, float Side)
	{
		const float S = NodeS(Edge) + (NodeS(Edge + 1) - NodeS(Edge)) * Frac;
		const FTransform X = CurbSpot(S, Side);
		ClearBox(FBox(X.GetLocation() - FVector(230.f, 230.f, 100.f), X.GetLocation() + FVector(230.f, 230.f, 600.f)));
		return X;
	};
	const float Curb = StreetWidth * 0.5f - 160.f;
	{
		const int32 E = FMath::Max(0, K / 2 - 1);
		const float Side = R.RandBool() ? Curb : -Curb;
		Spot(EDHStation::GunTable, CurbAt(E, 0.45f, Side), Def.MidGun);
		Spot(EDHStation::AmmoPile, CurbAt(E, 0.58f, Side));
		Spot(EDHStation::ItemCrate, CurbAt(E, 0.32f, Side), EDHWeaponId::None, EDHItem::Medkit, 2);
		Spot(EDHStation::ItemCrate, CurbAt(E, 0.45f, -Side), EDHWeaponId::None, R.RandBool() ? EDHItem::Molotov : EDHItem::Grenade, 3);
	}
	if (K >= 4)
	{
		const int32 E = FMath::Min(K - 1, K / 2 + 1);
		const float Side = R.RandBool() ? Curb : -Curb;
		Spot(EDHStation::AmmoPile, CurbAt(E, 0.5f, Side));
		Spot(EDHStation::ItemCrate, CurbAt(E, 0.36f, Side), EDHWeaponId::None, EDHItem::Bandage, 3);
		Spot(EDHStation::ItemCrate, CurbAt(E, 0.64f, Side), EDHWeaponId::None, R.RandBool() ? EDHItem::Flashbang : EDHItem::Molotov, 2);
	}
	// odds and ends scattered along the way
	const EDHItem Scatter[] = { EDHItem::Bandage, EDHItem::Grenade, EDHItem::Molotov, EDHItem::Bandage, EDHItem::SmokeGrenade, EDHItem::Flashbang, EDHItem::Medkit };
	for (int32 n = 0; n < 5; ++n)
	{
		const int32 E = R.RandRange(0, K - 1);
		Spot(EDHStation::ItemCrate, CurbAt(E, R.FRandRange(0.2f, 0.8f), R.RandBool() ? Curb : -Curb), EDHWeaponId::None, Scatter[R.RandRange(0, UE_ARRAY_COUNT(Scatter) - 1)], 1);
	}
	// the finale: the radio at the crossing, ammo and heavy guns around it
	if (Campaign.bFinale)
	{
		const float S = Campaign.Length - 900.f;
		Spot(EDHStation::Radio, CurbAt(K - 1, 0.84f, Curb));
		Spot(EDHStation::AmmoPile, CurbAt(K - 1, 0.7f, Curb));
		Spot(EDHStation::AmmoPile, CurbAt(K - 1, 0.7f, -Curb));
		Spot(EDHStation::GunTable, CurbAt(K - 1, 0.6f, -Curb), Def.MidGun);
		Spot(EDHStation::GunTable, CurbAt(K - 1, 0.6f, Curb), EDHWeaponId::Sniper);
		Spot(EDHStation::ItemCrate, CurbAt(K - 1, 0.5f, Curb), EDHWeaponId::None, EDHItem::Molotov, 4);
		Spot(EDHStation::ItemCrate, CurbAt(K - 1, 0.5f, -Curb), EDHWeaponId::None, EDHItem::Medkit, 4);
		(void)S;
	}

	FlushClears();

	FString Path;
	for (const FIntPoint& P : Best)
	{
		Path += FString::Printf(TEXT("(%d,%d)"), P.X, P.Y);
	}
	UE_LOG(LogTemp, Log, TEXT("Campaign: %s %d - %s: %d streets, %.0f m %s, gate at %.0f m, tank at %.0f m, %d spots"),
		*DHCampaign::Name(CampaignId), ChapterId + 1, Def.Title, K, Campaign.Length / 100.f, *Path, Campaign.GateS / 100.f, Campaign.TankS / 100.f, Campaign.Spots.Num());
}
