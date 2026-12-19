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

	/** How near the hero has to come before this villain notices. */
	void SetAggroRadius(float Radius) { AggroRadius = Radius; }
	float GetAggroRadius() const { return AggroRadius; }

	/** Run from the current target for Duration seconds (badly hurt minions do this by themselves, once). */
	void StartFleeing(float Duration);
	/** A robbery's bagman: stop fighting and run for To, whatever hits him on the way. Holds still stop him. */
	void StartEscape(const FVector& To, float RunSpeed);
	bool IsEscaping() const { return bEscaping; }
	bool IsFleeing() const;

	/** The pawn changed sides (confused, or back to normal): drop the old target and pick a fitting one. */
	void OnAllegianceChanged();
	APWCharacterBase* GetCombatTarget() const { return Target.Get(); }
	/** Taunt: turn on By and stay on them for Seconds, whoever else attacks in the meantime. True if By became the target. */
	bool Taunt(APWCharacterBase* By, float Seconds);
	bool IsTaunted() const;

protected:
	virtual void OnPossess(APawn* InPawn) override;

	void TickIdle();
	void TickCombat(float DeltaSeconds);
	void TickReturning();
	/** A summoned ally treats the hero as home. True if it had to jump to catch up. */
	bool StayWithLeader();
	void MoveTowards(const FVector& Location, AActor* GoalActor, float AcceptanceRadius);

	APWEnemyCharacter* GetEnemy() const;
	APWCharacterBase* FindPlayerTarget() const;
	/** Nearest living villain this pawn is currently hostile to (only a confused villain has any). */
	APWCharacterBase* FindVillainTarget(float Radius) const;
	/** The nearest of the hero's helpers (a summoned pet or an echo) in sight within Radius. Turned villains are left alone until they strike. */
	APWCharacterBase* FindHeroAllyTarget(float Radius) const;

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
	float FloorCheckTimer = 0.f;
	bool bUseDirectSteering = false;

	/** Minions below this health fraction may break and run. */
	UPROPERTY(EditAnywhere, Category = "AI")
	float FleeHealthFraction = 0.25f;
	UPROPERTY(EditAnywhere, Category = "AI")
	float FleeChance = 0.4f;
	/** Ranged villains back away when the hero gets this close. */
	UPROPERTY(EditAnywhere, Category = "AI")
	float KiteDistance = 380.f;

	void TickWander();
	void RestoreSpeed();
	/** Heads for a reachable spot away from the target; falls back to steering straight away. */
	void MoveAway(float Distance);
	bool bSteerAway = false;

	double FleeUntil = 0.0;
	bool bEscaping = false;
	FVector EscapeTarget = FVector::ZeroVector;
	float EscapeStuckTime = 0.f;
	bool bEscapeDirect = false;
	FVector EscapeProgressLoc = FVector::ZeroVector;
	float EscapeProgressTimer = 0.f;
	double EscapeForceDirectUntil = 0.0;
	double TauntedUntil = 0.0;
	bool bFleeRolled = false;
	double KiteUntil = 0.0;
	double NextKiteTime = 0.0;
	double NextGiveGroundTime = 0.0;
	double NextWanderTime = 0.0;
	float SavedWalkSpeed = 0.f;

	/** Snagged on a bollard or a fence post while trying to move: hop over it, or step sideways and path again. */
	float StuckTime = 0.f;
	/** Until the next thing to do while standing about. */
	float EmoteTime = 0.f;
	/** Somebody is coming, not yet close enough to fight: the villain turns to watch them. */
	bool bWatching = false;
	/** Which way they stood before turning to watch, to turn back to once the hero has gone. */
	float YawBeforeWatch = 0.f;
	bool bTurningBack = false;
	float WatchCheckTime = 0.f;
	double SidestepUntil = 0.0;
	FVector SidestepDir = FVector::ZeroVector;
	bool bSidestepLeft = false;
	int32 Sidesteps = 0;

public:
	int32 GetSidesteps() const { return Sidesteps; }
	bool IsWatching() const { return bWatching; }
	/** How many times any villain has turned to watch a hero come near. */
	static int32 GetTotalWatches();
	/** How many times any villain has stepped back from a hero it had pressed against a wall. */
	static int32 GetTotalGiveGrounds();
	/** Every hop or sidestep by any villain since the game started (for the self-test). */
	static int32 GetTotalUnsticks();
};
