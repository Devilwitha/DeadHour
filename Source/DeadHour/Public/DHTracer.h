#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DHTracer.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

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

/** The Arc Caster's bolt: a flickering blue zigzag from the muzzle through every infected it leapt to, client only. */
UCLASS(NotPlaceable)
class DEADHOUR_API ADHArcBolt : public AActor
{
	GENERATED_BODY()

public:
	ADHArcBolt();
	virtual void Tick(float DeltaSeconds) override;
	/** Points: the muzzle, then each body the bolt hit, in order. */
	void Init(const TArray<FVector>& InPoints);

private:
	/** Lays the zigzag out again (a new jag every few frames). */
	void Layout();
	UPROPERTY() TArray<UStaticMeshComponent*> Segments;
	UPROPERTY() UPointLightComponent* Light = nullptr;
	TArray<FVector> Points;
	float Age = 0.f;
	float NextFlicker = 0.f;
	static constexpr float Life = 0.32f;
	static constexpr int32 Jags = 5;
};
