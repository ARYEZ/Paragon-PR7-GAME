#include "Game/PWPlayerState.h"
#include "Core/PWSound.h"
#include "Core/PWAssetSettings.h"
#include "UI/PWHUD.h"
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
		UPWAbility_DrainPsyche::StaticClass(),
		UPWAbility_DreadWave::StaticClass(),
		UPWAbility_Focus::StaticClass(),
		UPWAbility_PsionicEcho::StaticClass(),
		UPWAbility_MindfireAura::StaticClass(),
		UPWAbility_Turncoat::StaticClass(),
		UPWAbility_Hush::StaticClass(),
		UPWAbility_SummonFamiliar::StaticClass(),
		UPWAbility_MindVeil::StaticClass(),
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

	// Patrol XP: half as much again, for as long as the pool lasts.
	if (PatrolXP > 0)
	{
		const int32 Bonus = FMath::Min(PatrolXP, Amount / 2);
		PatrolXP -= Bonus;
		Amount += Bonus;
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
	CheckBadges();
	SaveProgress();
}

void APWPlayerState::LevelUp()
{
	++HeroLevel;

	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ApplyLevelStats(true);
		APWPowerVisual::SpawnEffect(Hero, TEXT("LevelUp"), Hero->GetActorLocation() - FVector(0.f, 0.f, Hero->GetSimpleCollisionHalfHeight()));
		Hero->PlayGesture(TEXT("LevelUp")); // (only when standing with nothing else to do)
	}

	FString Message = FString::Printf(TEXT("Level up! You are now level %d."), HeroLevel);

	// Only offer a pick if there is something left to learn and a free slot on the power trays.
	const bool bPoolHasPowers = PowerPool.ContainsByPredicate([this](const TSubclassOf<UPWGameplayAbility>& P) { return !Powers.Contains(P); });
	if ((bPoolHasPowers || GetNextSetPick()) && Powers.Num() + UnspentPicks < MaxPowers)
	{
		++UnspentPicks;
		if (PendingChoices.Num() == 0)
		{
			BuildChoices();
		}
		Message += TEXT(" Choose a new power!");
	}
	else
	{
		// Nothing left to learn: later levels make the powers you have better instead.
		++FreeEnhancements;
		Message += TEXT(" You earned a free enhancement (N).");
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
	// A set with more powers of its own always has the next of them on offer, first in the list.
	if (const TSubclassOf<UPWGameplayAbility> Next = GetNextSetPick())
	{
		PendingChoices.Add(Next);
	}
	for (int32 i = 0; i < Available.Num() && PendingChoices.Num() < ChoicesOffered; ++i)
	{
		PendingChoices.Add(Available[i]);
	}
}

bool APWPlayerState::LearnPower(TSubclassOf<UPWGameplayAbility> Power)
{
	if (!Power || Powers.Contains(Power) || Powers.Num() >= MaxPowers)
	{
		return false;
	}
	Powers.Add(Power);
	PendingChoices.Remove(Power);
	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->SyncPowersFromPlayerState();
	}
	SaveProgress();
	return true;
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

namespace
{
	struct FPWArchetype
	{
		const TCHAR* Name;
		const TCHAR* Summary;
		float Damage, Health, Resistance, Endurance, Recharge, Crit, Control, Reflect;
	};
	const FPWArchetype PWArchetypes[APWPlayerState::NumArchetypes] = {
		{ TEXT("Adept"),   TEXT("balanced: no bonuses, no drawbacks"),                                                1.00f, 1.00f, 0.00f, 1.00f, 1.00f, 0.00f, 1.00f, 0.00f },
		{ TEXT("Striker"), TEXT("+15% damage, 10% of hits are critical (half as much again), -15% health"),           1.15f, 0.85f, 0.00f, 1.00f, 1.00f, 0.10f, 1.00f, 0.00f },
		{ TEXT("Bulwark"), TEXT("+30% health, 15% less damage taken, melee attackers take 20% back, hits taunt, -15% damage"),    0.85f, 1.30f, 0.15f, 1.00f, 1.00f, 0.00f, 1.00f, 0.20f },
		{ TEXT("Warden"),  TEXT("powers cost 20% less, recharge 15% faster, holds last 25% longer, -10% damage"),     0.90f, 1.00f, 0.00f, 0.80f, 0.85f, 0.00f, 1.25f, 0.00f },
	};
	const FPWArchetype& PWArchetype(int32 Type) { return PWArchetypes[FMath::Clamp(Type, 0, APWPlayerState::NumArchetypes - 1)]; }
}

FString APWPlayerState::GetArchetypeName(int32 Type) { return PWArchetype(Type).Name; }
FString APWPlayerState::GetArchetypeSummary(int32 Type) { return PWArchetype(Type).Summary; }
float APWPlayerState::GetArchetypeDamageScale(int32 Type) { return PWArchetype(Type).Damage; }
float APWPlayerState::GetArchetypeHealthScale(int32 Type) { return PWArchetype(Type).Health; }
float APWPlayerState::GetArchetypeResistance(int32 Type) { return PWArchetype(Type).Resistance; }
float APWPlayerState::GetArchetypeEnduranceScale(int32 Type) { return PWArchetype(Type).Endurance; }
float APWPlayerState::GetArchetypeRechargeScale(int32 Type) { return PWArchetype(Type).Recharge; }
float APWPlayerState::GetArchetypeCritChance(int32 Type) { return PWArchetype(Type).Crit; }
float APWPlayerState::GetArchetypeControlScale(int32 Type) { return PWArchetype(Type).Control; }
float APWPlayerState::GetArchetypeReflect(int32 Type) { return PWArchetype(Type).Reflect; }

int32 APWPlayerState::GetArchetypeChangeCost() const
{
	// Pressing Play in the editor is how the game is tried out: nobody should have to earn influence to look at a power set.
	const UWorld* World = GetWorld();
	if (World && World->WorldType == EWorldType::PIE) { return 0; }
	return HeroLevel <= 1 ? 0 : GetRespecCost();
}

