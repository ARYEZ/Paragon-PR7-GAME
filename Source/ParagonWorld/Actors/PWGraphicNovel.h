#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWGraphicNovel.generated.h"

class APostProcessVolume;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;

/** One transient print treatment per game world, only spawned by -PWGraphicNovel. */
UCLASS(Transient, NotBlueprintable)
class APWGraphicNovel : public AActor
{
	GENERATED_BODY()

public:
	APWGraphicNovel();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	bool IsRendering() const;
	void SetRendering(bool bOn);

private:
	void UpdateCast();
	void ReleaseCast();
	void ApplyPrint();
	UPROPERTY(Transient) TObjectPtr<APostProcessVolume> Volume;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Paint;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Paper;
	TSet<TWeakObjectPtr<UPrimitiveComponent>> Tagged;
	float UntilRefresh = 0.f;
	float LastTexture = -1.f;
	float LastWeight = -1.f;
};
