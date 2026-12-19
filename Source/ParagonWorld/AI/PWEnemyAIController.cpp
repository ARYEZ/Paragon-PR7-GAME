#include "AI/PWEnemyAIController.h"
#include "Components/CapsuleComponent.h"
#include "NavigationData.h"
#include "EngineUtils.h"
#include "GAS/PWEnemyPowers.h"
#include "ParagonWorld.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Navigation/PathFollowingComponent.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UI/PWHUD.h"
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

static int32 GTotalUnsticks = 0;
static int32 GTotalWatches = 0;
static int32 GTotalGiveGrounds = 0;

int32 APWEnemyAIController::GetTotalGiveGrounds()
{
	return GTotalGiveGrounds;
}

int32 APWEnemyAIController::GetTotalWatches()
{
	return GTotalWatches;
}

int32 APWEnemyAIController::GetTotalUnsticks()
{
	return GTotalUnsticks;
}

APWCharacterBase* APWEnemyAIController::FindVillainTarget(float Radius) const
{
	const APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* Best = nullptr;
	float BestSq = FMath::Square(Radius);
	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); Enemy && It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), Enemy->GetActorLocation());
		if (!It->IsDead() && DistSq < BestSq && UPWCombatLibrary::AreHostile(Enemy, *It))
		{
			BestSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

APWCharacterBase* APWEnemyAIController::FindHeroAllyTarget(float Radius) const
{
	const APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* Best = nullptr;
	float BestSq = FMath::Square(Radius);
	for (TActorIterator<APWCharacterBase> It(GetWorld()); Enemy && It; ++It)
	{
		const APWEnemyCharacter* AsEnemy = Cast<APWEnemyCharacter>(*It);
		if (It->IsDead() || It->IsPlayerHero() || It->GetTeamId() != PWTeam::Heroes || (AsEnemy && !AsEnemy->IsSummoned()))
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), Enemy->GetActorLocation());
		if (DistSq < BestSq && UPWCombatLibrary::AreHostile(Enemy, *It) && LineOfSightTo(*It))
		{
			BestSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

void APWEnemyAIController::OnAllegianceChanged()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy || Enemy->IsDead())
	{
		return;
	}
	Target.Reset();
	ClearFocus(EAIFocusPriority::Gameplay);
	StopMovement();
	RepathTimer = 0.f;
	FleeUntil = 0.0;
	KiteUntil = 0.0;
	RestoreSpeed();

	APWCharacterBase* Next = Enemy->IsConfused() ? FindVillainTarget(3000.f) : FindPlayerTarget();
	if (Next && FVector::Dist(Next->GetActorLocation(), Enemy->GetActorLocation()) < 3000.f)
	{
		Aggro(Next, false);
	}
	else
	{
		State = EPWAIState::Returning;
	}
}

bool APWEnemyAIController::IsTaunted() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < TauntedUntil;
}

bool APWEnemyAIController::Taunt(APWCharacterBase* By, float Seconds)
{
	TauntedUntil = 0.0;
	Aggro(By, false);
	if (!By || Target.Get() != By)
	{
		return false;
	}
	TauntedUntil = GetWorld()->GetTimeSeconds() + Seconds;
	return true;
}