bool APWPlayerState::SetArchetype(int32 NewArchetype)
{
	NewArchetype = FMath::Clamp(NewArchetype, 0, NumArchetypes - 1);
	if (NewArchetype == Archetype)
	{
		return false;
	}
	APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
	const int32 Cost = GetArchetypeChangeCost();
	if (Influence < Cost)
	{
		if (GM)
		{
			GM->ShowMessage(FString::Printf(TEXT("Changing archetype costs %d influence (you have %d)."), Cost, Influence), FLinearColor(1.f, 0.6f, 0.4f), 4.f);
		}
		return false;
	}
	Influence -= Cost;
	Archetype = NewArchetype;
	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ApplyLevelStats(false);
	}
	if (GM)
	{
		GM->ShowMessage(FString::Printf(TEXT("Archetype: %s (%s)."), *GetArchetypeName(Archetype), *GetArchetypeSummary(Archetype)), FLinearColor(1.f, 0.85f, 0.2f), 5.f);
	}
	SaveProgress();
	return true;
}

TArray<TSubclassOf<UPWGameplayAbility>> APWPlayerState::GetStarterPowers(int32 Set)
{
	if (Set == 1)
	{
		return { UPWAbility_EmberDart::StaticClass(), UPWAbility_SearingLance::StaticClass(), UPWAbility_Flashfire::StaticClass() };
	}
	if (Set == 2)
	{
		return { UPWAbility_ArcBolt::StaticClass(), UPWAbility_ArcCannon::StaticClass(), UPWAbility_Starburst::StaticClass() };
	}
	return { UPWAbility_MindBolt::StaticClass(), UPWAbility_PsionicLance::StaticClass(), UPWAbility_KineticBurst::StaticClass() };
}

TArray<TSubclassOf<UPWGameplayAbility>> APWPlayerState::GetSetPicks(int32 Set)
{
	if (Set == 2)
	{
		return { UPWAbility_ArcWave::StaticClass(), UPWAbility_Longshot::StaticClass(), UPWAbility_Daybreak::StaticClass() };
	}
	return {};
}

int32 APWPlayerState::GetNumSetPicks() const
{
	int32 Known = 0;
	for (const TSubclassOf<UPWGameplayAbility>& Pick : GetSetPicks(GetPowerSet())) { Known += Powers.Contains(Pick) ? 1 : 0; }
	return Known;
}

TSubclassOf<UPWGameplayAbility> APWPlayerState::GetNextSetPick() const
{
	const TArray<TSubclassOf<UPWGameplayAbility>> Picks = GetSetPicks(GetPowerSet());
	for (int32 i = 0; i < Picks.Num(); ++i)
	{
		if (!Powers.Contains(Picks[i])) { return (i == Picks.Num() - 1 && HeroLevel < 8) ? nullptr : Picks[i]; }
	}
	return nullptr;
}

int32 APWPlayerState::GetPowerSet() const
{
	for (int32 Set = 1; Set < NumPowerSets; ++Set)
	{
		if (Powers.Num() > 0 && Powers[0] == GetStarterPowers(Set)[0]) { return Set; }
	}
	return 0;
}

FString APWPlayerState::GetPowerSetName(int32 Set)
{
	return Set == 2 ? TEXT("Arclight") : Set == 1 ? TEXT("Cinder") : TEXT("Psionics");
}

FString APWPlayerState::GetPowerSetSummary(int32 Set)
{
	return Set == 2 ? TEXT("Arc Bolt, Arc Cannon, Starburst: blasts that send villains flying, and three more to learn") : Set == 1 ? TEXT("Ember Dart, Searing Lance, Flashfire: less damage at first, villains keep burning") : TEXT("Mind Bolt, Psionic Lance, Kinetic Burst: damage up front and a knockback");
}

bool APWPlayerState::SetPowerSet(int32 NewSet)
{
	NewSet = FMath::Clamp(NewSet, 0, NumPowerSets - 1);
	if (NewSet == GetPowerSet() || Powers.Num() < NumStarterPowers)
	{
		return false;
	}
	APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
	const int32 Cost = GetArchetypeChangeCost();
	if (Influence < Cost)
	{
		if (GM)
		{
			GM->ShowMessage(FString::Printf(TEXT("Changing power set costs %d influence (you have %d)."), Cost, Influence), FLinearColor(1.f, 0.6f, 0.4f), 4.f);
		}
		return false;
	}
	Influence -= Cost;

	// The three starting powers are swapped one for one; enhancements in the old ones come back as free ones.
	const TArray<TSubclassOf<UPWGameplayAbility>> NewPowers = GetStarterPowers(NewSet);
	const TArray<TSubclassOf<UPWGameplayAbility>> OldPicks = GetSetPicks(GetPowerSet());
	TArray<TSubclassOf<UPWGameplayAbility>> Removed;
	int32 Refunded = 0;
	for (int32 i = 0; i < NumStarterPowers; ++i)
	{
		if (Powers[i])
		{
			Removed.Add(Powers[i]);
			if (const TArray<EPWEnhancement>* Slots = Enhancements.Find(Powers[i]->GetFName()))
			{
				Refunded += Slots->Num();
			}
			Enhancements.Remove(Powers[i]->GetFName());
		}
		Powers[i] = NewPowers[i];
	}
	// Level-up powers that belong to the old set go with it, and can be picked again.
	int32 HandedBack = 0;
	for (int32 i = Powers.Num() - 1; i >= NumStarterPowers; --i)
	{
		if (!OldPicks.Contains(Powers[i])) { continue; }
		Removed.Add(Powers[i]);
		Refunded += GetEnhancements(Powers[i]).Num();
		Enhancements.Remove(Powers[i]->GetFName());
		Powers.RemoveAt(i);
		++HandedBack;
	}
	UnspentPicks += HandedBack;
	if (UnspentPicks > 0)
	{
		BuildChoices(); // what is on offer depends on the set
	}
	FreeEnhancements += Refunded;
	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ForgetPowers(Removed);
		for (const TSubclassOf<UPWGameplayAbility>& Power : NewPowers)
		{
			Hero->GrantAbility(Power);
		}
	}
	if (GM)
	{
		GM->ShowMessage(Refunded > 0
			? FString::Printf(TEXT("Power set: %s. %d free enhancements to re-slot (N)."), *GetPowerSetName(NewSet), Refunded)
			: FString::Printf(TEXT("Power set: %s."), *GetPowerSetName(NewSet)), FLinearColor(1.f, 0.85f, 0.2f), 5.f);
	}
	SaveProgress();
	return true;
}

