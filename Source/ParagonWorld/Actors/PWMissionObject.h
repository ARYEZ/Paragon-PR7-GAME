#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWMissionObject.generated.h"

class APWCharacterBase;
class UBoxComponent;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * A glowing object the hero has to find and search for a "recover" mission.
 * Searching takes a moment and is interrupted by walking away or being hit.
 */
UCLASS()
class APWMissionObject : public AActor
{
	GENERATED_BODY()

public:
	APWMissionObject();

	virtual void Tick(float DeltaSeconds) override;

	bool IsInRange(const AActor* Player) const;
	bool BeginSearch(APWCharacterBase* InSearcher);
	bool IsBeingSearched() const { return Searcher.IsValid(); }

	/** Turns the crate into a ticking bomb for "defuse" missions: red, urgent, and slower to deal with. */
	void MakeBomb();
	bool IsBomb() const { return bBomb; }
	/** The model is a thing in the way: people walk round it, not through it. */
	bool IsSolid() const;
	/** Wearing our own model (a case, or a device), not the glowing block that stands in when it is missing. */
	bool HasModel() const { return bModel; }
	float GetSearchProgress() const { return SearchTime > 0.f ? FMath::Clamp(Elapsed / SearchTime, 0.f, 1.f) : 0.f; }

protected:
	virtual void BeginPlay() override;
	void Interrupt(const TCHAR* Why);
	/** Puts on the case or the device, standing on the ground under the object. */
	void Dress();

	UPROPERTY(VisibleAnywhere, Category = "Object") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, Category = "Object") TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(VisibleAnywhere, Category = "Object") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(VisibleAnywhere, Category = "Object") TObjectPtr<UStaticMeshComponent> Lights;
	UPROPERTY(VisibleAnywhere, Category = "Object") TObjectPtr<UBoxComponent> Solid;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> LightsPaint;

	UPROPERTY(EditAnywhere, Category = "Object") float SearchTime = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Object") float InteractRange = 280.f;

	TWeakObjectPtr<APWCharacterBase> Searcher;
	float Elapsed = 0.f;
	float SearcherHealth = 0.f;
	float Age = 0.f;
	bool bBomb = false;
	bool bModel = false;
};
