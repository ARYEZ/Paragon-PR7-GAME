#include "Characters/PWEnemyCharacter.h"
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

void APWEnemyCharacter::SetupEnemy(EPWEnemyRank InRank, int32 InLevel, APWEnemySpawnGroup* InGroup, const FText& InNameOverride)
{
	Rank = InRank;
	CharacterLevel = FMath::Max(1, InLevel);
	SpawnGroup = InGroup;
	NameOverride = InNameOverride;
}

void APWEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyRankDefaults();
}

void APWEnemyCharacter::ApplyRankDefaults()
{
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	UCharacterMovementComponent* Move = GetCharacterMovement();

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
		ApplyVisual(Settings->MeleeMinion, FLinearColor(0.8f, 0.2f, 0.2f));
		break;

	case EPWEnemyRank::RangedMinion:
		CharacterName = LOCTEXT("RangedMinion", "Spark Gunner");
		Capsule->SetCapsuleSize(48.f, 80.f);
		BaseMaxHealth = 50.f;
		XPReward = 25;
		PrimaryAttack = UPWAbility_EnemyBolt::StaticClass();
		AttackRange = 1400.f;
		Move->MaxWalkSpeed = 380.f;
		ApplyVisual(Settings->RangedMinion, FLinearColor(1.f, 0.5f, 0.1f));
		break;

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
		ApplyVisual(Settings->Boss, FLinearColor(0.5f, 0.1f, 0.6f));
		break;
	}

	if (!NameOverride.IsEmpty())
	{
		CharacterName = NameOverride;
	}

	// XP is awarded relative to level so higher groups are worth more.
	XPReward = FMath::RoundToInt(XPReward * (1.f + 0.25f * (CharacterLevel - 1)));

	GrantAbility(PrimaryAttack);
	GrantAbility(SecondaryAttack);
	ResetVitals();
}

void APWEnemyCharacter::ResetVitals()
{
	const float LevelScale = 1.f + 0.15f * (CharacterLevel - 1);
	SetMaxVitals(BaseMaxHealth * LevelScale, 100.f, true);
}

void APWEnemyCharacter::OnDamaged(float Amount, AActor* DamageInstigator)
{
	Super::OnDamaged(Amount, DamageInstigator);

	if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(GetController()))
	{
		AI->Aggro(DamageInstigator);
	}
}

void APWEnemyCharacter::HandleDeath(AActor* Killer)
{
	Super::HandleDeath(Killer);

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

#undef LOCTEXT_NAMESPACE
