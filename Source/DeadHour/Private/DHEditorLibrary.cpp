#include "DHEditorLibrary.h"

#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"

bool UDHEditorLibrary::SetMeshSocket(USkeletalMesh* Mesh, FName SocketName, FName BoneName, FVector Location, FRotator Rotation)
{
#if WITH_EDITOR
	if (!Mesh || SocketName.IsNone())
	{
		return false;
	}
	// mesh space -> relative to the bone's reference pose
	const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
	const int32 Bone = Ref.FindBoneIndex(BoneName);
	if (Bone == INDEX_NONE)
	{
		return false;
	}
	FTransform BoneCS = FTransform::Identity;
	for (int32 i = Bone; i != INDEX_NONE; i = Ref.GetParentIndex(i))
	{
		BoneCS = BoneCS * Ref.GetRefBonePose()[i];
	}
	const FTransform Rel = FTransform(Rotation, Location).GetRelativeTransform(BoneCS);
	const FVector RelLoc = Rel.GetLocation();
	const FRotator RelRot = Rel.Rotator();

	USkeletalMeshSocket* Socket = nullptr;
	for (USkeletalMeshSocket* S : Mesh->GetMeshOnlySocketList())
	{
		if (S && S->SocketName == SocketName)
		{
			Socket = S;
			break;
		}
	}
	if (Socket && Socket->BoneName == BoneName && Socket->RelativeLocation.Equals(RelLoc, 0.01f) && Socket->RelativeRotation.Equals(RelRot, 0.01f))
	{
		return false;
	}
	Mesh->Modify();
	if (!Socket)
	{
		Socket = NewObject<USkeletalMeshSocket>(Mesh);
		Socket->SocketName = SocketName;
		Mesh->AddSocket(Socket);
	}
	Socket->BoneName = BoneName;
	Socket->RelativeLocation = RelLoc;
	Socket->RelativeRotation = RelRot;
	Mesh->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
