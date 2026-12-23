#include "Characters/PWEnemyCharacter.h"
#include "Core/PWLook.h"
#include "GAS/PWCombatLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Game/PWPlayerState.h"
#include "TimerManager.h"
#include "Actors/PWPowerVisual.h"
#include "UI/PWHUD.h"
#include "ParagonWorld.h"
#include "AI/PWEnemyAIController.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Core/PWAssetSettings.h"
#include "Game/PWGameMode.h"
#include "GAS/PWEnemyPowers.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

#define LOCTEXT_NAMESPACE "PWEnemy"

APWEnemyCharacter::APWEnemyCharacter()
{
	TeamId = PWTeam::Villains;
	EnduranceRegenPerSecond = 0.f;
	AIControllerClass = APWEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCharacterMovement()->MaxWalkSpeed = 420.f;
	GetCharacterMovement()->bUseControllerDesiredRotation = false;

	// Spread out instead of stacking on the same spot when a whole group charges.
	GetCharacterMovement()->bUseRVOAvoidance = true;
	GetCharacterMovement()->AvoidanceConsiderationRadius = 300.f;
	GetCharacterMovement()->AvoidanceWeight = 0.5f;
}

void APWEnemyCharacter::SetupEnemy(EPWEnemyRank InRank, int32 InLevel, APWEnemySpawnGroup* InGroup, const FText& InNameOverride, EPWFaction InFaction)
{
	Rank = InRank;
	CharacterLevel = FMath::Max(1, InLevel);
	SpawnGroup = InGroup;
	NameOverride = InNameOverride;
	Faction = InFaction;
}

