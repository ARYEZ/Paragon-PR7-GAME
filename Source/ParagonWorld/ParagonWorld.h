#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogParagonWorld, Log, All);

/** Team ids used for hostility checks. */
namespace PWTeam
{
	constexpr int32 Heroes = 0;
	constexpr int32 Villains = 1;
}

/**
 * True when random world behaviour (wandering, fleeing dice, random gangs, street events) should run.
 * The scripted self-test switches it off so its checks are repeatable; add -PWLiveBehaviours to
 * the self-test command line to soak-test with everything on.
 */
bool PWRandomBehavioursEnabled();
