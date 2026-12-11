#include "Game/PWPlayerState.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWGameMode.h"
#include "GAS/PWPlayerPowers.h"
#include "GAS/PWCombatLibrary.h"
#include "Actors/PWPowerVisual.h"
#include "Engine/World.h"
#include "Game/PWSaveGame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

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
		UPWAbility_MindStorm::StaticClass(),
		UPWAbility_PsiBarrier::StaticClass(),
		UPWAbility_MindLock::StaticClass(),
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

	// Half of what you earn works off any debt first.
	if (XPDebt > 0)
	{
		const int32 Pay = FMath::Min(XPDebt, Amount / 2);
		XPDebt -= Pay;
		Amount -= Pay;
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
	SaveProgress();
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
	SaveProgress();
	return true;
}

// ---------------------------------------------------------------------------
// Saved progress
// ---------------------------------------------------------------------------

namespace
{
	// -PWSelfTestSave lets the automated playthrough exercise saving in its own throwaway slot.
	const bool bPWTestSlot = FParse::Param(FCommandLine::Get(), TEXT("PWSelfTestSave"));
	const TCHAR* const PWSaveSlot = bPWTestSlot ? TEXT("ParagonHeroSelfTest") : TEXT("ParagonHero");
}

bool APWPlayerState::IsSavingEnabled()
{
	// The automated playthrough must always start from a fresh level 1 hero and must not
	// overwrite the player's real progress.
	static const bool bSelfTest = FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest"));
	return !bSelfTest || bPWTestSlot;
}

void APWPlayerState::SaveProgress() const
{
	if (!IsSavingEnabled())
	{
		return;
	}
	UPWSaveGame* Save = NewObject<UPWSaveGame>();
	Save->HeroLevel = HeroLevel;
	Save->XP = XP;
	Save->UnspentPicks = UnspentPicks;
	Save->XPDebt = XPDebt;
	Save->MissionsCompleted = MissionsCompleted;
	for (const EPWInspiration Type : Inspirations)
	{
		Save->Inspirations.Add(static_cast<uint8>(Type));
	}
	for (const TSubclassOf<UPWGameplayAbility>& Power : Powers)
	{
		if (Power)
		{
			Save->Powers.Add(FSoftClassPath(Power.Get()));
		}
	}
	UGameplayStatics::SaveGameToSlot(Save, PWSaveSlot, 0);
}

bool APWPlayerState::LoadProgress()
{
	if (!IsSavingEnabled() || !UGameplayStatics::DoesSaveGameExist(PWSaveSlot, 0))
	{
		return false;
	}
	const UPWSaveGame* Save = Cast<UPWSaveGame>(UGameplayStatics::LoadGameFromSlot(PWSaveSlot, 0));
	if (!Save)
	{
		return false;
	}

	TArray<TSubclassOf<UPWGameplayAbility>> Loaded;
	for (const FSoftClassPath& Path : Save->Powers)
	{
		UClass* Class = Path.TryLoadClass<UPWGameplayAbility>();
		if (Class && !Loaded.Contains(Class))
		{
			Loaded.Add(Class);
		}
	}
	if (Loaded.Num() < 3)
	{
		return false; // damaged or outdated save: keep the defaults
	}

	HeroLevel = FMath::Clamp(Save->HeroLevel, 1, MaxLevel);
	XP = FMath::Max(0, Save->XP);
	Powers = Loaded;
	UnspentPicks = FMath::Max(0, Save->UnspentPicks);
	XPDebt = FMath::Max(0, Save->XPDebt);
	MissionsCompleted = FMath::Max(0, Save->MissionsCompleted);
	Inspirations.Reset();
	for (const uint8 Raw : Save->Inspirations)
	{
		if (Raw <= static_cast<uint8>(EPWInspiration::Surge) && Inspirations.Num() < MaxInspirations)
		{
			Inspirations.Add(static_cast<EPWInspiration>(Raw));
		}
	}
	PendingChoices.Reset();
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

void APWPlayerState::EraseSavedProgress()
{
	UGameplayStatics::DeleteGameInSlot(PWSaveSlot, 0);
}

void APWPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// Loaded this early so the hero pawn sees the right level and powers when it is possessed.
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		bLoadedFromSave = LoadProgress();
	}
}

void APWPlayerState::BeginPlay()
{
	Super::BeginPlay();
	if (bLoadedFromSave)
	{
		if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
		{
			Hero->ApplyLevelStats(true);
			Hero->SyncPowersFromPlayerState();
		}
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("Welcome back. Level %d hero loaded. (F10 twice starts a new hero.)"), HeroLevel), FLinearColor(0.6f, 0.9f, 1.f), 6.f);
		}
	}
}

// ---------------------------------------------------------------------------
// Debt, missions, inspirations
// ---------------------------------------------------------------------------

void APWPlayerState::AddDefeatDebt()
{
	// New heroes are spared, as tradition demands.
	if (HeroLevel < 3 || IsMaxLevel())
	{
		return;
	}
	const int32 LevelXP = GetXPForNextLevel();
	XPDebt = FMath::Min(XPDebt + LevelXP / 10, LevelXP / 2);
	SaveProgress();
}

void APWPlayerState::RecordMissionComplete()
{
	++MissionsCompleted;
	SaveProgress();
}

FString APWPlayerState::GetInspirationName(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return TEXT("Second Wind");
	case EPWInspiration::ClearMind:  return TEXT("Clear Mind");
	default:                         return TEXT("Surge");
	}
}

FString APWPlayerState::GetInspirationEffect(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return TEXT("restores a third of your health");
	case EPWInspiration::ClearMind:  return TEXT("restores a third of your endurance");
	default:                         return TEXT("+25% damage for 30 seconds");
	}
}

FLinearColor APWPlayerState::GetInspirationColor(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return FLinearColor(0.3f, 0.9f, 0.35f);
	case EPWInspiration::ClearMind:  return FLinearColor(0.35f, 0.6f, 1.f);
	default:                         return FLinearColor(1.f, 0.35f, 0.25f);
	}
}

bool APWPlayerState::AddInspiration(EPWInspiration Type)
{
	if (Inspirations.Num() >= MaxInspirations)
	{
		return false;
	}
	Inspirations.Add(Type);
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		static const TCHAR* const Keys[] = { TEXT("Z"), TEXT("X"), TEXT("V"), TEXT("B") };
		GM->ShowMessage(FString::Printf(TEXT("Inspiration gained: %s (press %s) - %s."), *GetInspirationName(Type), Keys[Inspirations.Num() - 1], *GetInspirationEffect(Type)),
			GetInspirationColor(Type), 4.f);
	}
	SaveProgress();
	return true;
}

bool APWPlayerState::UseInspiration(int32 Slot)
{
	APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>();
	if (!Inspirations.IsValidIndex(Slot) || !Hero || Hero->IsDead())
	{
		return false;
	}
	const EPWInspiration Type = Inspirations[Slot];
	Inspirations.RemoveAt(Slot);

	switch (Type)
	{
	case EPWInspiration::SecondWind:
		UPWCombatLibrary::ApplyHealing(Hero, Hero, Hero->GetMaxHealth() / 3.f);
		break;
	case EPWInspiration::ClearMind:
		Hero->AddEndurance(Hero->GetMaxEndurance() / 3.f);
		break;
	case EPWInspiration::Surge:
		Hero->AddDamageBoost(0.25f, 30.f);
		break;
	}
	APWPowerVisual::SpawnPulse(Hero, Hero->GetActorLocation(), 120.f, GetInspirationColor(Type), 0.4f);
	SaveProgress();
	return true;
}