bool APWEnemyCharacter::Bark(bool bForce, bool bWary)
{
	static double LastBarkTime = -100.0;
	const double Now = GetWorld()->GetTimeSeconds();
	// (The clock restarts with each play session, so an old timestamp from the last one is ignored.)
	const bool bTooSoon = Now >= LastBarkTime && Now - LastBarkTime < 5.0;
	if (IsDead() || (!bForce && (bTooSoon || FMath::FRand() > 0.7f)))
	{
		return false;
	}
	static const TCHAR* const ScrapLines[] = {
		TEXT("Fresh meat!"), TEXT("Cape on our turf!"), TEXT("Scrap 'em!"), TEXT("You picked the wrong block!"), TEXT("Get the hero!"), TEXT("Nobody shakes down the Scrap Gang!"),
	};
	static const TCHAR* const GiltLines[] = {
		TEXT("The Circle sees you."), TEXT("Kneel before the Gilt!"), TEXT("Your light ends here."), TEXT("Unworthy."), TEXT("Gold endures. You will not."),
	};
	static const TCHAR* const BossLines[] = {
		TEXT("I'll break you myself!"), TEXT("So you're the one causing trouble."), TEXT("This city is mine, hero!"),
	};
	static const TCHAR* const ScrapWary[] = {
		TEXT("Heads up. Cape."), TEXT("We got company."), TEXT("Keep walking, hero."), TEXT("You lost?"), TEXT("Eyes on that one."),
	};
	static const TCHAR* const GiltWary[] = {
		TEXT("One approaches."), TEXT("Be still. It watches us."), TEXT("Let it come."), TEXT("The Circle has been found."),
	};
	static const TCHAR* const HollowWary[] = { TEXT("*sniffing*"), TEXT("*a low, wet growl*"), TEXT("*clicking*") };
	FString Line;
	if (bWary)
	{
		if (Rank == EPWEnemyRank::Monster) { return false; } // (a monster does not wait and mutter)
		Line = Faction == EPWFaction::Hollow ? HollowWary[FMath::RandRange(0, UE_ARRAY_COUNT(HollowWary) - 1)]
			: Rank == EPWEnemyRank::Boss ? TEXT("Come closer, hero.")
			: Faction == EPWFaction::FirstNation ? (FMath::RandBool() ? TEXT("Watch that one.") : TEXT("Not one step closer."))
			: Faction == EPWFaction::Gilt ? GiltWary[FMath::RandRange(0, UE_ARRAY_COUNT(GiltWary) - 1)]
			: ScrapWary[FMath::RandRange(0, UE_ARRAY_COUNT(ScrapWary) - 1)];
	}
	else switch (Rank)
	{
	case EPWEnemyRank::Monster: Line = TEXT("RRRAAAAGH!"); break;
	case EPWEnemyRank::Boss:    Line = Faction == EPWFaction::Hollow ? TEXT("GRRRAAAOOOR!") : BossLines[FMath::RandRange(0, UE_ARRAY_COUNT(BossLines) - 1)]; break;
	default:
		{
			static const TCHAR* const HollowLines[] = { TEXT("Hsssss!"), TEXT("*a wet, rattling screech*"), TEXT("*chittering*"), TEXT("Skreeee!") };
			static const TCHAR* const GhostLines[] = { TEXT("Contact. Engaging."), TEXT("Target is the hero. Weapons free."), TEXT("Hold your sectors."), TEXT("Legion, on me."), TEXT("Nothing personal. It is the contract.") };
			static const TCHAR* const NationLines[] = { TEXT("Hold the line!"), TEXT("You go no further."), TEXT("Stand and answer!"), TEXT("With me!"), TEXT("Take the hero down!") };
			Line = Faction == EPWFaction::Hollow ? HollowLines[FMath::RandRange(0, UE_ARRAY_COUNT(HollowLines) - 1)]
				: Faction == EPWFaction::FirstNation ? NationLines[FMath::RandRange(0, UE_ARRAY_COUNT(NationLines) - 1)]
				: Faction == EPWFaction::GhostLegion ? GhostLines[FMath::RandRange(0, UE_ARRAY_COUNT(GhostLines) - 1)]
				: Faction == EPWFaction::Gilt ? GiltLines[FMath::RandRange(0, UE_ARRAY_COUNT(GiltLines) - 1)]
				: ScrapLines[FMath::RandRange(0, UE_ARRAY_COUNT(ScrapLines) - 1)];
		}
		break;
	}
	LastBarkTime = Now;
	APWHUD::AddSpeech(this, Line, 3.f);
	APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s: \"%s\""), *GetCharacterName().ToString(), *Line), FLinearColor(1.f, 0.95f, 0.75f));
	return true;
}

FString APWEnemyCharacter::GetFactionName(EPWFaction InFaction)
{
	return InFaction == EPWFaction::GhostLegion ? TEXT("Ghost Legion") : InFaction == EPWFaction::FirstNation ? TEXT("First Nation") : InFaction == EPWFaction::Hollow ? TEXT("Hollow") : InFaction == EPWFaction::Gilt ? TEXT("Gilt Circle") : TEXT("Scrap Gang");
}

EPWFaction APWEnemyCharacter::FactionOfKind(const FString& Kind)
{
	return Kind.StartsWith(TEXT("GhostLegion")) ? EPWFaction::GhostLegion : Kind.StartsWith(TEXT("FirstNation")) ? EPWFaction::FirstNation : Kind.StartsWith(TEXT("Gilt")) ? EPWFaction::Gilt : Kind.StartsWith(TEXT("Hollow")) ? EPWFaction::Hollow : EPWFaction::Scrap;
}

void APWEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyRankDefaults();
}

int32 APWEnemyCharacter::VillainLookOverride = -2;