void APWEnemyAIController::Aggro(AActor* Attacker, bool bAlertGroup)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	APWCharacterBase* NewTarget = Cast<APWCharacterBase>(Attacker);
	if (!Enemy || Enemy->IsDead() || !NewTarget || NewTarget->IsDead() || !UPWCombatLibrary::AreHostile(Enemy, NewTarget))
	{
		return; // (includes a turned villain struck by the hero: it does not hit back)
	}
	Enemy->StopIdleEmote(); // there is a fight
	if (bEscaping)
	{
		return; // the bagman does not stop to fight
	}
	if (IsTaunted() && NewTarget != Target.Get() && Target.IsValid() && !Target->IsDead() && UPWCombatLibrary::AreHostile(Enemy, Target.Get()))
	{
		return; // taunted: it only has eyes for the one who taunted it
	}

	RestoreSpeed();
	const bool bWasIdle = State != EPWAIState::Combat;
	Target = NewTarget;
	State = EPWAIState::Combat;
	SetFocus(NewTarget);

	if (bWasIdle && bAlertGroup)
	{
		// The one who spots the hero shouts about it.
		if (NewTarget->IsPlayerHero())
		{
			Enemy->Bark();
		}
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

	// Safety net: a villain that has dropped below everything walkable (a gap in the level) goes back to its corner,
	// rather than standing under the street where nobody can reach it.
	FloorCheckTimer -= DeltaSeconds;
	if (FloorCheckTimer <= 0.f)
	{
		FloorCheckTimer = 1.f;
		const UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		const ANavigationData* NavData = NavSys ? NavSys->GetDefaultNavDataInstance() : nullptr;
		if (NavData && NavData->GetBounds().IsValid && !HomeLocation.IsZero() && Enemy->GetActorLocation().Z < NavData->GetBounds().Min.Z - 300.f)
		{
			StopMovement();
			Enemy->GetCharacterMovement()->StopMovementImmediately();
			Enemy->SetActorLocation(HomeLocation + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
			RepathTimer = 0.f;
		}
	}

	if (Enemy->IsStunned())
	{
		StopMovement();
		RepathTimer = 0.f;
		return;
	}

	ThinkTimer -= DeltaSeconds;
	RepathTimer -= DeltaSeconds;

	if (bEscaping)
	{
		// Running for the getaway: no fighting, no going home. If something holds him up, hop it.
		if (RepathTimer <= 0.f)
		{
			RepathTimer = 1.f;
			// No route, or only part of one (he was knocked somewhere the navmesh does not join up)? Then run straight at it.
			bool bNoRoute = GetWorld()->GetTimeSeconds() < EscapeForceDirectUntil
				|| MoveToLocation(EscapeTarget, 80.f, false, true, true) == EPathFollowingRequestResult::Failed;
			if (!bNoRoute && GetPathFollowingComponent())
			{
				const FNavPathSharedPtr Route = GetPathFollowingComponent()->GetPath();
				bNoRoute = Route.IsValid() && Route->IsPartial();
			}
			if (bNoRoute)
			{
				StopMovement();
				if (!bEscapeDirect)
				{
					UE_LOG(LogParagonWorld, Display, TEXT("Bagman %s has no route to the getaway: running straight for it"), *Enemy->GetCharacterName().ToString());
				}
			}
			bEscapeDirect = bNoRoute;
		}
		if (bEscapeDirect)
		{
			Enemy->AddMovementInput((EscapeTarget - Enemy->GetActorLocation()).GetSafeNormal2D(), 1.f);
		}
		// Watchdog: whatever the cause, two seconds without real ground covered means the route is not working.
		EscapeProgressTimer += DeltaSeconds;
		if (EscapeProgressTimer >= 2.f)
		{
			const float Covered = FVector::Dist2D(Enemy->GetActorLocation(), EscapeProgressLoc);
			if (Covered < 250.f && FVector::Dist2D(Enemy->GetActorLocation(), EscapeTarget) > 250.f)
			{
				const FNavPathSharedPtr Route = GetPathFollowingComponent() ? GetPathFollowingComponent()->GetPath() : FNavPathSharedPtr();
				UE_LOG(LogParagonWorld, Display, TEXT("Bagman %s stalled (%.0f cm in 2 s; move status %d, route %s, %d points, speed %.0f, falling %d): running straight for it"),
					*Enemy->GetCharacterName().ToString(), Covered, static_cast<int32>(GetMoveStatus()),
					!Route.IsValid() ? TEXT("none") : Route->IsPartial() ? TEXT("partial") : TEXT("whole"), Route.IsValid() ? Route->GetPathPoints().Num() : 0,
					Enemy->GetVelocity().Size2D(), Enemy->GetCharacterMovement()->IsFalling() ? 1 : 0);
				EscapeForceDirectUntil = GetWorld()->GetTimeSeconds() + 3.0;
				StopMovement();
				bEscapeDirect = true;
			}
			EscapeProgressTimer = 0.f;
			EscapeProgressLoc = Enemy->GetActorLocation();
		}
		const bool bHeldUp = !Enemy->GetCharacterMovement()->IsFalling() && Enemy->GetVelocity().SizeSquared2D() < FMath::Square(40.f)
			&& FVector::Dist2D(Enemy->GetActorLocation(), EscapeTarget) > 250.f;
		EscapeStuckTime = bHeldUp ? EscapeStuckTime + DeltaSeconds : 0.f;
		if (EscapeStuckTime > 0.8f)
		{
			EscapeStuckTime = 0.f;
			// Hop the way the route goes (it may start round a corner), or straight at the getaway when there is none.
			FVector Ahead = (!bEscapeDirect && GetPathFollowingComponent()) ? GetPathFollowingComponent()->GetCurrentDirection().GetSafeNormal2D() : FVector::ZeroVector;
			if (Ahead.IsNearlyZero())
			{
				Ahead = (EscapeTarget - Enemy->GetActorLocation()).GetSafeNormal2D();
			}
			Enemy->LaunchCharacter(Ahead * 420.f + FVector(0.f, 0.f, 540.f), true, true);
			RepathTimer = 1.2f;
		}
		return;
	}

	// Street furniture the navmesh knows nothing about (bollards, posts, low planters) can hold a villain in
	// place while it is trying to get somewhere. Notice that, then hop over the thing or step around it.
	const double NowSeconds = GetWorld()->GetTimeSeconds();
	const bool bTryingToMove = GetMoveStatus() == EPathFollowingStatus::Moving || (bUseDirectSteering && State != EPWAIState::Idle);
	if (NowSeconds < SidestepUntil)
	{
		Enemy->AddMovementInput(SidestepDir, 1.f);
	}
	else if (State != EPWAIState::Idle && bTryingToMove && !Enemy->GetCharacterMovement()->IsFalling() && Enemy->GetVelocity().SizeSquared2D() < FMath::Square(100.f))
	{
		const FVector Goal = (State == EPWAIState::Combat && Target.IsValid()) ? Target->GetActorLocation() : HomeLocation;
		const bool bFarFromGoal = FVector::Dist2D(Goal, Enemy->GetActorLocation()) > Enemy->GetAttackRange() * 1.2f + 100.f;
		StuckTime = bFarFromGoal ? StuckTime + DeltaSeconds : 0.f;
		if (StuckTime > 0.7f)
		{
			StuckTime = 0.f;
			++Sidesteps;
			++GTotalUnsticks;
			UE_LOG(LogParagonWorld, Display, TEXT("AI unstick #%d: %s %s at %s"), Sidesteps, *Enemy->GetCharacterName().ToString(), (Sidesteps % 2 == 1) ? TEXT("hops") : TEXT("sidesteps"), *Enemy->GetActorLocation().ToCompactString());
			// Head for the next corner of the path when there is one, else straight for the goal.
			FVector Ahead = (Goal - Enemy->GetActorLocation()).GetSafeNormal2D();
			if (GetMoveStatus() == EPathFollowingStatus::Moving && GetPathFollowingComponent())
			{
				const FVector ToCorner = (GetPathFollowingComponent()->GetCurrentTargetLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
				Ahead = ToCorner.IsNearlyZero() ? Ahead : ToCorner;
			}
			if (Sidesteps % 2 == 1)
			{
				// First answer: jump it. Clears anything up to waist height.
				Enemy->LaunchCharacter(Ahead * 420.f + FVector(0.f, 0.f, 540.f), true, true);
				RepathTimer = 1.2f;
			}
			else
			{
				bSidestepLeft = !bSidestepLeft;
				SidestepDir = Ahead.RotateAngleAxis(bSidestepLeft ? -75.f : 75.f, FVector::UpVector);
				SidestepUntil = NowSeconds + 0.6;
				StopMovement();
				RepathTimer = 0.6f;
			}
		}
	}
	else
	{
		StuckTime = 0.f;
	}

	// Fleeing and backing off are steered by hand: a path to "somewhere over there" is not reliable.
	const bool bBackingOff = State == EPWAIState::Combat && Target.IsValid() && (IsFleeing() || GetWorld()->GetTimeSeconds() < KiteUntil);
	if (bBackingOff && !bSteerAway)
	{
		// following a path picked by MoveAway
	}
	else if (bBackingOff)
	{
		FVector Away = Enemy->GetActorLocation() - Target->GetActorLocation();
		Away.Z = 0.f;
		Enemy->AddMovementInput(Away.GetSafeNormal(), 1.f);
	}
	// Direct steering needs input every frame.
	else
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

bool APWEnemyAIController::StayWithLeader()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	const APWCharacterBase* Leader = FindPlayerTarget();
	if (!Enemy || !Enemy->IsSummoned() || !Leader)
	{
		return false;
	}
	HomeLocation = Leader->GetActorLocation();
	if (FVector::Dist2D(Enemy->GetActorLocation(), HomeLocation) > 2500.f)
	{
		// The hero flew or ran off: appear at their side rather than trail across the city.
		Target.Reset();
		ClearFocus(EAIFocusPriority::Gameplay);
		StopMovement();
		State = EPWAIState::Idle;
		Enemy->SetActorLocation(HomeLocation - Leader->GetActorForwardVector() * 220.f + FVector(0.f, 0.f, 30.f), false, nullptr, ETeleportType::TeleportPhysics);
		return true;
	}
	return false;
}

void APWEnemyAIController::TickIdle()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	// Standing about with nobody to fight, a villain finds something to do now and then (not all of a gang at once).
	if (EmoteTime <= 0.f) { EmoteTime = FMath::FRandRange(2.f, 14.f); }
	EmoteTime -= GetWorld()->GetDeltaSeconds();
	if (EmoteTime <= 0.f)
	{
		EmoteTime = FMath::FRandRange(8.f, 18.f);
		static const bool bAllowed = PWRandomBehavioursEnabled(); // (a scripted test run keeps its villains still)
		if (bAllowed && !Enemy->IsSummoned() && !Enemy->IsConfused() && Enemy->GetVelocity().SizeSquared2D() < 100.f) { Enemy->PlayIdleEmote(); }
	}
	if (Enemy->GetVelocity().SizeSquared2D() > 900.f) { Enemy->StopIdleEmote(); } // nobody leans on a gun while walking
	if (Enemy->IsSummoned() && StayWithLeader())
	{
		return;
	}
	if (Enemy->IsConfused())
	{
		// Turned against its own: it goes looking for villains, not for the hero.
		if (APWCharacterBase* Villain = FindVillainTarget(AggroRadius * 1.5f))
		{
			Aggro(Villain, false);
		}
		else if (Enemy->IsSummoned())
		{
			// Nothing to fight: heel.
			const APWCharacterBase* Leader = FindPlayerTarget();
			const float Dist = Leader ? FVector::Dist2D(Leader->GetActorLocation(), Enemy->GetActorLocation()) : 0.f;
			if (Leader && Dist > 420.f && RepathTimer <= 0.f)
			{
				RepathTimer = 0.5f;
				MoveTowards(Leader->GetActorLocation(), const_cast<APWCharacterBase*>(Leader), 260.f);
			}
		}
		return;
	}
	APWCharacterBase* Player = FindPlayerTarget();
	if (!Player)
	{
		return;
	}

	const float Dist = FVector::Dist(Player->GetActorLocation(), Enemy->GetActorLocation());
	if (Dist <= AggroRadius * Player->GetNoticeScale() && LineOfSightTo(Player))
	{
		Aggro(Player);
	}
	else if (APWCharacterBase* Helper = FindHeroAllyTarget(AggroRadius * 0.8f))
	{
		Aggro(Helper); // the hero's pet wandered too close
	}
	else if (State == EPWAIState::Idle)
	{
		// A hero in sight but not yet close enough to fight is watched: the villain turns to face them as they come.
		// (A hero who is hard to notice is watched from no further off than they would be noticed.)
		const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
		WatchCheckTime -= DeltaSeconds;
		if (WatchCheckTime <= 0.f)
		{
			WatchCheckTime = 0.4f;
			const bool bNow = Dist <= AggroRadius * Player->GetNoticeScale() * 1.9f && !Player->IsDead() && LineOfSightTo(Player);
			if (bNow && !bWatching)
			{
				++GTotalWatches;
				if (!bTurningBack) { YawBeforeWatch = Enemy->GetActorRotation().Yaw; }
				static const bool bMutter = PWRandomBehavioursEnabled(); // (a scripted test run keeps its villains quiet until the fight)
				if (bMutter) { Enemy->Bark(false, true); }
			}
			bTurningBack = bNow ? false : (bWatching || bTurningBack);
			bWatching = bNow;
		}
		if (bWatching && Enemy->GetVelocity().SizeSquared2D() < 100.f)
		{
			const FRotator Now = Enemy->GetActorRotation();
			const FRotator Want(0.f, (Player->GetActorLocation() - Enemy->GetActorLocation()).Rotation().Yaw, 0.f);
			Enemy->SetActorRotation(FMath::RInterpTo(Now, Want, DeltaSeconds, 2.5f));
			return; // (no shuffling off while keeping an eye on somebody)
		}
		if (bTurningBack)
		{
			// The hero has gone: back to the huddle.
			const FRotator Now = Enemy->GetActorRotation();
			if (Enemy->GetVelocity().SizeSquared2D() > 100.f || FMath::Abs(FMath::FindDeltaAngleDegrees(Now.Yaw, YawBeforeWatch)) < 2.f) { bTurningBack = false; }
			else { Enemy->SetActorRotation(FMath::RInterpTo(Now, FRotator(0.f, YawBeforeWatch, 0.f), DeltaSeconds, 2.5f)); }
		}
		TickWander();
	}
}

void APWEnemyAIController::TickWander()
{
	// Idle villains shuffle about their spot instead of standing like statues.
	static const bool bAllowed = PWRandomBehavioursEnabled();
	APWEnemyCharacter* Enemy = GetEnemy();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bAllowed || Enemy->GetRank() == EPWEnemyRank::Boss || Enemy->GetRank() == EPWEnemyRank::Monster)
	{
		return;
	}
	if (NextWanderTime == 0.0)
	{
		NextWanderTime = Now + FMath::FRandRange(3.f, 12.f);
		return;
	}
	if (Now < NextWanderTime)
	{
		return;
	}
	NextWanderTime = Now + FMath::FRandRange(6.f, 14.f);

	UCharacterMovementComponent* Move = Enemy->GetCharacterMovement();
	if (SavedWalkSpeed <= 0.f)
	{
		SavedWalkSpeed = Move->MaxWalkSpeed;
	}
	Move->MaxWalkSpeed = 140.f;
	const FVector2D Offset = FMath::RandPointInCircle(260.f);
	MoveToLocation(HomeLocation + FVector(Offset.X, Offset.Y, 0.f), 40.f);
}

