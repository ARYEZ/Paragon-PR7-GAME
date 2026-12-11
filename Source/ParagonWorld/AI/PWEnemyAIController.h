#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "PWEnemyAIController.generated.h"

class APWEnemyCharacter;
class APWCharacterBase;

UENUM()
enum class EPWAIState : uint8
{
	Idle,
	Combat,
	Returning
};

/**
 * Small C++ state machine (no behavior tree assets):
 * Idle at spawn point -> aggro on sight/damage/group alert -> chase and attack -> leash home.
 * Uses the navmesh when present, otherwise steers straight at the target.
 */
UCLASS()
class APWEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	APWEnemyAIController();

	virtual void Tick(float DeltaSeconds) override;

	/** Start fighting Attacker (alerts the rest of the group too). */
	void Aggro(AActor* Attacker, bool bAlertGroup = true);

	EPWAIState GetState() const { return State; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

	void TickIdle();
	void TickCombat(float DeltaSeconds);
	void TickReturning();
	void MoveTowards(const FVector& Location, AActor* GoalActor, float AcceptanceRadius);

	APWEnemyCharacter* GetEnemy() const;
	APWCharacterBase* FindPlayerTarget() const;

	UPROPERTY(EditAnywhere, Category = "AI")
	float AggroRadius = 1600.f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float LeashRadius = 4000.f;

	UPROPERTY(EditAnywhere, Category = "AI")
	float ThinkInterval = 0.25f;

	EPWAIState State = EPWAIState::Idle;
	TWeakObjectPtr<APWCharacterBase> Target;
	FVector HomeLocation = FVector::ZeroVector;
	float ThinkTimer = 0.f;
	float RepathTimer = 0.f;
	bool bUseDirectSteering = false;
};
