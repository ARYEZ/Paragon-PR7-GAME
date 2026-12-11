#pragma once

#include "CoreMinimal.h"
#include "Characters/PWCharacterBase.h"
#include "InputActionValue.h"
#include "PWPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UPWGameplayAbility;
class APWPlayerState;

/**
 * The hero. Input is built in C++ at runtime (no input assets):
 *   WASD move, mouse look, Space jump / fly up, C or Ctrl fly down,
 *   1-9 hotbar powers, F flight, E talk to contact, F1-F3 pick level-up power.
 */
UCLASS()
class APWPlayerCharacter : public APWCharacterBase
{
	GENERATED_BODY()

public:
	APWPlayerCharacter();

	virtual void PossessedBy(AController* NewController) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual FVector GetAimPoint() const override;
	virtual void HandleDeath(AActor* Killer) override;

	/** Grants any powers the player state owns that this pawn does not have yet. */
	void SyncPowersFromPlayerState();
	/** Recomputes max health/endurance for the current hero level. */
	void ApplyLevelStats(bool bRefill);

	APWPlayerState* GetPWPlayerState() const;

	UFUNCTION(BlueprintPure, Category = "Powers")
	TSubclassOf<UPWGameplayAbility> GetTravelPower() const { return TravelPower; }

	bool IsFlying() const;
	FString GetCameraDebugString() const;

protected:
	virtual void BeginPlay() override;

	void BuildInput();

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnAscendStarted();
	void OnAscendHeld();
	void OnAscendReleased();
	void OnDescendHeld();
	void OnPowerSlot(int32 SlotIndex);
	void OnToggleFlight();
	void OnInteract();
	void OnChoosePower(int32 ChoiceIndex);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY(EditDefaultsOnly, Category = "Powers")
	TSubclassOf<UPWGameplayAbility> TravelPower;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AscendAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DescendAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FlightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> PowerActions;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> ChoiceActions;
};