FString APWPlayerState::GetTipText(int32 Tip)
{
	static const TCHAR* const Tips[NumTips] = {
		TEXT("Welcome to the city. W A S D moves, the mouse looks, Space jumps. Your contact is the green square on the radar: walk up and press E."),
		TEXT("Tab selects the nearest villain, or left-click one. Keys 1, 2 and 3 use your powers on it. Powers spend endurance, the blue bar."),
		TEXT("Hurt? Get clear of the fight and press R to rest, or use an inspiration from your tray with Z, X, V or B."),
		TEXT("You earned a new power. Press F1 or F2 to choose: the panel on the left says what each one does."),
		TEXT("A villain dropped an inspiration. Z, X, V and B use the ones in your tray, bottom left."),
		TEXT("You have influence to spend. N opens enhancements: make a power hit harder, recharge faster, cost less or miss less."),
		TEXT("Being defeated costs you: XP debt. Half the XP you earn pays it off until it is gone."),
		TEXT("F toggles your travel power and T switches between flight, super jump and super speed. M opens the city map, H lists every key."),
		TEXT("What kind of hero are you? P opens your hero screen, and I there changes your archetype: Striker, Bulwark or Warden. It is free at level 1."),
	};
	return Tips[FMath::Clamp(Tip, 0, NumTips - 1)];
}