void APWEnemyAIController::RestoreSpeed()
{
	if (SavedWalkSpeed > 0.f)
	{
		if (APWEnemyCharacter* Enemy = GetEnemy())
		{
			Enemy->GetCharacterMovement()->MaxWalkSpeed = SavedWalkSpeed;
		}
		SavedWalkSpeed = 0.f;
	}
}

void APWEnemyAIController::MoveAway(float Distance)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	const APWCharacterBase* Threat = Target.Get();
	bSteerAway = true;
	if (!Enemy || !Threat)
	{
		return;
	}
	const FVector From = Enemy->GetActorLocation();
	FVector Away = From - Threat->GetActorLocation();
	Away.Z = 0.f;
	Away = Away.GetSafeNormal();
	if (Away.IsNearlyZero())
	{
		Away = Enemy->GetActorForwardVector();
	}

	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Nav)
	{
		StopMovement();
		return;
	}
	// Straight away first, then fan out to either side until a walkable spot turns up.
	static const float Angles[] = { 0.f, 40.f, -40.f, 80.f, -80.f, 120.f, -120.f };
	const float CurrentDist = FVector::Dist2D(From, Threat->GetActorLocation());
	for (const float Angle : Angles)
	{
		const FVector Goal = From + Away.RotateAngleAxis(Angle, FVector::UpVector) * Distance;
		FNavLocation NavGoal;
		if (Nav->ProjectPointToNavigation(Goal, NavGoal, FVector(150.f, 150.f, 400.f))
			&& FVector::Dist2D(NavGoal.Location, Threat->GetActorLocation()) > CurrentDist + Distance * 0.3f
			&& MoveToLocation(NavGoal.Location, 60.f) == EPathFollowingRequestResult::RequestSuccessful)
		{
			bSteerAway = false;
			return;
		}
	}
	StopMovement();
}