void APWEnemyCharacter::ApplyRankDefaults()
{
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const float OldHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const bool bGilt = Faction == EPWFaction::Gilt;
	const bool bHollow = Faction == EPWFaction::Hollow;
	const bool bNation = Faction == EPWFaction::FirstNation;
	const bool bGhost = Faction == EPWFaction::GhostLegion;
	const FLinearColor HollowTint(0.45f, 0.9f, 0.4f);

	switch (Rank)
	{
	case EPWEnemyRank::MeleeMinion:
		CharacterName = LOCTEXT("MeleeMinion", "Scrap Brawler");
		Capsule->SetCapsuleSize(58.f, 80.f); // wide bodies: keeps the pack from merging into one blob
		BaseMaxHealth = 70.f;
		XPReward = 20;
		PrimaryAttack = UPWAbility_EnemyMelee::StaticClass();
		AttackRange = 170.f;
		Move->MaxWalkSpeed = 450.f;
		if (bGilt)
		{
			CharacterName = LOCTEXT("GiltMelee", "Gilt Blade");
			BaseMaxHealth = 55.f;
			PrimaryAttack = UPWAbility_GiltMelee::StaticClass();
			Move->MaxWalkSpeed = 520.f;
		}
		if (bHollow)
		{
			CharacterName = LOCTEXT("HollowMelee", "Hollow Biter");
			BaseMaxHealth = 60.f;
			PrimaryAttack = UPWAbility_HollowBite::StaticClass();
			Move->MaxWalkSpeed = 500.f;
			ApplyVisual(!Settings->HollowMelee.Mesh.IsNull() ? Settings->HollowMelee : Settings->MeleeMinion, HollowTint);
			break;
		}
		if (bNation)
		{
			// (Its own body comes from the Villain Looks below; without the packs it is a Scrap body with this name.)
			CharacterName = LOCTEXT("NationMelee", "First Nation Axe");
			BaseMaxHealth = 85.f;
			XPReward = 24;
			PrimaryAttack = UPWAbility_NationAxe::StaticClass();
			AttackRange = 180.f;
			Move->MaxWalkSpeed = 470.f;
		}
		if (bGhost)
		{
			// (Bodies from the Villain Looks, as for the First Nation: a staff fighter or a blade, both quick and light.)
			CharacterName = LOCTEXT("GhostMelee", "Ghost Legion Striker");
			BaseMaxHealth = 65.f;
			XPReward = 24;
			PrimaryAttack = UPWAbility_GiltMelee::StaticClass();
			AttackRange = 190.f;
			Move->MaxWalkSpeed = 540.f;
		}
		ApplyVisual(bGilt && !Settings->GiltMelee.Mesh.IsNull() ? Settings->GiltMelee : Settings->MeleeMinion, bGilt ? FLinearColor(0.9f, 0.75f, 0.2f) : FLinearColor(0.8f, 0.2f, 0.2f));
		break;

	case EPWEnemyRank::RangedMinion:
		CharacterName = LOCTEXT("RangedMinion", "Spark Gunner");
		Capsule->SetCapsuleSize(48.f, 80.f);
		BaseMaxHealth = 50.f;
		XPReward = 25;
		PrimaryAttack = UPWAbility_EnemyBolt::StaticClass();
		AttackRange = 1400.f;
		Move->MaxWalkSpeed = 380.f;
		if (bGilt)
		{
			CharacterName = LOCTEXT("GiltRanged", "Gilt Seer");
			BaseMaxHealth = 60.f;
			PrimaryAttack = UPWAbility_GiltBolt::StaticClass();
			SupportPower = UPWAbility_GiltMend::StaticClass();
		}
		if (bNation)
		{
			CharacterName = LOCTEXT("NationRanged", "First Nation Archer");
			BaseMaxHealth = 55.f;
			XPReward = 27;
			PrimaryAttack = UPWAbility_NationArrow::StaticClass();
			AttackRange = 1500.f;
			Move->MaxWalkSpeed = 400.f;
		}
		if (bGhost)
		{
			CharacterName = LOCTEXT("GhostRanged", "Ghost Legion Trooper");
			BaseMaxHealth = 60.f;
			XPReward = 27;
			AttackRange = 1500.f;
			Move->MaxWalkSpeed = 400.f;
		}
		if (bSummoned)
		{
			// The hero's familiar: a wisp's body, a plain psychic bolt, and tougher than the wild ones.
			CharacterName = LOCTEXT("Familiar", "Psi Familiar");
			BaseMaxHealth = 120.f;
			XPReward = 0;
			AttackRange = 1300.f;
			Move->MaxWalkSpeed = 620.f;
			ApplyVisual(!Settings->HollowRanged.Mesh.IsNull() ? Settings->HollowRanged : Settings->RangedMinion, FLinearColor(0.5f, 0.7f, 1.f));
			break;
		}
		if (bHollow)
		{
			CharacterName = LOCTEXT("HollowRanged", "Hollow Wisp");
			BaseMaxHealth = 45.f;
			PrimaryAttack = UPWAbility_WispDrain::StaticClass();
			AttackRange = 1200.f;
			SupportPower = nullptr;
			ApplyVisual(!Settings->HollowRanged.Mesh.IsNull() ? Settings->HollowRanged : Settings->RangedMinion, HollowTint);
			break;
		}
		ApplyVisual(bGilt && !Settings->GiltRanged.Mesh.IsNull() ? Settings->GiltRanged : Settings->RangedMinion, bGilt ? FLinearColor(1.f, 0.85f, 0.3f) : FLinearColor(1.f, 0.5f, 0.1f));
		break;

	case EPWEnemyRank::Lieutenant:
	{
		CharacterName = LOCTEXT("Lieutenant", "Scrap Enforcer");
		Capsule->SetCapsuleSize(66.f, 100.f);
		BaseMaxHealth = 220.f;
		XPReward = 70;
		PrimaryAttack = UPWAbility_LieutenantMelee::StaticClass();
		AttackRange = 210.f;
		Move->MaxWalkSpeed = 430.f;
		if (bGilt)
		{
			CharacterName = LOCTEXT("GiltLieutenant", "Gilt Templar");
			BaseMaxHealth = 200.f;
			PrimaryAttack = UPWAbility_TemplarStrike::StaticClass();
		}
		if (bHollow)
		{
			CharacterName = LOCTEXT("HollowLieutenant", "Hollow Brute");
			BaseMaxHealth = 240.f;
			PrimaryAttack = UPWAbility_LieutenantMelee::StaticClass();
		}
		if (bNation)
		{
			// (Its own body is a Villain Look, as for the axe and the archer.)
			CharacterName = LOCTEXT("NationLieutenant", "First Nation Warleader");
			BaseMaxHealth = 230.f;
			XPReward = 75;
			PrimaryAttack = UPWAbility_NationAxe::StaticClass();
			AttackRange = 190.f;
			Move->MaxWalkSpeed = 450.f;
		}
		if (bGhost)
		{
			// (The officer carries pistols: she stands off and shoots, where other lieutenants close in.)
			CharacterName = LOCTEXT("GhostLieutenant", "Ghost Legion Officer");
			BaseMaxHealth = 210.f;
			XPReward = 75;
			PrimaryAttack = UPWAbility_EnemyBolt::StaticClass();
			AttackRange = 1300.f;
			Move->MaxWalkSpeed = 420.f;
		}
		if (bHollow && !Settings->HollowLieutenant.Mesh.IsNull())
		{
			ApplyVisual(Settings->HollowLieutenant, HollowTint);
		}
		else if (bGilt && !Settings->GiltLieutenant.Mesh.IsNull())
		{
			ApplyVisual(Settings->GiltLieutenant, FLinearColor(0.9f, 0.75f, 0.2f));
		}
		else if (!Settings->Lieutenant.Mesh.IsNull())
		{
			ApplyVisual(Settings->Lieutenant, FLinearColor(0.9f, 0.1f, 0.4f));
		}
		else
		{
			// No dedicated look configured: same body as the brawler, visibly bigger.
			FPWCharacterVisual Visual = Settings->MeleeMinion;
			Visual.Scale *= 1.3f;
			ApplyVisual(Visual, FLinearColor(0.9f, 0.1f, 0.4f));
		}
		break;
	}

	case EPWEnemyRank::Siege:
	{
		CharacterName = bGilt ? LOCTEXT("GiltSiege", "Gilt Bombard") : LOCTEXT("ScrapSiege", "Scrap Mortar");
		Capsule->SetCapsuleSize(62.f, 80.f);
		BaseMaxHealth = 110.f;
		XPReward = 45;
		PrimaryAttack = UPWAbility_MortarShell::StaticClass();
		AttackRange = 2000.f;
		Move->MaxWalkSpeed = 300.f;
		const FLinearColor Tint = bGilt ? FLinearColor(1.f, 0.8f, 0.25f) : FLinearColor(1.f, 0.4f, 0.1f);
		if (bGilt && !Settings->GiltSiege.Mesh.IsNull())
		{
			ApplyVisual(Settings->GiltSiege, Tint);
		}
		else if (!Settings->Siege.Mesh.IsNull())
		{
			ApplyVisual(Settings->Siege, Tint);
		}
		else
		{
			ApplyVisual(bGilt && !Settings->GiltRanged.Mesh.IsNull() ? Settings->GiltRanged : Settings->RangedMinion, Tint);
		}
		break;
	}

	case EPWEnemyRank::Monster:
	{
		CharacterName = LOCTEXT("Monster", "Cinderback");
		Capsule->SetCapsuleSize(95.f, 170.f);
		BaseMaxHealth = 2400.f;
		XPReward = 700;
		PrimaryAttack = UPWAbility_BossMelee::StaticClass();
		SecondaryAttack = UPWAbility_BossSlam::StaticClass();
		AttackRange = 340.f;
		SecondaryRange = GetDefault<UPWAbility_BossSlam>()->GetRadius() * 0.8f;
		Move->MaxWalkSpeed = 430.f;
		if (!Settings->Monster.Mesh.IsNull())
		{
			ApplyVisual(Settings->Monster, FLinearColor(0.9f, 0.3f, 0.1f));
		}
		else
		{
			FPWCharacterVisual Visual = Settings->Boss;
			Visual.Scale *= 1.6f;
			ApplyVisual(Visual, FLinearColor(0.9f, 0.3f, 0.1f));
		}
		break;
	}

	case EPWEnemyRank::Boss:
		CharacterName = LOCTEXT("Boss", "Kragmaw the Crusher");
		Capsule->SetCapsuleSize(70.f, 130.f);
		BaseMaxHealth = 900.f;
		XPReward = 300;
		PrimaryAttack = UPWAbility_BossMelee::StaticClass();
		SecondaryAttack = UPWAbility_BossSlam::StaticClass();
		AttackRange = 260.f;
		SecondaryRange = GetDefault<UPWAbility_BossSlam>()->GetRadius() * 0.8f;
		Move->MaxWalkSpeed = 480.f;
		if (bHollow && !Settings->Monster.Mesh.IsNull())
		{
			// A rift beast: the giant monster's kind, boss-sized, with venom on its claws.
			CharacterName = LOCTEXT("HollowBoss", "The Maw");
			PrimaryAttack = UPWAbility_HollowBossMelee::StaticClass();
			FPWCharacterVisual Beast = Settings->Monster;
			Beast.Scale = 0.95f;
			ApplyVisual(Beast, HollowTint);
			break;
		}
		ApplyVisual(Settings->Boss, FLinearColor(0.5f, 0.1f, 0.6f));
		{
			// A named boss is its own person: the name picks one of the looks set up for its faction.
			const TArray<FPWCostume>& Looks = (bGilt && Settings->GiltBossLooks.Num() > 0) ? Settings->GiltBossLooks : Settings->BossLooks;
			if (!NameOverride.IsEmpty() && Looks.Num() > 0 && GetMesh()->GetSkeletalMeshAsset())
			{
				BossLook = PWLook::PickByName(NameOverride.ToString(), Looks);
				PWLook::Wear(GetMesh(), Looks[BossLook], Settings->Boss.Scale);
			}
		}
		break;
	}

	if (!bSummoned)
	{
		// Gangs are not all one body: the usual one, or one of the others set up for this kind of villain.
		const TCHAR* Part = Rank == EPWEnemyRank::MeleeMinion ? TEXT("Melee") : Rank == EPWEnemyRank::RangedMinion ? TEXT("Ranged") : Rank == EPWEnemyRank::Lieutenant ? TEXT("Lieutenant") : Rank == EPWEnemyRank::Siege ? TEXT("Siege") : Rank == EPWEnemyRank::Boss ? TEXT("Boss") : TEXT("-");
		const FName Kind(*FString::Printf(TEXT("%s%s"), bGhost ? TEXT("GhostLegion") : bNation ? TEXT("FirstNation") : bHollow ? TEXT("Hollow") : bGilt ? TEXT("Gilt") : TEXT("Scrap"), Part));
		TArray<int32> Choices;
		for (int32 i = 0; i < Settings->VillainLooks.Num(); ++i)
		{
			if (Settings->VillainLooks[i].Kind == Kind) { Choices.Add(i); }
		}
		// 0 = the usual body. (The First Nation has none of its own: always one of its warriors, when there are any.)
		// (Each body has a weight: a rare one comes up less often than the rest.)
		float Total = (bNation || bGhost) && Choices.Num() > 0 ? 0.f : 1.f;
		for (const int32 Choice : Choices) { Total += FMath::Max(0.f, Settings->VillainLooks[Choice].Weight); }
		float Left = FMath::FRandRange(0.f, Total);
		int32 Roll = 0;
		for (int32 i = 0; i < Choices.Num(); ++i)
		{
			const float Share = FMath::Max(0.f, Settings->VillainLooks[Choices[i]].Weight);
			if (Left < Share) { Roll = i + 1; break; }
			Left -= Share;
		}
		if (Roll == 0 && (bNation || bGhost) && Choices.Num() > 0) { Roll = 1; }
		VillainLook = VillainLookOverride == -2 ? (Roll > 0 ? Choices[Roll - 1] : -1) : Choices.Contains(VillainLookOverride) ? VillainLookOverride : -1;
		if (VillainLook >= 0 && Settings->VillainLooks[VillainLook].Visual.Mesh.LoadSynchronous())
		{
			const FPWVillainLook& Look = Settings->VillainLooks[VillainLook];
			if (Look.HalfHeight > 0.f) { Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), Look.HalfHeight); }
			ApplyVisual(Look.Visual, FLinearColor::Gray);
			if (!Look.Name.IsEmpty()) { CharacterName = FText::FromString(Look.Name); }
			BaseMaxHealth *= FMath::Clamp(Look.Health, 0.25f, 4.f);
			Move->MaxWalkSpeed *= FMath::Clamp(Look.Speed, 0.5f, 2.f);
			if (Look.bCaster)
			{
				PrimaryAttack = UPWAbility_NationHex::StaticClass();
				AttackRange = 1300.f;
			}
		}
		else
		{
			VillainLook = -1;
		}
	}

	// The capsule was resized in place: keep its feet where they were instead of in the floor.
	AddActorWorldOffset(FVector(0.f, 0.f, Capsule->GetScaledCapsuleHalfHeight() - OldHalfHeight + 2.f));

	if (!NameOverride.IsEmpty())
	{
		CharacterName = NameOverride;
	}

	// XP is awarded relative to level so higher groups are worth more.
	XPReward = FMath::RoundToInt(XPReward * (1.f + 0.25f * (CharacterLevel - 1)));

	GrantAbility(PrimaryAttack);
	GrantAbility(SecondaryAttack);
	GrantAbility(SupportPower);
	ResetVitals();
}