bool APWPlayerState::Respec()
{
	APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
	auto Tell = [GM](const FString& Text, const FLinearColor& Color) { if (GM) { GM->ShowMessage(Text, Color, 5.f); } };
	const int32 Picked = GetPickedPowerCount();
	if (Picked == 0)
	{
		Tell(TEXT("You have no power picks to take back yet."), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	const int32 Cost = GetRespecCost();
	if (Influence < Cost)
	{
		Tell(FString::Printf(TEXT("A respec costs %d influence (you have %d)."), Cost, Influence), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	Influence -= Cost;

	TArray<TSubclassOf<UPWGameplayAbility>> Removed;
	for (int32 i = NumStarterPowers; i < Powers.Num(); ++i)
	{
		Removed.Add(Powers[i]);
	}
	Powers.SetNum(NumStarterPowers);

	// Enhancements in the forgotten powers are not lost: they come back as free ones.
	int32 Refunded = 0;
	for (const TSubclassOf<UPWGameplayAbility>& Power : Removed)
	{
		if (Power)
		{
			if (const TArray<EPWEnhancement>* Slots = Enhancements.Find(Power->GetFName()))
			{
				Refunded += Slots->Num();
			}
			Enhancements.Remove(Power->GetFName());
		}
	}
	FreeEnhancements += Refunded;

	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ForgetPowers(Removed);
	}

	UnspentPicks += Picked;
	BuildChoices();
	Tell(Refunded > 0
		? FString::Printf(TEXT("Respec: %d power picks to make again (F1/F2), and %d free enhancements to re-slot (N)."), Picked, Refunded)
		: FString::Printf(TEXT("Respec: %d power picks to make again (F1/F2)."), Picked), FLinearColor(1.f, 0.85f, 0.2f));
	SaveProgress();
	return true;
}

// ---------------------------------------------------------------------------
// Saved progress
// ---------------------------------------------------------------------------

bool APWPlayerState::IsPsychicPreview()
{
#if UE_BUILD_SHIPPING
	return false;
#else
	static const bool bPreview = FParse::Param(FCommandLine::Get(), TEXT("PWPsychicPreview"));
	return bPreview;
#endif
}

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
	return !IsPsychicPreview() && (!bSelfTest || bPWTestSlot);
}

int32 APWPlayerState::PatrolXPForHoursAway(double Hours, int32 XPForLevel)
{
	return FMath::Clamp(FMath::RoundToInt32(FMath::Max(0.0, Hours) * 0.05 * XPForLevel), 0, FMath::Max(0, XPForLevel));
}

FString APWPlayerState::GetTitleName(int32 Index)
{
	static const TCHAR* const Names[NumTitles] = {
		TEXT(""), TEXT("the Vigilant"), TEXT("the Unbreakable"), TEXT("the Renowned"), TEXT("Champion of the City"),
		TEXT("the Protector"), TEXT("Bane of the Hollow"), TEXT("the Wanderer") };
	return Index >= 0 && Index < NumTitles ? Names[Index] : FString();
}

FString APWPlayerState::GetTitleRequirement(int32 Index)
{
	static const TCHAR* const Text[NumTitles] = {
		TEXT("always available"), TEXT("reach level 5"), TEXT("reach level 10"), TEXT("reach level 15"), TEXT("reach level 20"),
		TEXT("earn the Rescuer badge"), TEXT("earn the Exterminator badge"), TEXT("earn the Urban Explorer badge") };
	return Index >= 0 && Index < NumTitles ? Text[Index] : FString();
}

bool APWPlayerState::HasTitle(int32 Index) const
{
	switch (Index)
	{
	case 0: return true;
	case 1: return HeroLevel >= 5;
	case 2: return HeroLevel >= 10;
	case 3: return HeroLevel >= 15;
	case 4: return HeroLevel >= 20;
	case 5: return HasBadge(12);
	case 6: return HasBadge(14);
	case 7: return HasBadge(11);
	default: return false;
	}
}

FString APWPlayerState::GetTitledName(const FString& HeroName) const
{
	return (Title > 0 && HasTitle(Title)) ? FString::Printf(TEXT("%s %s"), *HeroName, *GetTitleName(Title)) : HeroName;
}

void APWPlayerState::CycleTitle()
{
	for (int32 Step = 1; Step <= NumTitles; ++Step)
	{
		const int32 Next = (Title + Step) % NumTitles;
		if (HasTitle(Next))
		{
			Title = Next;
			break;
		}
	}
	if (APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr)
	{
		GM->ShowMessage(Title == 0 ? FString(TEXT("Title: none.")) : FString::Printf(TEXT("Title: %s."), *GetTitleName(Title)), FLinearColor(1.f, 0.85f, 0.2f), 3.f);
	}
	SaveProgress();
}

void APWPlayerState::AddJournalEntry(const FString& Line)
{
	if (Line.IsEmpty())
	{
		return;
	}
	Journal.Add(FString::Printf(TEXT("Level %d:  %s"), HeroLevel, *Line));
	if (Journal.Num() > MaxJournal)
	{
		Journal.RemoveAt(0, Journal.Num() - MaxJournal);
	}
	SaveProgress();
}

void APWPlayerState::AddPatrolXP(int32 Amount)
{
	if (Amount > 0 && !IsMaxLevel())
	{
		PatrolXP = FMath::Min(PatrolXP + Amount, GetXPForNextLevel());
		SaveProgress();
	}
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
	Save->PatrolXP = PatrolXP;
	Save->Journal = Journal;
	Save->StoryArcParts = StoryArcParts;
	Save->RiftArcParts = RiftArcParts;
	Save->LastPlayedUnix = FDateTime::UtcNow().ToUnixTimestamp();
	Save->Influence = Influence;
	Save->TravelChoice = TravelChoice;
	Save->Costume = Costume;
	Save->Notoriety = Notoriety;
	Save->Title = Title;
	Save->Archetype = Archetype;
	Save->TipsSeen = TipsSeen;
	Save->FreeEnhancements = FreeEnhancements;
	Save->Defeats = Defeats;
	Save->BossDefeats = BossDefeats;
	Save->Badges = Badges;
	Save->Places = Places;
	Save->TempPower = static_cast<uint8>(TempPower);
	Save->TempCharges = TempCharges;
	Save->MonsterDefeats = MonsterDefeats;
	Save->BombMissions = BombMissions;
	Save->VillainsTurned = VillainsTurned;
	Save->Rescues = Rescues;
	Save->RobberiesFoiled = RobberiesFoiled;
	Save->HollowDefeats = HollowDefeats;
	Save->FamiliarDefeats = FamiliarDefeats;
	Save->MissionsCompleted = MissionsCompleted;
	for (const EPWInspiration Type : Inspirations)
	{
		Save->Inspirations.Add(static_cast<uint8>(Type));
	}
	for (const TPair<FName, TArray<EPWEnhancement>>& Pair : Enhancements)
	{
		FString Digits;
		for (const EPWEnhancement Type : Pair.Value)
		{
			Digits.AppendInt(static_cast<int32>(Type));
		}
		Save->EnhancedPowers.Add(Pair.Key.ToString());
		Save->EnhancementSlots.Add(Digits);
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
	Influence = FMath::Max(0, Save->Influence);
	TravelChoice = FMath::Clamp(Save->TravelChoice, 0, 3);
	Costume = FMath::Max(Save->Costume, 0);
	Notoriety = FMath::Clamp(Save->Notoriety, 0, NumNotorietyLevels - 1);
	Title = FMath::Clamp(Save->Title, 0, NumTitles - 1);
	Archetype = FMath::Clamp(Save->Archetype, 0, NumArchetypes - 1);
	TipsSeen = Save->TipsSeen;
	FreeEnhancements = FMath::Max(0, Save->FreeEnhancements);
	Defeats = FMath::Max(0, Save->Defeats);
	BossDefeats = FMath::Max(0, Save->BossDefeats);
	Badges = Save->Badges;
	Places = Save->Places;
	TempPower = Save->TempPower <= static_cast<uint8>(EPWTempPower::BlastCharge) ? static_cast<EPWTempPower>(Save->TempPower) : EPWTempPower::None;
	TempCharges = TempPower == EPWTempPower::None ? 0 : FMath::Clamp(Save->TempCharges, 0, MaxTempCharges);
	MonsterDefeats = FMath::Max(0, Save->MonsterDefeats);
	BombMissions = FMath::Max(0, Save->BombMissions);
	VillainsTurned = FMath::Max(0, Save->VillainsTurned);
	Rescues = FMath::Max(0, Save->Rescues);
	RobberiesFoiled = FMath::Max(0, Save->RobberiesFoiled);
	PatrolXP = FMath::Max(0, Save->PatrolXP);
	Journal = Save->Journal;
	StoryArcParts = FMath::Max(0, Save->StoryArcParts);
	RiftArcParts = FMath::Max(0, Save->RiftArcParts);
	if (Journal.Num() > MaxJournal)
	{
		Journal.RemoveAt(0, Journal.Num() - MaxJournal);
	}
	if (Save->LastPlayedUnix > 0)
	{
		// Time away from the city is not wasted: it comes back as Patrol XP.
		HoursAwayOnLoad = (FDateTime::UtcNow().ToUnixTimestamp() - Save->LastPlayedUnix) / 3600.0;
		PatrolGainedOnLoad = HoursAwayOnLoad >= 0.5 ? PatrolXPForHoursAway(HoursAwayOnLoad, 100 * Save->HeroLevel + 25 * Save->HeroLevel * (Save->HeroLevel - 1)) : 0;
	}
	HollowDefeats = FMath::Max(0, Save->HollowDefeats);
	FamiliarDefeats = FMath::Max(0, Save->FamiliarDefeats);
	MissionsCompleted = FMath::Max(0, Save->MissionsCompleted);
	Enhancements.Reset();
	for (int32 i = 0; i < Save->EnhancedPowers.Num() && i < Save->EnhancementSlots.Num(); ++i)
	{
		TArray<EPWEnhancement>& Slots = Enhancements.FindOrAdd(FName(*Save->EnhancedPowers[i]));
		for (const TCHAR Ch : Save->EnhancementSlots[i])
		{
			const int32 Raw = Ch - TEXT('0');
			if (Raw >= 0 && Raw <= static_cast<int32>(EPWEnhancement::Accuracy) && Slots.Num() < MaxEnhancementSlots)
			{
				Slots.Add(static_cast<EPWEnhancement>(Raw));
			}
		}
	}
	Inspirations.Reset();
	for (const uint8 Raw : Save->Inspirations)
	{
		if (Raw <= static_cast<uint8>(EPWInspiration::IronHide) && Inspirations.Num() < MaxInspirations)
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
	if (IsPsychicPreview()) { return; }
	UGameplayStatics::DeleteGameInSlot(PWSaveSlot, 0);
}

bool APWPlayerState::ConsumeCreationOffer()
{
	// (Not in the automated playthrough, which has saving switched off.)
	if (bCreationOffered || bLoadedFromSave || HeroLevel > 1 || !IsSavingEnabled())
	{
		return false;
	}
	bCreationOffered = true;
	return true;
}

bool APWPlayerState::IsAjaxPreview()
{
	return IsPsychicPreview() && FParse::Param(FCommandLine::Get(), TEXT("PWAjax")) && !UPWAssetSettings::Get()->PreviewHero.IsNull();
}

int32 APWPlayerState::GetNumCostumes()
{
	return 1 + UPWAssetSettings::Get()->Costumes.Num() + (IsAjaxPreview() ? 1 : 0);
}

FString APWPlayerState::GetCostumeName(int32 Index)
{
	if (IsAjaxPreview() && Index == GetNumCostumes() - 1)
	{
		return TEXT("Ajax");
	}
	const TArray<FPWCostume>& Extra = UPWAssetSettings::Get()->Costumes;
	if (Extra.IsValidIndex(Index - 1))
	{
		return Extra[Index - 1].Name.IsEmpty() ? FString::Printf(TEXT("Costume %d"), Index + 1) : Extra[Index - 1].Name;
	}
	return TEXT("Standard");
}

void APWPlayerState::SetCostume(int32 Index)
{
	Costume = FMath::Clamp(Index, 0, GetNumCostumes() - 1);
	if (APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>())
	{
		Hero->ApplyCostume();
	}
	SaveProgress();
}

void APWPlayerState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	// Loaded this early so the hero pawn sees the right level and powers when it is possessed.
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		if (IsPsychicPreview())
		{
			if (IsAjaxPreview())
			{
				Costume = GetNumCostumes() - 1;
			}
			// Leave the original psychic trays intact unless the separate Arclight preview is requested.
			const bool bArcPreview = IsAjaxPreview() && FParse::Param(FCommandLine::Get(), TEXT("PWArcPreview"));
			Powers = GetStarterPowers(bArcPreview ? 2 : 0);
			if (bArcPreview)
			{
				HeroLevel = 2; // Captain Dask offers interior missions from level two.
				Powers.Append(GetSetPicks(2));
			}
			for (const TSubclassOf<UPWGameplayAbility>& Power : PowerPool)
			{
				if (Power && Powers.Num() < MaxPowers) { Powers.AddUnique(Power); }
			}
			return;
		}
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
			if (PatrolGainedOnLoad > 0 && !IsMaxLevel())
			{
				const int32 Before = PatrolXP;
				PatrolXP = FMath::Min(PatrolXP + PatrolGainedOnLoad, GetXPForNextLevel());
				GM->ShowMessage(FString::Printf(TEXT("You were away %.0f hours: +%d Patrol XP. XP you earn is worth half as much again until it runs out."),
					HoursAwayOnLoad, PatrolXP - Before), FLinearColor(0.5f, 0.8f, 1.f), 9.f);
				SaveProgress();
			}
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

void APWPlayerState::AddInfluence(int32 Amount)
{
	Influence = FMath::Max(0, Influence + Amount);
}

void APWPlayerState::RecordDefeat(bool bBoss, bool bMonster)
{
	++Defeats;
	if (bBoss)
	{
		++BossDefeats;
	}
	if (bMonster)
	{
		++MonsterDefeats;
	}
	CheckBadges();
}

void APWPlayerState::RecordBombMission()
{
	++BombMissions;
	CheckBadges();
}

void APWPlayerState::RecordVillainTurned()
{
	++VillainsTurned;
	CheckBadges();
}

void APWPlayerState::RecordRescue()
{
	++Rescues;
	CheckBadges();
}

void APWPlayerState::RecordRobberyFoiled()
{
	++RobberiesFoiled;
	CheckBadges();
}

void APWPlayerState::RecordHollowDefeat()
{
	++HollowDefeats;
	CheckBadges();
}

void APWPlayerState::RecordFamiliarDefeat()
{
	++FamiliarDefeats;
	CheckBadges();
}

FString APWPlayerState::GetTempPowerName(EPWTempPower Type)
{
	switch (Type)
	{
	case EPWTempPower::ShieldCore:  return TEXT("Shield Core");
	case EPWTempPower::BlastCharge: return TEXT("Blast Charge");
	default:                        return FString();
	}
}

FString APWPlayerState::GetTempPowerDescription(EPWTempPower Type)
{
	switch (Type)
	{
	case EPWTempPower::ShieldCore:  return TEXT("heals a quarter of your health and blocks 60% of damage for 15 seconds");
	case EPWTempPower::BlastCharge: return TEXT("a heavy blast at your target (or around you) that knocks villains flying");
	default:                        return FString();
	}
}

FLinearColor APWPlayerState::GetTempPowerColor(EPWTempPower Type)
{
	return Type == EPWTempPower::BlastCharge ? FLinearColor(1.f, 0.5f, 0.15f) : FLinearColor(0.35f, 0.8f, 1.f);
}

void APWPlayerState::GrantTempPower(EPWTempPower Type, int32 Charges)
{
	if (Type == EPWTempPower::None || Charges <= 0)
	{
		return;
	}
	TempCharges = FMath::Min((GetTempPower() == Type ? TempCharges : 0) + Charges, MaxTempCharges);
	TempPower = Type;
	if (APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr)
	{
		GM->ShowMessage(FString::Printf(TEXT("Temporary power: %s x%d  -  press Q: %s."), *GetTempPowerName(Type), TempCharges, *GetTempPowerDescription(Type)), GetTempPowerColor(Type), 8.f);
	}
	SaveProgress();
}

bool APWPlayerState::UseTempPower()
{
	APWPlayerCharacter* Hero = GetPawn<APWPlayerCharacter>();
	const EPWTempPower Type = GetTempPower();
	if (Type == EPWTempPower::None || !Hero || Hero->IsDead() || Hero->IsStunned())
	{
		return false;
	}
	const FLinearColor Color = GetTempPowerColor(Type);
	if (Type == EPWTempPower::ShieldCore)
	{
		UPWCombatLibrary::ApplyHealing(Hero, Hero, Hero->GetMaxHealth() * 0.25f);
		Hero->AddDamageResistance(0.6f, 15.f);
		APWPowerVisual::SpawnEffect(Hero, TEXT("Heal"), Hero->GetActorLocation());
		APWPowerVisual::SpawnEffectOrPulse(Hero, TEXT("Shield"), Hero->GetActorLocation(), 180.f, Color, 0.6f);
	}
	else
	{
		// Thrown at the selected villain when there is one in reach, otherwise it goes off around the hero.
		const APWCharacterBase* Target = Hero->GetCurrentTarget();
		const bool bThrown = Target && !Target->IsDead() && UPWCombatLibrary::AreHostile(Hero, Target) && FVector::Dist(Target->GetActorLocation(), Hero->GetActorLocation()) <= 2500.f;
		const FVector Center = bThrown ? Target->GetActorLocation() : Hero->GetActorLocation();
		const float Radius = 520.f;
		if (bThrown)
		{
			Hero->FaceTowards(Center);
			APWPowerVisual::SpawnBeam(Hero, Hero->GetMuzzleLocation(), Center, 12.f, Color, 0.25f);
		}
		for (APWCharacterBase* Victim : UPWCombatLibrary::GetHostilesInSphere(Hero, Center, Radius))
		{
			UPWCombatLibrary::ApplyDamage(Hero, Victim, 60.f);
			UPWCombatLibrary::Knockback(Victim, Center, 700.f, 450.f);
		}
		APWPowerVisual::SpawnPulse(Hero, Center, Radius, Color, 0.5f);
		APWPowerVisual::SpawnEffect(Hero, TEXT("MonsterSlam"), Center - FVector(0.f, 0.f, 60.f));
	}
	--TempCharges;
	if (TempCharges <= 0)
	{
		TempPower = EPWTempPower::None;
		if (APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr)
		{
			GM->ShowMessage(FString::Printf(TEXT("%s is used up."), *GetTempPowerName(Type)), FLinearColor(0.8f, 0.8f, 0.8f), 4.f);
		}
	}
	APWHUD::AddCombatLog(Hero, FString::Printf(TEXT("You use %s (%d left)."), *GetTempPowerName(Type), TempCharges), Color);
	SaveProgress();
	return true;
}

int32 APWPlayerState::GetPlaceCount() const
{
	return FMath::CountBits(static_cast<uint32>(Places));
}

bool APWPlayerState::DiscoverPlace(int32 Index)
{
	if (Index < 0 || Index >= NumPlaces || HasPlace(Index))
	{
		return false;
	}
	Places |= (1 << Index);
	AddInfluence(250);
	AddXP(FMath::Max(50, GetXPForNextLevel() / 10));
	CheckBadges();
	SaveProgress();
	return true;
}

int32 APWPlayerState::GetBadgeCount() const
{
	return FMath::CountBits(static_cast<uint32>(Badges));
}

FString APWPlayerState::GetBadgeName(int32 Index)
{
	static const TCHAR* const Names[NumBadges] = {
		TEXT("Street Sweeper"), TEXT("Gang Buster"), TEXT("Kingbreaker"), TEXT("Trusted Ally"),
		TEXT("City Champion"), TEXT("Rising Star"), TEXT("Paragon"),
		TEXT("Bomb Squad"), TEXT("Puppet Master"), TEXT("Monster Slayer"), TEXT("Sightseer"), TEXT("Urban Explorer"),
		TEXT("Rescuer"), TEXT("Guardian Angel"), TEXT("Exterminator"), TEXT("Summoner"), TEXT("Heist Breaker") };
	return Index >= 0 && Index < NumBadges ? Names[Index] : FString();
}

FString APWPlayerState::GetBadgeRequirement(int32 Index)
{
	static const TCHAR* const Text[NumBadges] = {
		TEXT("Defeat 25 villains"), TEXT("Defeat 100 villains"), TEXT("Defeat a boss"), TEXT("Complete 3 missions"),
		TEXT("Complete 10 missions"), TEXT("Reach level 5"), TEXT("Reach level 10"),
		TEXT("Defuse every bomb in a bomb scare"), TEXT("Turn 10 villains with Turncoat"), TEXT("Defeat a giant monster"),
		TEXT("Find a hidden place in the city"), TEXT("Find all 5 hidden places"),
		TEXT("Bring a hostage home safe"), TEXT("Bring 3 hostages home safe"), TEXT("Defeat 25 Hollow creatures"), TEXT("Your familiar defeats 10 villains"), TEXT("Foil a robbery") };
	return Index >= 0 && Index < NumBadges ? Text[Index] : FString();
}

void APWPlayerState::CheckBadges()
{
	const bool bMet[NumBadges] = {
		Defeats >= 25, Defeats >= 100, BossDefeats >= 1, MissionsCompleted >= 3,
		MissionsCompleted >= 10, HeroLevel >= 5, HeroLevel >= 10,
		BombMissions >= 1, VillainsTurned >= 10, MonsterDefeats >= 1, GetPlaceCount() >= 1, GetPlaceCount() >= NumPlaces,
		Rescues >= 1, Rescues >= 3, HollowDefeats >= 25, FamiliarDefeats >= 10, RobberiesFoiled >= 1 };
	for (int32 i = 0; i < NumBadges; ++i)
	{
		if (bMet[i] && !HasBadge(i))
		{
			Badges |= (1 << i);
			if (APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr)
			{
				PWSound::Play2D(this, TEXT("Pickup"), 1.4f, 0.75f);
				GM->ShowMessage(FString::Printf(TEXT("Badge earned: %s  (%s)"), *GetBadgeName(i), *GetBadgeRequirement(i)), FLinearColor(1.f, 0.8f, 0.3f), 6.f);
			}
		}
	}
}

void APWPlayerState::RecordMissionComplete()
{
	++MissionsCompleted;
	CheckBadges();
	SaveProgress();
}

FString APWPlayerState::GetInspirationName(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return TEXT("Second Wind");
	case EPWInspiration::ClearMind:  return TEXT("Clear Mind");
	case EPWInspiration::BreakFree:  return TEXT("Break Free");
	case EPWInspiration::Awaken:     return TEXT("Awaken");
	case EPWInspiration::Purge:      return TEXT("Purge");
	case EPWInspiration::LuckyBreak: return TEXT("Lucky Break");
	case EPWInspiration::IronHide:   return TEXT("Iron Hide");
	default:                         return TEXT("Surge");
	}
}

FString APWPlayerState::GetInspirationEffect(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return TEXT("restores a third of your health");
	case EPWInspiration::ClearMind:  return TEXT("restores a third of your endurance");
	case EPWInspiration::BreakFree:  return TEXT("ends a hold and blocks new ones for 30 seconds");
	case EPWInspiration::Awaken:     return TEXT("works by itself when you are defeated: get back up where you fell");
	case EPWInspiration::Purge:      return TEXT("cures poison and blocks it for 30 seconds");
	case EPWInspiration::LuckyBreak: return TEXT("villains are 25% less likely to hit you for 30 seconds");
	case EPWInspiration::IronHide:   return TEXT("you take 25% less damage for 30 seconds");
	default:                         return TEXT("+25% damage for 30 seconds");
	}
}

FLinearColor APWPlayerState::GetInspirationColor(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return FLinearColor(0.3f, 0.9f, 0.35f);
	case EPWInspiration::ClearMind:  return FLinearColor(0.35f, 0.6f, 1.f);
	case EPWInspiration::BreakFree:  return FLinearColor(1.f, 0.9f, 0.3f);
	case EPWInspiration::Awaken:     return FLinearColor(0.95f, 0.95f, 1.f);
	case EPWInspiration::Purge:      return FLinearColor(0.2f, 0.9f, 0.8f);
	case EPWInspiration::LuckyBreak: return FLinearColor(0.72f, 0.5f, 1.f);
	case EPWInspiration::IronHide:   return FLinearColor(1.f, 0.6f, 0.25f);
	default:                         return FLinearColor(1.f, 0.35f, 0.25f);
	}
}

int32 APWPlayerState::GetInspirationPrice(EPWInspiration Type)
{
	switch (Type)
	{
	case EPWInspiration::SecondWind: return 150;
	case EPWInspiration::ClearMind:  return 150;
	case EPWInspiration::Surge:      return 250;
	case EPWInspiration::BreakFree:  return 300;
	case EPWInspiration::LuckyBreak: return 300;
	case EPWInspiration::IronHide:   return 300;
	default:                         return 0; // Awaken and Purge only drop from villains
	}
}

bool APWPlayerState::BuyInspiration(EPWInspiration Type)
{
	APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
	auto Tell = [GM](const FString& Text) { if (GM) { GM->ShowMessage(Text, FLinearColor(1.f, 0.6f, 0.4f), 3.f); } };
	const int32 Price = GetInspirationPrice(Type);
	if (Price <= 0)
	{
		return false;
	}
	if (Inspirations.Num() >= MaxInspirations)
	{
		Tell(TEXT("Your inspiration tray is full."));
		return false;
	}
	if (Influence < Price)
	{
		Tell(FString::Printf(TEXT("Not enough influence (%d needed, you have %d)."), Price, Influence));
		return false;
	}
	Influence -= Price;
	return AddInspiration(Type);
}

bool APWPlayerState::AddInspiration(EPWInspiration Type)
{
	if (Inspirations.Num() >= MaxInspirations)
	{
		return false;
	}
	Inspirations.Add(Type);
	PWSound::Play2D(this, TEXT("Pickup"));
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		static const TCHAR* const Keys[] = { TEXT("Z"), TEXT("X"), TEXT("V"), TEXT("B") };
		GM->ShowMessage(FString::Printf(TEXT("Inspiration gained: %s (press %s) - %s."), *GetInspirationName(Type), Keys[Inspirations.Num() - 1], *GetInspirationEffect(Type)),
			GetInspirationColor(Type), 4.f);
	}
	SaveProgress();
	return true;
}