void APWEnemyAIController::StartEscape(const FVector& To, float RunSpeed)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy || Enemy->IsDead())
	{
		return;
	}
	RestoreSpeed();
	bEscaping = true;
	EscapeTarget = To;
	EscapeStuckTime = 0.f;
	bEscapeDirect = false;
	EscapeProgressLoc = Enemy->GetActorLocation();
	EscapeProgressTimer = 0.f;
	EscapeForceDirectUntil = 0.0;
	// His own crew must not box him in: he runs straight through them.
	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != Enemy && It->GetTeamId() == Enemy->GetTeamId() && FVector::DistSquared(It->GetActorLocation(), Enemy->GetActorLocation()) < FMath::Square(2500.f))
		{
			Enemy->MoveIgnoreActorAdd(*It);
			It->MoveIgnoreActorAdd(Enemy);
		}
	}
	Target = nullptr;
	ClearFocus(EAIFocusPriority::Gameplay);
	State = EPWAIState::Combat; // (not idle: nothing may send him home or set him wandering)
	bUseDirectSteering = false;
	Enemy->GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
	RepathTimer = 0.f;
	APWHUD::AddFloatingText(Enemy, Enemy->GetActorLocation() + FVector(0.f, 0.f, 140.f), TEXT("runs for it!"), FLinearColor(1.f, 0.8f, 0.4f), 1.2f);
}

