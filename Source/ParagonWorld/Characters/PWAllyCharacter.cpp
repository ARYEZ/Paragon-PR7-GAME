#include "Characters/PWAllyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Characters/PWEnemyCharacter.h"
#include "Actors/PWPowerVisual.h"
#include "Core/PWAssetSettings.h"
#include "GAS/PWCombatLibrary.h"
#include "GAS/PWPlayerPowers.h"
#include "ParagonWorld.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/PointLightComponent.h"

#define LOCTEXT_NAMESPACE "PWAlly"

APWAllyCharacter::APWAllyCharacter()
{
	TeamId = PWTeam::Heroes;
	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	GetCharacterMovement()->MaxWalkSpeed = 650.f;
	Attack = UPWAbility_EchoBolt::StaticClass();
	CharacterName = LOCTEXT("EchoName", "Psionic Echo");
}

void APWAllyCharacter::SetupAlly(APWCharacterBase* InOwner, float InLifetime)
{
	AllyOwner = InOwner;
	CharacterLevel = InOwner ? InOwner->GetCharacterLevel() : 1;
	ExpireTime = InLifetime; // turned into an absolute time in BeginPlay
}

void APWAllyCharacter::BeginPlay()
{
	Super::BeginPlay();

	ExpireTime += GetWorld()->GetTimeSeconds();
	const FLinearColor EchoColor(0.45f, 0.35f, 1.f);
	ApplyVisual(UPWAssetSettings::Get()->Player, EchoColor);
	// An echo is a copy of the hero, costume included.
	if (const APWPlayerCharacter* Original = Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		if (Original->GetMesh() && Original->GetMesh()->GetSkeletalMeshAsset() && GetMesh()->GetSkeletalMeshAsset())
		{
			GetMesh()->SetSkeletalMeshAsset(Original->GetMesh()->GetSkeletalMeshAsset());
			GetMesh()->EmptyOverrideMaterials();
			for (int32 Slot = 0; Slot < Original->GetMesh()->GetNumMaterials(); ++Slot)
			{
				GetMesh()->SetMaterial(Slot, Original->GetMesh()->GetMaterial(Slot)); // the costume's colours too
			}
		}
	}

	// Reads as a conjured copy: slightly smaller than the hero and wrapped in violet light.
	SetActorScale3D(FVector(0.92f));
	UPointLightComponent* Glow = NewObject<UPointLightComponent>(this, TEXT("EchoGlow"));
	Glow->SetupAttachment(GetRootComponent());
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Glow->SetIntensity(9000.f);
	Glow->SetAttenuationRadius(450.f);
	Glow->SetLightColor(EchoColor);
	Glow->SetCastShadows(false);
	Glow->RegisterComponent();

	// Never in the hero's way.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

	SetMaxVitals(110.f + 15.f * CharacterLevel, 100.f, true);
	GrantAbility(Attack);
	APWPowerVisual::SpawnPulse(this, GetActorLocation(), 160.f, EchoColor, 0.5f);
}

float APWAllyCharacter::GetTimeRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(ExpireTime - GetWorld()->GetTimeSeconds())) : 0.f;
}

void APWAllyCharacter::Expire()
{
	APWPowerVisual::SpawnPulse(this, GetActorLocation(), 160.f, FLinearColor(0.45f, 0.35f, 1.f), 0.5f);
	Destroy();
}

void APWAllyCharacter::HandleDeath(AActor* Killer)
{
	Super::HandleDeath(Killer);
	SetLifeSpan(2.f);
}

APWCharacterBase* APWAllyCharacter::PickTarget() const
{
	const APWCharacterBase* Master = AllyOwner.Get();
	// Whatever the hero is fighting comes first.
	if (APWCharacterBase* Chosen = Master ? Master->GetPowerTarget() : nullptr)
	{
		if (!Chosen->IsDead() && UPWCombatLibrary::AreHostile(this, Chosen) && FVector::Dist(Chosen->GetActorLocation(), GetActorLocation()) < SearchRadius * 1.5f)
		{
			return Chosen;
		}
	}
	APWCharacterBase* Best = nullptr;
	float BestDistSq = FMath::Square(SearchRadius);
	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const float DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
		if (!It->IsDead() && DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = *It;
		}
	}
	return Best;
}

void APWAllyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bDead)
	{
		return;
	}
	APWCharacterBase* Master = AllyOwner.Get();
	if (!Master || Master->IsDead() || GetWorld()->GetTimeSeconds() >= ExpireTime)
	{
		Expire();
		return;
	}

	ThinkTimer -= DeltaSeconds;
	if (ThinkTimer > 0.f || IsStunned())
	{
		return;
	}
	ThinkTimer = 0.3f;

	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return;
	}

	// Left far behind (the hero flew off): catch up instantly.
	if (FVector::Dist(Master->GetActorLocation(), GetActorLocation()) > 4000.f)
	{
		SetActorLocation(Master->GetActorLocation() - Master->GetActorForwardVector() * 200.f + FVector(0.f, 0.f, 50.f), false, nullptr, ETeleportType::TeleportPhysics);
		return;
	}

	if (APWCharacterBase* Target = PickTarget())
	{
		AI->SetFocus(Target);
		if (FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > AttackRange || !AI->LineOfSightTo(Target))
		{
			AI->MoveToActor(Target, AttackRange * 0.6f);
		}
		else
		{
			AI->StopMovement();
			FaceTowards(Target->GetActorLocation());
			if (TryActivatePower(Attack))
			{
				++AttacksMade;
			}
		}
		return;
	}

	AI->ClearFocus(EAIFocusPriority::Gameplay);
	if (FVector::Dist2D(Master->GetActorLocation(), GetActorLocation()) > 450.f)
	{
		AI->MoveToActor(Master, 250.f);
	}
}

#undef LOCTEXT_NAMESPACE
