#include "ParagonWorld.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogParagonWorld);

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, ParagonWorld, "ParagonWorld");

bool PWRandomBehavioursEnabled()
{
	static const bool bEnabled = !FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")) || FParse::Param(FCommandLine::Get(), TEXT("PWLiveBehaviours"));
	return bEnabled;
}