FString APWEnemyCharacter::GetRankName() const
{
	switch (Rank)
	{
	case EPWEnemyRank::Lieutenant: return TEXT("Lieutenant");
	case EPWEnemyRank::Boss:       return TEXT("Boss");
	case EPWEnemyRank::Monster:    return TEXT("Giant Monster");
	case EPWEnemyRank::Siege:      return TEXT("Artillery");
	default:                       return TEXT("Minion");
	}
}

void APWEnemyCharacter::ResetVitals()
{
	const float LevelScale = 1.f + 0.15f * (CharacterLevel - 1);
	SetMaxVitals(BaseMaxHealth * LevelScale, 100.f, true);
}

void APWEnemyCharacter::OnDamaged(float Amount, AActor* DamageInstigator)
{
	Super::OnDamaged(Amount, DamageInstigator);

	const bool bBigOne = Rank == EPWEnemyRank::Boss || Rank == EPWEnemyRank::Monster;
	if (bBigOne && Amount >= 1.f)
	{
		APWPowerVisual::PlayVoice(this, IsDead() ? FName(TEXT("BossDeath")) : FName(TEXT("BossPain")), IsDead() ? 0.f : 4.f, Rank == EPWEnemyRank::Monster ? 0.75f : 1.f);
	}

	if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(GetController()))
	{
		AI->Aggro(DamageInstigator);
	}

	// A Scrap Enforcer that is losing the fight flies into a rage, once. (The Gilt heal instead.)
	if (Rank == EPWEnemyRank::Lieutenant && Faction == EPWFaction::Scrap && !bEnraged && !IsDead() && GetHealth() <= GetMaxHealth() * 0.4f)
	{
		bEnraged = true;
		AddDamageBoost(0.5f, 12.f);
		const FLinearColor Rage(1.f, 0.2f, 0.1f);
		APWPowerVisual::SpawnPulse(this, GetActorLocation(), 140.f, Rage, 0.4f);
		APWHUD::AddSpeech(this, TEXT("NOW you've made me mad!"), 3.f);
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s is ENRAGED: +50%% damage for 12 seconds."), *GetCharacterName().ToString()), Rage);
	}

	// A boss that is losing shouts for help, once.
	if (Rank == EPWEnemyRank::Boss && !bCalledReinforcements && !IsDead() && SpawnGroup.IsValid() && GetHealth() <= GetMaxHealth() * 0.5f)
	{
		bCalledReinforcements = true;
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("%s calls for reinforcements!"), *GetCharacterName().ToString()), FLinearColor(1.f, 0.5f, 0.2f), 4.f);
		}
		SpawnGroup->CallReinforcements(Cast<APWCharacterBase>(DamageInstigator));
	}
}

