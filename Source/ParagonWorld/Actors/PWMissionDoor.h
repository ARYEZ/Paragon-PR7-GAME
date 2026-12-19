#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWMissionDoor.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * A lit doorway. In the city it is the way in to a mission that plays inside a building; inside, it is the way
 * back out. Walk up and press E. It is only a marker: the game mode moves the hero.
 */
UCLASS()
class PARAGONWORLD_API APWMissionDoor : public AActor
{
	GENERATED_BODY()

public:
	APWMissionDoor();

	virtual void Tick(float DeltaSeconds) override;

	/** The door stands with its back to a wall: the actor's forward is the way out of the wall. */
	void Setup(const FString& InPlace, bool bInExit);
	const FString& GetPlaceName() const { return PlaceName; }
	bool IsExit() const { return bExit; }
	/** Dim while the inside is still being got ready. */
	void SetOpen(bool bInOpen);
	bool IsOpen() const { return bOpen; }
	/** True when the door wears the model made by Tools/make_doors_blender.py; false when it is the plain frame of blocks. */
	bool HasModel() const { return bModel; }
	/** 0: the shutter is down. 1: it is rolled all the way up. */
	float GetShutter() const { return Shutter; }

	bool IsInRange(const AActor* Other) const;
	/** Where someone who has just come through stands (feet on the ground), looking away from the door. */
	FVector GetStandPoint() const { return GetActorLocation() + GetActorForwardVector() * 140.f; }
	FRotator GetStandRotation() const { return FRotator(0.f, GetActorRotation().Yaw, 0.f); }

protected:
	UStaticMeshComponent* AddPart(const TCHAR* Name, const FVector& Centre, const FVector& Size);
	UStaticMeshComponent* AddModelPart(const TCHAR* Name);

	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UPointLightComponent> Light;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Frame;
	/** The model: steel frame, trim, roll-up shutter, lights, and the lit way through behind the shutter. */
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelFrame;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelTrim;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelShutter;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelLights;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelPortal;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LightsPaint;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> PortalPaint;
	UPROPERTY(VisibleAnywhere, Category = "Door") TObjectPtr<UStaticMeshComponent> ModelDepth;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DepthPaint;

	UPROPERTY(EditAnywhere, Category = "Door") float InteractRange = 330.f;

	FString PlaceName;
	bool bExit = false;
	bool bOpen = true;
	float Age = 0.f;
	float BaseLight = 5000.f;
	bool bModel = false;
	bool bHidden = false;
	float Shutter = 0.f;
	bool bWasNear = false;
};
