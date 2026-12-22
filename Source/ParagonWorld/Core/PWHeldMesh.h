#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "PWHeldMesh.generated.h"

class UAnimSequenceBase;

/**
 * A thing a character holds that has a skeleton of its own (a bow with a string): it loops one animation at rest
 * and plays another once, in step with its bearer's attack, then goes back to rest.
 */
UCLASS()
class PARAGONWORLD_API UPWHeldMesh : public USkeletalMeshComponent
{
	GENERATED_BODY()

public:
	void SetAnims(UAnimSequenceBase* InRest, UAnimSequenceBase* InAction);

	/** The bearer has just begun an attack. */
	void PlayAction();

	/** Stands still at one moment of the action (the look studio's photographs). */
	void ShowActionAt(float Seconds);

	bool HasAction() const { return Action != nullptr; }
	bool IsInAction() const { return bInAction; }

private:
	void Rest();

	UPROPERTY() TObjectPtr<UAnimSequenceBase> RestAnim;
	UPROPERTY() TObjectPtr<UAnimSequenceBase> Action;
	FTimerHandle RestTimer;
	bool bInAction = false;
};