bool APWPlayerState::ConsumeInspiration(EPWInspiration Type)
{
	const int32 Index = Inspirations.IndexOfByKey(Type);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Inspirations.RemoveAt(Index);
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
	if (Type == EPWInspiration::Awaken)
	{
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(TEXT("Awaken works by itself when you are defeated."), GetInspirationColor(Type), 3.f);
		}
		return false;
	}
	if (Type == EPWInspiration::IronHide && Hero->GetTimedResistance() > 0.25f)
	{
		// (There is one timed resistance at a time: do not swap a stronger barrier for a weaker one.)
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(TEXT("You are already better protected than Iron Hide would make you."), GetInspirationColor(Type), 3.f);
		}
		return false;
	}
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
	case EPWInspiration::BreakFree:
		Hero->BreakFree(30.f);
		break;
	case EPWInspiration::Purge:
		Hero->CurePoison(30.f);
		break;
	case EPWInspiration::LuckyBreak:
		Hero->AddDodge(0.25f, 30.f);
		break;
	case EPWInspiration::IronHide:
		Hero->AddDamageResistance(0.25f, 30.f);
		Hero->bResistanceFromInspiration = true;
		break;
	default:
		break;
	}
	APWPowerVisual::SpawnEffectOrPulse(Hero, Type == EPWInspiration::SecondWind ? FName(TEXT("Heal")) : Type == EPWInspiration::IronHide ? FName(TEXT("Shield")) : FName(NAME_None),
		Hero->GetActorLocation(), 120.f, GetInspirationColor(Type), 0.4f);
	SaveProgress();
	return true;
}

