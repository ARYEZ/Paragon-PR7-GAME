#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogParagonWorld, Log, All);

/** Team ids used for hostility checks. */
namespace PWTeam
{
	constexpr int32 Heroes = 0;
	constexpr int32 Villains = 1;
}
