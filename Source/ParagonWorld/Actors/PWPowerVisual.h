#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWPowerVisual.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/**
 * Placeholder power FX built from engine basic shapes: a stretched cylinder for
 * beams and an expanding sphere for bursts. Swap for Niagara later.
 */
UCLASS()
class APWPowerVisual : public AActor
{
	GENERATED_BODY()

public:
	APWPowerVisual();

	static APWPowerVisual* SpawnBeam(const UObject* WorldContext, const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float Duration);
	static APWPowerVisual* SpawnPulse(const UObject* WorldContext, const FVector& Center, float Radius, const FLinearColor& Color, float Duration);

	/** Gives any basic-shape mesh a glowing see-through look in the given color. */
	static UMaterialInstanceDynamic* ApplyGlow(UStaticMeshComponent* Component, const FLinearColor& Color, float Opacity);

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY(VisibleAnywhere, Category = "Visual")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlowMID;

	void InitGlow(const FLinearColor& Color, float Opacity, float LightRadius);

	FLinearColor GlowColor = FLinearColor::White;
	float BaseOpacity = 0.5f;
	float BaseLightIntensity = 0.f;
	bool bIsPulse = false;
	float Duration = 0.2f;
	float Age = 0.f;
	FVector BaseScale = FVector::OneVector;
};