// ---------------------------------------------------------------------------
// Enhancements
// ---------------------------------------------------------------------------

FString APWPlayerState::GetEnhancementName(EPWEnhancement Type)
{
	switch (Type)
	{
	case EPWEnhancement::Damage:   return TEXT("Damage");
	case EPWEnhancement::Recharge: return TEXT("Recharge");
	case EPWEnhancement::Accuracy: return TEXT("Accuracy");
	default:                       return TEXT("Endurance");
	}
}

FLinearColor APWPlayerState::GetEnhancementColor(EPWEnhancement Type)
{
	switch (Type)
	{
	case EPWEnhancement::Damage:   return FLinearColor(1.f, 0.35f, 0.25f);
	case EPWEnhancement::Recharge: return FLinearColor(1.f, 0.85f, 0.3f);
	case EPWEnhancement::Accuracy: return FLinearColor(0.9f, 0.9f, 0.92f);
	default:                       return FLinearColor(0.35f, 0.6f, 1.f);
	}
}

const TArray<EPWEnhancement>& APWPlayerState::GetEnhancements(const UClass* Power) const
{
	static const TArray<EPWEnhancement> None;
	const TArray<EPWEnhancement>* Found = Power ? Enhancements.Find(Power->GetFName()) : nullptr;
	return Found ? *Found : None;
}

