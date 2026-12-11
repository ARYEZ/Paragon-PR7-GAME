#include "Game/PWPlayerState.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWGameMode.h"
#include "GAS/PWPlayerPowers.h"
#include "Engine/World.h"

APWPlayerState::APWPlayerState()
{
	Powers = {
		UPWAbility_MindBolt::StaticClass(),
		UPWAbility_PsionicLance::StaticClass(),
		UPWAbility_KineticBurst::StaticClass(),
	};
	PowerPool = {
		UPWAbility_TelekineticSlam::StaticClass(),
		UPWAbility_PsychicMend::StaticClass(),
		UPWAbility_PsychicScream::StaticClass(),
	};
}

int32 APWPlayerState::GetXPForNextLevel() const
{
	// 100, 250, 450, 700, ... (+50 per level each step)
	return 100 * HeroLevel + 25 * HeroLevel * (HeroLevel - 1);
}

void APWPlayerState::AddXP(int32 Amount)
{
	if (Amount <= 0 || IsMaxLevel())
	{
		return;
	}

	XP += Amount;
	while (!IsMaxLevel() && XP >= GetXPForNextLevel())
	{
		XP -= GetXPForNextLevel();
		LevelUp();
	}
	if (IsMaxLevel())
	{
		XP = 0;
	}
}

void APWPlayerState::LevelUp()
{
	++HeroLevel;

	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ApplyLevelStats(true);
	}

	FString Message = FString::Printf(TEXT("Level up! You are now level %d."), HeroLevel);

	// Only offer a pick if there is something left to learn and a free hotbar slot.
	const bool bPoolHasPowers = PowerPool.ContainsByPredicate([this](const TSubclassOf<UPWGameplayAbility>& P) { return !Powers.Contains(P); });
	if (bPoolHasPowers && Powers.Num() + UnspentPicks < 9)
	{
		++UnspentPicks;
		if (PendingChoices.Num() == 0)
		{
			BuildChoices();
		}
		Message += TEXT(" Choose a new power!");
	}

	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(Message, FLinearColor(1.f, 0.85f, 0.2f), 5.f);
	}
}

void APWPlayerState::BuildChoices()
{
	PendingChoices.Reset();
	TArray<TSubclassOf<UPWGameplayAbility>> Available;
	for (const TSubclassOf<UPWGameplayAbility>& Candidate : PowerPool)
	{
		if (Candidate && !Powers.Contains(Candidate))
		{
			Available.Add(Candidate);
		}
	}

	// Shuffle so the offer varies between playthroughs.
	for (int32 i = Available.Num() - 1; i > 0; --i)
	{
		Available.Swap(i, FMath::RandRange(0, i));
	}
	for (int32 i = 0; i < FMath::Min(ChoicesOffered, Available.Num()); ++i)
	{
		PendingChoices.Add(Available[i]);
	}
}

bool APWPlayerState::ChoosePower(int32 Index)
{
	if (!PendingChoices.IsValidIndex(Index))
	{
		return false;
	}

	const TSubclassOf<UPWGameplayAbility> Chosen = PendingChoices[Index];
	Powers.Add(Chosen);
	PendingChoices.Reset();
	UnspentPicks = FMath::Max(0, UnspentPicks - 1);

	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->SyncPowersFromPlayerState();
	}

	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		const UPWGameplayAbility* CDO = Chosen->GetDefaultObject<UPWGameplayAbility>();
		GM->ShowMessage(FString::Printf(TEXT("Learned %s (slot %d)."), *CDO->PowerName.ToString(), Powers.Num()), FLinearColor(0.5f, 1.f, 0.5f), 4.f);
	}

	if (UnspentPicks > 0)
	{
		BuildChoices();
		if (PendingChoices.Num() == 0)
		{
			UnspentPicks = 0;
		}
	}
	return true;
}
