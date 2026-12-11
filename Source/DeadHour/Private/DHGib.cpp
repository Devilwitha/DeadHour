#include "DHGib.h"

#include "Components/BoxComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

namespace
{
	// the oldest piece goes when a new one would pass this
	constexpr int32 MaxGibs = 24;
	TArray<TWeakObjectPtr<ADHGib>> GLiveGibs;
}

ADHGib::ADHGib()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	InitialLifeSpan = 10.f;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_PhysicsBody);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	// players and zombies walk through, bullets and the camera ignore it, pieces don't stack up on each other
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Ignore);
	Box->SetGenerateOverlapEvents(false);
	Box->SetHiddenInGame(true);
}

ADHGib* ADHGib::Spawn(USkeletalMeshComponent* Source, const TArray<USkeletalMesh*>& Pieces, FName From, FName To, float Radius,
	const TMap<FName, UMaterialInterface*>& Materials, const FVector& Push)
{
	UWorld* World = Source ? Source->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer || Pieces.Num() == 0 || Source->GetBoneIndex(From) == INDEX_NONE)
	{
		return nullptr;
	}
	const float Scale = Source->GetComponentScale().X;
	const float R = FMath::Max(Radius * Scale, 2.f);
	const FVector A = Source->GetBoneLocation(From);
	const FVector B = Source->GetBoneIndex(To) != INDEX_NONE ? Source->GetBoneLocation(To) : A;
	FVector Axis = B - A;
	float Len = Axis.Size();
	Axis = Len > 1.f ? Axis / Len : Source->GetBoneQuaternion(From).GetAxisX();
	Len = FMath::Max(Len, R * 1.5f);
	const FVector Center = Len > R * 1.5f ? (A + B) * 0.5f : A + Axis * Len * 0.5f;

	GLiveGibs.RemoveAll([](const TWeakObjectPtr<ADHGib>& G) { return !G.IsValid(); });
	while (GLiveGibs.Num() >= MaxGibs)
	{
		if (ADHGib* Old = GLiveGibs[0].Get())
		{
			Old->Destroy();
		}
		GLiveGibs.RemoveAt(0);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ADHGib* Gib = World->SpawnActor<ADHGib>(ADHGib::StaticClass(), FTransform(FRotationMatrix::MakeFromX(Axis).ToQuat(), Center), Params);
	if (!Gib)
	{
		return nullptr;
	}
	GLiveGibs.Add(Gib);
	Gib->Box->SetBoxExtent(FVector(Len * 0.5f + R * 0.5f, R, R));

	const FTransform SourceXform = Source->GetComponentTransform();
	for (USkeletalMesh* Mesh : Pieces)
	{
		if (!Mesh)
		{
			continue;
		}
		UPoseableMeshComponent* C = NewObject<UPoseableMeshComponent>(Gib);
		C->SetSkinnedAsset(Mesh);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->RegisterComponent();
		C->SetWorldTransform(SourceXform);
		C->AttachToComponent(Gib->Box, FAttachmentTransformRules::KeepWorldTransform);
		for (const TPair<FName, UMaterialInterface*>& Pair : Materials)
		{
			if (Pair.Value && C->GetMaterialIndex(Pair.Key) != INDEX_NONE)
			{
				C->SetMaterialByName(Pair.Key, Pair.Value);
			}
		}
		// frozen in the pose it had on the body
		C->CopyPoseFromSkeletalComponent(Source);
		Gib->PieceComps.Add(C);
	}

	Gib->Box->SetMassOverrideInKg(NAME_None, 6.f, true);
	Gib->Box->SetSimulatePhysics(true);
	Gib->Box->SetPhysicsLinearVelocity(Push);
	Gib->Box->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * FMath::FRandRange(200.f, 600.f));
	return Gib;
}