bool APWEnemyCharacter::Confuse(float Duration)
{
	if (IsDead() || Duration <= 0.f || Rank == EPWEnemyRank::Boss || Rank == EPWEnemyRank::Monster)
	{
		return false;
	}
	const bool bAlready = IsConfused();
	TeamId = PWTeam::Heroes;
	ConfusedUntil = GetWorld()->GetTimeSeconds() + Duration;
	GetWorldTimerManager().SetTimer(ConfuseTimer, this, &APWEnemyCharacter::EndConfuse, Duration, false);
	if (!bAlready)
	{
		if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
		{
			PS->RecordVillainTurned();
		}
		const FLinearColor Color(0.85f, 0.55f, 1.f);
		APWHUD::AddFloatingText(this, GetActorLocation() + FVector(0.f, 0.f, GetSimpleCollisionHalfHeight() + 40.f), TEXT("CONFUSED"), Color, 1.2f);
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s is CONFUSED: fights its own gang (%.0fs)."), *GetCharacterName().ToString(), Duration), Color);
	}
	if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(GetController()))
	{
		AI->OnAllegianceChanged();
	}
	return true;
}

void APWEnemyCharacter::BeginSummon(float Duration)
{
	bSummoned = true;
	TeamId = PWTeam::Heroes;
	ConfusedUntil = GetWorld()->GetTimeSeconds() + Duration;
	GetWorldTimerManager().SetTimer(ConfuseTimer, this, &APWEnemyCharacter::EndConfuse, Duration, false);
	if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(GetController()))
	{
		AI->OnAllegianceChanged();
	}
}