void APWEnemyAIController::StartFleeing(float Duration)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (!Enemy || Enemy->IsDead())
	{
		return;
	}
	bFleeRolled = true;
	FleeUntil = GetWorld()->GetTimeSeconds() + Duration;
	RepathTimer = 0.f;
	APWHUD::AddFloatingText(Enemy, Enemy->GetActorLocation() + FVector(0.f, 0.f, 140.f), TEXT("flees!"), FLinearColor(0.8f, 0.8f, 1.f), 0.9f);
}

bool APWEnemyAIController::IsFleeing() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < FleeUntil;
}

void APWEnemyAIController::TickCombat(float DeltaSeconds)
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (StayWithLeader())
	{
		return;
	}
	APWCharacterBase* Victim = Target.Get();

	// (A target that changed sides - a villain confused, or one that came round - is no longer a target.)
	const bool bTargetGone = !Victim || Victim->IsDead() || !UPWCombatLibrary::AreHostile(Enemy, Victim);
	const bool bTooFarFromHome = FVector::Dist(Enemy->GetActorLocation(), HomeLocation) > LeashRadius;
	if (bTargetGone && !bTooFarFromHome)
	{
		// Something else to fight? A confused villain picks its next victim; the others go back to the hero
		// once the turncoat or the hero's pet is out of the picture.
		APWCharacterBase* Next = Enemy->IsConfused() ? FindVillainTarget(3000.f)
			: ((Victim && Victim->IsPlayerHero()) ? nullptr : FindPlayerTarget());
		if (Next && UPWCombatLibrary::AreHostile(Enemy, Next) && FVector::Dist(Next->GetActorLocation(), Enemy->GetActorLocation()) < LeashRadius)
		{
			Target = Next;
			SetFocus(Next);
			RepathTimer = 0.f;
			return;
		}
	}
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
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bMinion = Enemy->GetRank() == EPWEnemyRank::MeleeMinion || Enemy->GetRank() == EPWEnemyRank::RangedMinion;

	// Badly hurt minions sometimes lose their nerve.
	if (bMinion && !bFleeRolled && Enemy->GetHealth() <= Enemy->GetMaxHealth() * FleeHealthFraction)
	{
		bFleeRolled = true;
		static const bool bRandomFlee = PWRandomBehavioursEnabled();
		if (bRandomFlee && FMath::FRand() < FleeChance)
		{
			StartFleeing(4.f);
		}
	}
	if (IsFleeing())
	{
		ClearFocus(EAIFocusPriority::Gameplay);
		if (RepathTimer <= 0.f)
		{
			RepathTimer = 1.0f;
			MoveAway(900.f);
		}
		return;
	}

	SetFocus(Victim);

	// A brawler that has walked its target into a wall or a corner gives ground: body to body with a wall behind them, the
	// hero could not step out from under a boss, and the fight was over without a blow.
	if (!Enemy->IsRanged() && Now >= NextGiveGroundTime && Dist2D < Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() + Victim->GetCapsuleComponent()->GetScaledCapsuleRadius() + 35.f)
	{
		const FVector Push = ToTarget.GetSafeNormal2D();
		const float Behind = Victim->GetCapsuleComponent()->GetScaledCapsuleRadius() + 110.f;
		FCollisionQueryParams WallParams(FName(TEXT("PWPinned")), false, Enemy);
		WallParams.AddIgnoredActor(Victim);
		FHitResult Wall;
		if (GetWorld()->LineTraceSingleByChannel(Wall, Victim->GetActorLocation(), Victim->GetActorLocation() + Push * Behind, ECC_WorldStatic, WallParams) && !Cast<APawn>(Wall.GetActor()))
		{
			++GTotalGiveGrounds;
			NextGiveGroundTime = Now + 3.0;
			KiteUntil = Now + 0.8;
			MoveAway(320.f);
			return;
		}
		NextGiveGroundTime = Now + 0.3; // (not a trace every frame)
	}

	// Gunners do not like company: step back, then carry on shooting.
	if (Enemy->IsRanged() && Dist2D < KiteDistance && Now >= NextKiteTime)
	{
		KiteUntil = Now + 1.2;
		NextKiteTime = Now + 4.0;
		MoveAway(600.f);
		return;
	}
	if (Now < KiteUntil)
	{
		return;
	}
	const float DistZ = FMath::Abs(ToTarget.Z);
	bool bHasSight = LineOfSightTo(Victim);
	if (bHasSight && Enemy->IsRanged())
	{
		// Seeing the hero's head over a car roof is not a clear shot: the bolt leaves from the chest and hits the car.
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
		FCollisionQueryParams ShotParams(SCENE_QUERY_STAT(ClearShot), false, Enemy);
		ShotParams.AddIgnoredActor(Victim);
		FHitResult Block;
		bHasSight = !GetWorld()->LineTraceSingleByObjectType(Block, Enemy->GetMuzzleLocation(), Victim->GetActorLocation(), Solid, ShotParams);
	}

	// Support comes first: a healer looks after its wounded before shooting.
	if (Enemy->GetSupportPower() && Enemy->GetCooldownRemaining(Enemy->GetSupportPower()) <= 0.f && UPWAbility_GiltMend::FindPatient(Enemy))
	{
		StopMovement();
		if (Enemy->TryActivatePower(Enemy->GetSupportPower()))
		{
			return;
		}
	}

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
		// A gunner close enough to shoot but with a car or a corner in the way has to come round it. Closing only to
		// its comfortable range would leave it standing behind the car for good, in a fight nobody can finish.
		const bool bBlockedShot = Enemy->IsRanged() && !bHasSight && ToTarget.Size() <= Range;
		MoveTowards(Victim->GetActorLocation(), Victim, bBlockedShot ? 150.f : Range * 0.6f);
	}
}

void APWEnemyAIController::TickReturning()
{
	APWEnemyCharacter* Enemy = GetEnemy();
	if (Enemy->IsSummoned())
	{
		// "Home" is wherever the hero is: there is nowhere to walk back to.
		State = EPWAIState::Idle;
		TickIdle();
		return;
	}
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
	EPathFollowingRequestResult::Type Result = GoalActor
		? MoveToActor(GoalActor, AcceptanceRadius)
		: MoveToLocation(Location, AcceptanceRadius);

	// A hero in the air or on a ledge has no spot on the navmesh, so the path fails. Head for the ground
	// beneath them instead: better to gather under the hero than to walk into the nearest wall.
	if (Result == EPathFollowingRequestResult::Failed && GoalActor)
	{
		FNavLocation Below;
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (Nav && Nav->ProjectPointToNavigation(GoalActor->GetActorLocation(), Below, FVector(400.f, 400.f, 6000.f)))
		{
			Result = MoveToLocation(Below.Location, AcceptanceRadius);
		}
	}

	// No navmesh (or unreachable, e.g. a flying hero): steer directly.
	bUseDirectSteering = (Result == EPathFollowingRequestResult::Failed);
}