int32 APWPlayerState::CountEnhancements(const UClass* Power, EPWEnhancement Type) const
{
	int32 Count = 0;
	for (const EPWEnhancement Slot : GetEnhancements(Power))
	{
		Count += (Slot == Type) ? 1 : 0;
	}
	return Count;
}

int32 APWPlayerState::GetEnhancementCost(const UClass* Power) const
{
	const int32 Used = GetEnhancements(Power).Num();
	return Used >= MaxEnhancementSlots ? 0 : 200 << Used; // 200, 400, 800
}

bool APWPlayerState::BuyEnhancement(TSubclassOf<UPWGameplayAbility> Power, EPWEnhancement Type)
{
	APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
	auto Tell = [GM](const FString& Text, const FLinearColor& Color) { if (GM) { GM->ShowMessage(Text, Color, 3.f); } };
	if (!Power)
	{
		return false;
	}
	const FString PowerName = Power->GetDefaultObject<UPWGameplayAbility>()->PowerName.ToString();
	const int32 Cost = GetEnhancementCost(Power);
	if (Cost == 0)
	{
		Tell(FString::Printf(TEXT("%s has no free enhancement slots."), *PowerName), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	if (Type == EPWEnhancement::Damage && !UPWGameplayAbility::HasScalableEffect(Power))
	{
		Tell(FString::Printf(TEXT("%s does not deal damage or heal."), *PowerName), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	if (Type == EPWEnhancement::Accuracy && !UPWGameplayAbility::HasScalableEffect(Power))
	{
		Tell(FString::Printf(TEXT("%s has nothing that can miss."), *PowerName), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	const bool bFree = FreeEnhancements > 0;
	if (!bFree && Influence < Cost)
	{
		Tell(FString::Printf(TEXT("Not enough influence (%d needed, you have %d)."), Cost, Influence), FLinearColor(1.f, 0.6f, 0.4f));
		return false;
	}
	if (bFree)
	{
		--FreeEnhancements;
	}
	else
	{
		Influence -= Cost;
	}
	Enhancements.FindOrAdd(Power->GetFName()).Add(Type);
	Tell(FString::Printf(TEXT("%s enhancement slotted into %s."), *GetEnhancementName(Type), *PowerName), GetEnhancementColor(Type));
	SaveProgress();
	return true;
}

// ---------------------------------------------------------------------------
// Notoriety
// ---------------------------------------------------------------------------

FString APWPlayerState::GetNotorietyName(int32 Level)
{
	static const TCHAR* const Names[NumNotorietyLevels] = { TEXT("Steady"), TEXT("Bold"), TEXT("Fearless"), TEXT("Relentless") };
	return Names[FMath::Clamp(Level, 0, NumNotorietyLevels - 1)];
}

int32 APWPlayerState::GetNotorietyLevelBonus(int32 Level)
{
	static const int32 Bonus[NumNotorietyLevels] = { 0, 1, 1, 2 };
	return Bonus[FMath::Clamp(Level, 0, NumNotorietyLevels - 1)];
}

int32 APWPlayerState::GetNotorietyExtraMinions(int32 Level)
{
	static const int32 Extra[NumNotorietyLevels] = { 0, 0, 1, 2 };
	return Extra[FMath::Clamp(Level, 0, NumNotorietyLevels - 1)];
}

void APWPlayerState::SetNotoriety(int32 Level)
{
	Notoriety = FMath::Clamp(Level, 0, NumNotorietyLevels - 1);
	if (APWGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr)
	{
		const int32 Lv = GetNotorietyLevelBonus(Notoriety), Ex = GetNotorietyExtraMinions(Notoriety);
		FString Detail = TEXT("villains at your level");
		if (Lv > 0) { Detail = FString::Printf(TEXT("villains %d level%s above you"), Lv, Lv > 1 ? TEXT("s") : TEXT("")); }
		if (Ex > 0) { Detail += FString::Printf(TEXT(", %d more per group"), Ex); }
		GM->ShowMessage(FString::Printf(TEXT("Notoriety: %s (%s). Applies to groups that spawn from now on."), *GetNotorietyName(Notoriety), *Detail), FLinearColor(1.f, 0.7f, 0.3f), 5.f);
	}
	SaveProgress();
}
