#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTracer.generated.h"

class UStaticMeshComponent;

/** Cosmetic bullet tracer, client only. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHTracer : public AActor
{
	GENERATED_BODY()

public:
	ADHTracer();
	virtual void Tick(float DeltaSeconds) override;
	void Init(const FVector& InStart, const FVector& InEnd);

	UPROPERTY(VisibleAnywhere) UStaticMeshComponent* Mesh;

private:
	FVector Start;
	FVector End;
	float Alpha = 0.f;
	float Duration = 0.06f;
};
