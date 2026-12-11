#include "AI/PWEnemyAIController.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "GAS/PWCombatLibrary.h"
#include "GAS/PWGameplayAbility.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Navigation/PathFollowingComponent.h"

APWEnemyAIController::APWEnemyAIController()
{
	PrimaryActorTick.bCanEverTick = true;
}

void APWEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	HomeLocation = InPawn ? InPawn->GetActorLocation() : FVector::ZeroVector;
	// Stagger thinking so a whole group doesn't act on the same frame.
	ThinkTimer = FMath::FRandRange(0.f, ThinkInterval);
}

APWEnemyCharacter* APWEnemyAIController::GetEnemy() const
{
	return Cast<APWEnemyCharacter>(GetPawn());
}

APWCharacterBase* APWEnemyAIController::FindPlayerTarget() const
{
	APWCharacterBase* Player = Cast<APWCharacterBase>(UGameplayStatics::GetPlayerPawn(this, 0));
	return (Player && !Player->IsDead()) ? Player : nullptr;
}

void APWEnemyAIController::Aggro(AActor* Attacker, bool bAlertGroup)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* NewTarget = Cast<APWCharacterBase>(Attacker);
	if (!Enemy || Enemy->IsDead() || !NewTarget || NewTarget->IsDead() || !UPWCombatLibrary::AreHostile(Enemy, NewTarget))
	{
		return;
	}

	const bool bWasIdle = State != EPWAIState::Combat;
	Target = NewTarget;
	State = EPWAIState::Combat;
	SetFocus(NewTarget);

	if (bWasIdle && bAlertGroup)
	{
		if (APWEnemySpawnGroup* Group = Enemy->GetSpawnGroup())
		{
			Group->AlertGroup(NewTarget, Enemy);
		}
	}
}

void APWEnemyAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APWEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy || Enemy->IsDead())
	{
		return;
	}

	if (Enemy->IsStunned())
	{
		StopMovement();
		RepathTimer = 0.f;
		return;
	}

	ThinkTimer -= DeltaSeconds;
	RepathTimer -= DeltaSeconds;

	// Direct steering needs input every frame.
	if (bUseDirectSteering && State != EPWAIState::Idle)
	{
		const FVector Goal = (State == EPWAIState::Combat && Target.IsValid()) ? Target->GetActorLocation() : HomeLocation;
		FVector Dir = Goal - Enemy->GetActorLocation();
		Dir.Z = 0.f;
		const float StopDist = State == EPWAIState::Combat ? Enemy->GetAttackRange() * 0.8f : 100.f;
		if (Dir.Size() > StopDist)
		{
			Enemy->AddMovementInput(Dir.GetSafeNormal(), 1.f);
		}
	}

	if (ThinkTimer > 0.f)
	{
		return;
	}
	ThinkTimer = ThinkInterval;

	switch (State)
	{
	case EPWAIState::Idle:      TickIdle(); break;
	case EPWAIState::Combat:    TickCombat(ThinkInterval); break;
	case EPWAIState::Returning: TickReturning(); break;
	}
}

void APWEnemyAIController::TickIdle()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* Player = FindPlayerTarget();
	if (!Player)
	{
		return;
	}

	const float Dist = FVector::Dist(Player->GetActorLocation(), Enemy->GetActorLocation());
	if (Dist <= AggroRadius && LineOfSightTo(Player))
	{
		Aggro(Player);
	}
}

void APWEnemyAIController::TickCombat(float DeltaSeconds)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* Victim = Target.Get();

	const bool bTargetGone = !Victim || Victim->IsDead();
	const bool bTooFarFromHome = FVector::Dist(Enemy->GetActorLocation(), HomeLocation) > LeashRadius;
	if (bTargetGone || bTooFarFromHome)
	{
		Target.Reset();
		ClearFocus(EAIFocusPriority::Gameplay);
		State = EPWAIState::Returning;
		RepathTimer = 0.f;
		return;
	}

	const FVector ToTarget = Victim->GetActorLocation() - Enemy->GetActorLocation();
	const float Dist2D = ToTarget.Size2D();
	const float DistZ = FMath::Abs(ToTarget.Z);
	const bool bHasSight = LineOfSightTo(Victim);

	// Boss opens with the slam when the hero is close.
	if (Enemy->GetSecondaryAttack() && Dist2D <= Enemy->GetSecondaryRange() && DistZ < 300.f)
	{
		if (Enemy->TryActivatePower(Enemy->GetSecondaryAttack()))
		{
			return;
		}
	}

	const float Range = Enemy->GetAttackRange();
	const bool bInRange = Enemy->IsRanged()
		? (ToTarget.Size() <= Range && bHasSight)
		: (Dist2D <= Range && DistZ < 200.f);

	if (bInRange)
	{
		StopMovement();
		Enemy->FaceTowards(Victim->GetActorLocation());
		Enemy->TryActivatePower(Enemy->GetPrimaryAttack());
		return;
	}

	if (RepathTimer <= 0.f)
	{
		RepathTimer = 0.5f;
		MoveTowards(Victim->GetActorLocation(), Victim, Range * 0.6f);
	}
}

void APWEnemyAIController::TickReturning()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (FVector::Dist2D(Enemy->GetActorLocation(), HomeLocation) < 150.f)
	{
		StopMovement();
		bUseDirectSteering = false;
		Enemy->ResetVitals();
		State = EPWAIState::Idle;
		return;
	}

	if (RepathTimer <= 0.f)
	{
		RepathTimer = 1.f;
		MoveTowards(HomeLocation, nullptr, 50.f);
	}

	// Re-engage if the hero comes back while we walk home.
	TickIdle();
}

void APWEnemyAIController::MoveTowards(const FVector& Location, AActor* GoalActor, float AcceptanceRadius)
{
	const EPathFollowingRequestResult::Type Result = GoalActor
		? MoveToActor(GoalActor, AcceptanceRadius)
		: MoveToLocation(Location, AcceptanceRadius);

	// No navmesh (or unreachable, e.g. a flying hero): steer directly.
	bUseDirectSteering = (Result == EPathFollowingRequestResult::Failed);
}
