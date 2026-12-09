#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "DHEditorLibrary.generated.h"

class USkeletalMesh;

/** Helpers for the editor Python scripts (Scripts/SetupAssets.py). */
UCLASS()
class DEADHOUR_API UDHEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Creates a mesh socket on BoneName or moves it so it sits at Location / Rotation in mesh space (the bone's
	 *  reference pose is taken out, so rotated bones don't matter). Editor only. True when the mesh changed. */
	UFUNCTION(BlueprintCallable, Category = "Dead Hour|Editor")
	static bool SetMeshSocket(USkeletalMesh* Mesh, FName SocketName, FName BoneName, FVector Location, FRotator Rotation);
};
