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
	/** A big area pulse drawn as a shockwave ring. */
	bool IsRing() const { return bIsRing; }
	APWPowerVisual();

	static APWPowerVisual* SpawnBeam(const UObject* WorldContext, const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float Duration);
	static APWPowerVisual* SpawnPulse(const UObject* WorldContext, const FVector& Center, float Radius, const FLinearColor& Color, float Duration);

	/**
	 * Plays one of the asset packs' particle effects by short name ("BoltImpact", "Burst", ...).
	 * Unknown names and missing assets do nothing, so the game still runs without the packs.
	 * Attached effects live as long as what they are attached to; loose ones are cleaned up after a few seconds.
	 */
	static class UParticleSystemComponent* SpawnEffect(const UObject* WorldContext, FName Key, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.f, USceneComponent* AttachTo = nullptr);
	/** The same for any particle asset by its full path (the looks gallery uses this to audition effects). */
	static class UParticleSystemComponent* SpawnEffectAsset(const UObject* WorldContext, const TCHAR* AssetPath, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.f, USceneComponent* AttachTo = nullptr);
	static bool HasEffect(FName Key);
	/** The pack effect when there is one, the plain glowing pulse when there is not (so nothing ever shows both). */
	static void SpawnEffectOrPulse(const UObject* WorldContext, FName Key, const FVector& Location, float PulseRadius, const FLinearColor& PulseColor, float PulseDuration,
		const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.f);
	static int32 GetEffectsPlayed();

	/**
	 * Plays one of the asset packs' voice sounds by short name ("HeroPain", "BossDeath", ...), at most once
	 * every MinGap seconds per name. Only wordless effort sounds are used. Missing assets do nothing.
	 */
	static bool PlayVoice(const AActor* Speaker, FName Key, float MinGap = 0.f, float Pitch = 1.f);
	static int32 GetVoicesPlayed();
	/** Loads every effect up front so the first use in a fight does not hitch. */
	static void PreloadEffects();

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
	bool bIsRing = false;
	float Duration = 0.2f;
	float Age = 0.f;
	FVector BaseScale = FVector::OneVector;
};