void APWEnemyCharacter::Dismiss()
{
	if (bSummoned && !IsDead())
	{
		GetWorldTimerManager().ClearTimer(ConfuseTimer);
		APWPowerVisual::SpawnPulse(this, GetActorLocation(), 140.f, FLinearColor(0.5f, 0.7f, 1.f), 0.6f);
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s fades away."), *GetCharacterName().ToString()), FLinearColor(0.6f, 0.8f, 1.f));
		Destroy();
	}
}

void APWEnemyCharacter::EndConfuse()
{
	if (bSummoned)
	{
		Dismiss(); // a summoned ally never turns on the hero: its time is simply up
		return;
	}
	if (!IsConfused())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(ConfuseTimer);
	ConfusedUntil = 0.0;
	TeamId = PWTeam::Villains;
	if (IsDead())
	{
		return;
	}
	APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s comes to its senses."), *GetCharacterName().ToString()), FLinearColor(0.8f, 0.8f, 0.8f));
	if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(GetController()))
	{
		AI->OnAllegianceChanged();
	}
}

float APWEnemyCharacter::GetConfuseRemaining() const
{
	return IsConfused() && GetWorld() ? FMath::Max(0.f, static_cast<float>(ConfusedUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool APWEnemyCharacter::IsTooBigToThrow() const
{
	return Rank == EPWEnemyRank::Boss || Rank == EPWEnemyRank::Monster;
}

void APWEnemyCharacter::HandleDeath(AActor* Killer)
{
	Super::HandleDeath(Killer);

	// A Hollow Brute bursts into a cloud of spores: do not be standing next to it when it goes down.
	if (Faction == EPWFaction::Hollow && Rank == EPWEnemyRank::Lieutenant && !IsConfused())
	{
		const FLinearColor Spores(0.5f, 1.f, 0.3f);
		const float Radius = 380.f;
		for (APWCharacterBase* Near : UPWCombatLibrary::GetHostilesInSphere(this, GetActorLocation(), Radius))
		{
			Near->AddPoison(5.f, 6, this);
		}
		APWPowerVisual::SpawnPulse(this, GetActorLocation(), Radius, Spores, 1.2f);
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s bursts into a cloud of spores!"), *GetCharacterName().ToString()), Spores);
	}

	if (AController* AI = GetController())
	{
		AI->StopMovement();
	}
	if (APWEnemySpawnGroup* Group = SpawnGroup.Get())
	{
		Group->OnMemberDied(this);
	}
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->OnEnemyKilled(this, Killer);
	}
	SetLifeSpan(6.f);
}

void APWEnemyCharacter::LifeSpanExpired()
{
	if (IsDead() && IsUsingSimpleAnim())
	{
		FName Break;
		if (Faction == EPWFaction::Hollow || Rank == EPWEnemyRank::Monster)
		{
			Break = Rank == EPWEnemyRank::Lieutenant ? TEXT("BreakBrute") : TEXT("BreakHollow");
		}
		else
		{
			Break = Rank == EPWEnemyRank::Lieutenant ? TEXT("BreakSuper") : Rank == EPWEnemyRank::Siege ? TEXT("BreakSiege") : Rank == EPWEnemyRank::RangedMinion ? TEXT("BreakRanged") : TEXT("BreakMelee");
		}
		const FVector Where = GetMesh() ? GetMesh()->Bounds.Origin : GetActorLocation(); // where the body ended up lying, not where it stood
		APWPowerVisual::SpawnEffect(this, Break, Where);
	}
	Super::LifeSpanExpired();
}

#undef LOCTEXT_NAMESPACE
