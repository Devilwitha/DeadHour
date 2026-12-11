#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHGib.generated.h"

class UBoxComponent;
class UPoseableMeshComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UMaterialInterface;

/**
 * A limb shot off a zombie: the body part meshes frozen in the pose they had when it came off,
 * tumbling as one rigid piece. Purely cosmetic, every machine spawns its own. Cheap on phones:
 * one box body, no ragdoll, gone after a few seconds and never more than a handful at once.
 */
UCLASS()
class DEADHOUR_API ADHGib : public AActor
{
	GENERATED_BODY()

public:
	ADHGib();

	UPROPERTY(VisibleAnywhere) UBoxComponent* Box;

	/**
	 * Copies Pieces off Source (same skeleton, same pose) and throws them.
	 * From/To: the limb's first and last bone, the box spans them. Radius: its thickness.
	 * Materials go on the slots of the same name.
	 */
	static ADHGib* Spawn(USkeletalMeshComponent* Source, const TArray<USkeletalMesh*>& Pieces, FName From, FName To, float Radius,
		const TMap<FName, UMaterialInterface*>& Materials, const FVector& Push);

private:
	UPROPERTY() TArray<UPoseableMeshComponent*> PieceComps;
};
