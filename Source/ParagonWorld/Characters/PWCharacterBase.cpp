#include "Characters/PWCharacterBase.h"
#include "Core/PWLook.h"
#include "GAS/PWCombatLibrary.h"
#include "TimerManager.h"
#include "ParagonWorld.h"
#include "Core/PWAssetSettings.h"
#include "UI/PWHUD.h"
#include "Actors/PWPowerVisual.h"
#include "GAS/PWAttributeSet.h"
#include "GAS/PWGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/PWSimpleAnimInstance.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

APWCharacterBase::APWCharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;

	AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
	Attributes = CreateDefaultSubobject<UPWAttributeSet>(TEXT("Attributes"));

	// Characters never push the third-person camera in.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(GetCapsuleComponent());
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetGenerateOverlapEvents(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
	}

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 600.f, 0.f);
	Move->MaxFlySpeed = 1600.f;
	Move->BrakingDecelerationFlying = 2500.f;
	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
}

UAbilitySystemComponent* APWCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystem;
}

void APWCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	InitAbilityActorInfo();
}

void APWCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilityActorInfo();
}

void APWCharacterBase::InitAbilityActorInfo()
{
	if (AbilitySystem)
	{
		AbilitySystem->InitAbilityActorInfo(this, this);
	}
}

void APWCharacterBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateSimpleAnimation(DeltaSeconds);

	if (bDead || !AbilitySystem)
	{
		return;
	}

	if (EnduranceRegenPerSecond > 0.f && GetEndurance() < GetMaxEndurance())
	{
		AddEndurance(EnduranceRegenPerSecond * DeltaSeconds);
	}
	if (HealthRegenPerSecond > 0.f && GetHealth() < GetMaxHealth())
	{
		const float NewHealth = FMath::Min(GetMaxHealth(), GetHealth() + HealthRegenPerSecond * DeltaSeconds);
		AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), NewHealth);
	}
}

float APWCharacterBase::GetHealth() const { return Attributes ? Attributes->GetHealth() : 0.f; }
float APWCharacterBase::GetMaxHealth() const { return Attributes ? Attributes->GetMaxHealth() : 0.f; }
float APWCharacterBase::GetEndurance() const { return Attributes ? Attributes->GetEndurance() : 0.f; }
float APWCharacterBase::GetMaxEndurance() const { return Attributes ? Attributes->GetMaxEndurance() : 0.f; }

void APWCharacterBase::SetMaxVitals(float NewMaxHealth, float NewMaxEndurance, bool bRefill)
{
	AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetMaxHealthAttribute(), NewMaxHealth);
	AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetMaxEnduranceAttribute(), NewMaxEndurance);

	const float Health = bRefill ? NewMaxHealth : FMath::Min(GetHealth(), NewMaxHealth);
	const float Endurance = bRefill ? NewMaxEndurance : FMath::Min(GetEndurance(), NewMaxEndurance);
	AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), Health);
	AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetEnduranceAttribute(), Endurance);
}

void APWCharacterBase::AddEndurance(float Delta)
{
	const float NewValue = FMath::Clamp(GetEndurance() + Delta, 0.f, GetMaxEndurance());
	AbilitySystem->SetNumericAttributeBase(UPWAttributeSet::GetEnduranceAttribute(), NewValue);
}

void APWCharacterBase::OnDamaged(float Amount, AActor* DamageInstigator)
{
	if (bAsleep && Amount > 0.f)
	{
		// Rude awakening.
		const bool bWasOut = IsStunned();
		bAsleep = false;
		if (bWasOut)
		{
			StunnedUntil = 0.0;
			APWHUD::AddFloatingText(this, GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f), TEXT("wakes!"), FLinearColor(1.f, 0.9f, 0.6f), 0.9f);
		}
	}
	if (Amount < 0.5f)
	{
		return;
	}
	if (!bDamageOverTime)
	{
		PlayHitReaction(DamageInstigator); // (not for venom and burns ticking away)
	}
	const bool bHero = IsPlayerHero();
	const FVector Where = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.f);
	APWHUD::AddFloatingText(this, Where, FString::Printf(TEXT("%d"), FMath::RoundToInt(Amount)),
		bHero ? FLinearColor(1.f, 0.3f, 0.25f) : FLinearColor(1.f, 0.9f, 0.4f), Amount >= 50.f ? 1.4f : 1.f);
	// A hit that takes a real bite (not a tick of poison or fire) gets a comic sound-effect word and speed lines.
	if (!bDamageOverTime && Amount >= FMath::Max(50.f, GetMaxHealth() * 0.15f)) { APWHUD::AddImpact(this, Where); }
	const APWCharacterBase* Attacker = Cast<APWCharacterBase>(DamageInstigator);
	if (bHero)
	{
		APWHUD::FlashDamage(this);
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("%s hits you for %d."), Attacker ? *Attacker->GetCharacterName().ToString() : TEXT("Something"), FMath::RoundToInt(Amount)), FLinearColor(1.f, 0.45f, 0.4f));
	}
	else if (Attacker && Attacker->IsPlayerHero() && TeamId != PWTeam::Heroes)
	{
		APWHUD::AddCombatLog(this, FString::Printf(TEXT("You hit %s for %d."), *GetCharacterName().ToString(), FMath::RoundToInt(Amount)), FLinearColor(1.f, 0.9f, 0.5f));
	}
}

void APWCharacterBase::Stun(float Duration)
{
	if (bDead || Duration <= 0.f || GetStunImmunityRemaining() > 0.f)
	{
		return;
	}
	StunnedUntil = FMath::Max(StunnedUntil, GetWorld()->GetTimeSeconds() + Duration);
	bAsleep = false; // a hold on a sleeper is a hold: it no longer breaks on damage
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* C = GetController())
	{
		C->StopMovement();
	}
	const FVector Where = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f);
	APWHUD::AddFloatingText(this, Where, TEXT("HELD"), FLinearColor(0.7f, 0.5f, 1.f), 1.1f);
}

void APWCharacterBase::AddSlow(float Fraction, float Duration)
{
	if (bDead || Duration <= 0.f || GetStunImmunityRemaining() > 0.f)
	{
		return;
	}
	SlowFraction = FMath::Clamp(FMath::Max(Fraction, GetSlowRemaining() > 0.f ? SlowFraction : 0.f), 0.f, 0.8f);
	SlowUntil = FMath::Max(SlowUntil, GetWorld()->GetTimeSeconds() + Duration);
}

float APWCharacterBase::GetSlowRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(SlowUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

float APWCharacterBase::GetSlowFactor() const
{
	return GetSlowRemaining() > 0.f ? 1.f - SlowFraction : 1.f;
}

static int32 GPoisonTicksDealt = 0;

int32 APWCharacterBase::GetPoisonTicksDealt()
{
	return GPoisonTicksDealt;
}

void APWCharacterBase::AddPoison(float DamagePerSecond, int32 Seconds, AActor* Source, bool bBurn)
{
	if (bDead || DamagePerSecond <= 0.f || Seconds <= 0 || !Source || IsPoisonImmune())
	{
		return;
	}
	const bool bFresh = !IsPoisoned();
	PoisonDamage = FMath::Max(bFresh ? 0.f : PoisonDamage, DamagePerSecond);
	PoisonTicksLeft = FMath::Max(PoisonTicksLeft, Seconds);
	PoisonSource = Source;
	bPoisonIsBurn = bBurn;
	if (bFresh && bBurn)
	{
		GetWorldTimerManager().SetTimer(PoisonTimer, this, &APWCharacterBase::PoisonTick, 1.f, true);
		APWHUD::AddFloatingText(this, GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f), TEXT("BURNING"), FLinearColor(1.f, 0.55f, 0.2f), 1.2f);
	}
	else if (bFresh)
	{
		GetWorldTimerManager().SetTimer(PoisonTimer, this, &APWCharacterBase::PoisonTick, 1.f, true);
		APWHUD::AddFloatingText(this, GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f), TEXT("POISONED"), FLinearColor(0.5f, 1.f, 0.3f), 1.1f);
	}
	UpdateBurnEffect();
}

void APWCharacterBase::UpdateBurnEffect()
{
	const bool bWant = IsBurning() && !bDead;
	if (bWant && !BurnEffect)
	{
		BurnEffect = APWPowerVisual::SpawnEffect(this, TEXT("OnFire"), FVector::ZeroVector, FRotator::ZeroRotator, 1.4f, GetCapsuleComponent());
		if (BurnEffect)
		{
			// From the knees up, at the front: in the middle the body itself would hide them.
			BurnEffect->SetRelativeLocation(FVector(1.2f * GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 0.f, -0.6f * GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
		}
	}
	else if (!bWant && BurnEffect)
	{
		BurnEffect->DestroyComponent();
		BurnEffect = nullptr;
	}
}

void APWCharacterBase::CurePoison(float ImmunitySeconds)
{
	PoisonTicksLeft = 0;
	UpdateBurnEffect();
	GetWorldTimerManager().ClearTimer(PoisonTimer);
	PoisonImmuneUntil = FMath::Max(PoisonImmuneUntil, GetWorld()->GetTimeSeconds() + ImmunitySeconds);
}

bool APWCharacterBase::IsPoisonImmune() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < PoisonImmuneUntil;
}

float APWCharacterBase::GetPoisonImmunityLeft() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(PoisonImmuneUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

void APWCharacterBase::PoisonTick()
{
	AActor* Source = PoisonSource.Get();
	if (bDead || PoisonTicksLeft <= 0 || !Source)
	{
		// (The venom dies with its maker's last trace: no source, no more damage.)
		PoisonTicksLeft = 0;
		UpdateBurnEffect();
		GetWorldTimerManager().ClearTimer(PoisonTimer);
		return;
	}
	--PoisonTicksLeft;
	++GPoisonTicksDealt;
	{
		// Venom already in the blood does not "miss".
		TGuardValue<bool> Sure(UPWCombatLibrary::bAlwaysHit, true);
		TGuardValue<bool> Tick(bDamageOverTime, true);
		UPWCombatLibrary::ApplyDamage(Source, this, PoisonDamage);
	}
	if (PoisonTicksLeft <= 0)
	{
		UpdateBurnEffect();
		GetWorldTimerManager().ClearTimer(PoisonTimer);
	}
}

void APWCharacterBase::Sleep(float Duration)
{
	if (bDead || Duration <= 0.f || GetStunImmunityRemaining() > 0.f || (IsStunned() && !bAsleep))
	{
		return; // immune, or already in a firmer grip
	}
	StunnedUntil = GetWorld()->GetTimeSeconds() + Duration;
	bAsleep = true;
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* C = GetController())
	{
		C->StopMovement();
	}
	const FVector Where = GetActorLocation() + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 50.f);
	APWHUD::AddFloatingText(this, Where, TEXT("Zzz"), FLinearColor(0.6f, 0.75f, 1.f), 1.1f);
}

void APWCharacterBase::BreakFree(float ImmunityDuration)
{
	SlowUntil = 0.0;
	StunnedUntil = 0.0;
	StunImmuneUntil = GetWorld()->GetTimeSeconds() + ImmunityDuration;
}

float APWCharacterBase::GetStunImmunityRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(StunImmuneUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool APWCharacterBase::IsStunned() const
{
	return !bDead && GetWorld() && GetWorld()->GetTimeSeconds() < StunnedUntil;
}

void APWCharacterBase::AddDamageResistance(float Fraction, float Duration)
{
	ResistanceFraction = FMath::Clamp(Fraction, 0.f, 1.f);
	ResistanceUntil = GetWorld()->GetTimeSeconds() + Duration;
	bResistanceFromInspiration = false;
}

float APWCharacterBase::GetTimedResistance() const
{
	return GetDamageResistanceRemaining() > 0.f ? ResistanceFraction : 0.f;
}

void APWCharacterBase::AddDodge(float Fraction, float Duration)
{
	const double Until = GetWorld()->GetTimeSeconds() + Duration;
	DodgeFraction = GetDodgeRemaining() > 0.f ? FMath::Max(DodgeFraction, Fraction) : Fraction;
	DodgeUntil = FMath::Max(DodgeUntil, Until);
}

float APWCharacterBase::GetDodgeRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(DodgeUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

float APWCharacterBase::GetDodge() const
{
	return GetDodgeRemaining() > 0.f ? DodgeFraction : 0.f;
}

float APWCharacterBase::GetDamageResistanceRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(ResistanceUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

float APWCharacterBase::GetDamageResistance() const
{
	const float Timed = GetDamageResistanceRemaining() > 0.f ? ResistanceFraction : 0.f;
	return 1.f - (1.f - Timed) * (1.f - GetInnateResistance());
}

void APWCharacterBase::AddDamageBoost(float Fraction, float Duration)
{
	// Boosts do not stack: the stronger one wins and the timer runs to whichever ends later.
	const bool bActive = GetDamageBoostRemaining() > 0.f;
	DamageBoostFraction = FMath::Max(bActive ? DamageBoostFraction : 0.f, FMath::Max(0.f, Fraction));
	DamageBoostUntil = FMath::Max(bActive ? DamageBoostUntil : 0.0, GetWorld()->GetTimeSeconds() + Duration);
}

float APWCharacterBase::GetDamageBoostRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(DamageBoostUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

float APWCharacterBase::GetDamageMultiplier() const
{
	return (GetDamageBoostRemaining() > 0.f ? 1.f + DamageBoostFraction : 1.f) * (1.f + ResonancePerStack * GetResonanceStacks()) * GetInnateDamageScale();
}

void APWCharacterBase::AddResonance()
{
	if (!GetWorld())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - ResonanceLastGain < 0.4)
	{
		return;
	}
	ResonanceStacks = FMath::Min(MaxResonanceStacks, GetResonanceStacks() + 1);
	ResonanceUntil = Now + ResonanceDuration;
	ResonanceLastGain = Now;
}

int32 APWCharacterBase::GetResonanceStacks() const
{
	return GetResonanceRemaining() > 0.f ? ResonanceStacks : 0;
}

float APWCharacterBase::GetResonanceRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, static_cast<float>(ResonanceUntil - GetWorld()->GetTimeSeconds())) : 0.f;
}

void APWCharacterBase::HandleDeath(AActor* Killer)
{
	if (bDead)
	{
		return;
	}
	bDead = true;

	if (AbilitySystem)
	{
		AbilitySystem->CancelAllAbilities();
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	USkeletalMeshComponent* MeshComp = GetMesh();
	UpdateBurnEffect(); // (the dead do not burn)
	if (StunEffect)
	{
		StunEffect->DestroyComponent();
		StunEffect = nullptr;
	}
	UPWSimpleAnimInstance* Simple = GetSimpleAnim();
	if (Simple && SimpleDeaths.Num() > 0)
	{
		// One of several ways to fall; the last frame is held until the body is cleared away.
		Simple->PlayAction(SimpleDeaths[FMath::RandHelper(SimpleDeaths.Num())], 5, 0.1f, 0.f, false, true);
	}
	else if (PlayDeathAnimation())
	{
		// (the hero's own fall, held)
	}
	else if (MeshComp && MeshComp->GetSkeletalMeshAsset() && MeshComp->GetPhysicsAsset())
	{
		MeshComp->SetCollisionProfileName(TEXT("Ragdoll"));
		// Bodies must not shove the camera around or block the living.
		MeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		MeshComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		MeshComp->SetSimulatePhysics(true);
	}
	else
	{
		// No ragdoll available: tip the placeholder over.
		PlaceholderBody->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		PlaceholderBody->SetRelativeLocation(FVector(0.f, 0.f, -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 0.6f));
	}
}

FGameplayAbilitySpecHandle APWCharacterBase::GrantAbility(TSubclassOf<UGameplayAbility> AbilityClass)
{
	if (!AbilitySystem || !AbilityClass)
	{
		return FGameplayAbilitySpecHandle();
	}
	if (const FGameplayAbilitySpec* Existing = AbilitySystem->FindAbilitySpecFromClass(AbilityClass))
	{
		return Existing->Handle;
	}
	return AbilitySystem->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
}

bool APWCharacterBase::TryActivatePower(TSubclassOf<UGameplayAbility> AbilityClass)
{
	if (bDead || !AbilitySystem || !AbilityClass || IsStunned())
	{
		return false;
	}

	FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromClass(AbilityClass);
	if (!Spec)
	{
		return false;
	}

	const UPWGameplayAbility* CDO = Cast<UPWGameplayAbility>(AbilityClass->GetDefaultObject());
	if (CDO && CDO->bIsToggle && Spec->IsActive())
	{
		AbilitySystem->CancelAbilityHandle(Spec->Handle);
		return true;
	}
	return AbilitySystem->TryActivateAbility(Spec->Handle);
}

bool APWCharacterBase::IsPowerActive(TSubclassOf<UGameplayAbility> AbilityClass) const
{
	const FGameplayAbilitySpec* Spec = AbilitySystem ? AbilitySystem->FindAbilitySpecFromClass(AbilityClass) : nullptr;
	return Spec && Spec->IsActive();
}

void APWCharacterBase::StartCooldown(const UClass* AbilityClass, float Duration)
{
	if (!AbilityClass || !GetWorld())
	{
		return;
	}
	FCooldown& Entry = Cooldowns.FindOrAdd(AbilityClass->GetFName());
	Entry.Duration = Duration;
	Entry.EndTime = GetWorld()->GetTimeSeconds() + Duration;
}

float APWCharacterBase::GetCooldownRemaining(const UClass* AbilityClass) const
{
	const FCooldown* Entry = AbilityClass ? Cooldowns.Find(AbilityClass->GetFName()) : nullptr;
	if (!Entry || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, static_cast<float>(Entry->EndTime - GetWorld()->GetTimeSeconds()));
}

float APWCharacterBase::GetCooldownDuration(const UClass* AbilityClass) const
{
	const FCooldown* Entry = AbilityClass ? Cooldowns.Find(AbilityClass->GetFName()) : nullptr;
	return Entry ? Entry->Duration : 0.f;
}

FVector APWCharacterBase::GetAimPoint() const
{
	if (const AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (const AActor* Focus = AI->GetFocusActor())
		{
			return Focus->GetActorLocation();
		}
	}
	return GetActorLocation() + GetActorForwardVector() * 1000.f;
}

APWCharacterBase* APWCharacterBase::GetPowerTarget() const
{
	if (const AAIController* AI = Cast<AAIController>(GetController()))
	{
		APWCharacterBase* Focus = Cast<APWCharacterBase>(AI->GetFocusActor());
		return (Focus && !Focus->IsDead()) ? Focus : nullptr;
	}
	return nullptr;
}

FVector APWCharacterBase::GetMuzzleLocation() const
{
	const USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MuzzleSocket.IsNone() && MeshComp && MeshComp->DoesSocketExist(MuzzleSocket))
	{
		return MeshComp->GetSocketLocation(MuzzleSocket);
	}
	return GetActorLocation() + GetActorForwardVector() * 60.f + FVector(0.f, 0.f, 40.f);
}

void APWCharacterBase::FaceTowards(const FVector& Point)
{
	const FVector Dir = Point - GetActorLocation();
	if (!Dir.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	}
}

void APWCharacterBase::PlayMontageByKey(FName Key)
{
	// Characters without an Animation Blueprint can't play montages; they play one of their attack sequences instead.
	if (bUseSimpleAnim)
	{
		UPWSimpleAnimInstance* Simple = GetSimpleAnim();
		if (!Simple || bDead)
		{
			return;
		}
		if (Key == TEXT("BossSlam") && SimpleHeavyAttack)
		{
			Simple->PlayAction(SimpleHeavyAttack, 2, 0.1f, 0.25f);
		}
		else if (SimpleAttacks.Num() > 0)
		{
			// Never the same swing twice in a row when there is a choice.
			int32 Index = FMath::RandHelper(SimpleAttacks.Num());
			if (Index == LastSimpleAttack && SimpleAttacks.Num() > 1)
			{
				Index = (Index + 1 + FMath::RandHelper(SimpleAttacks.Num() - 1)) % SimpleAttacks.Num();
			}
			LastSimpleAttack = Index;
			Simple->PlayAction(SimpleAttacks[Index], 2, 0.1f, 0.25f);
		}
		return;
	}

	const TSoftObjectPtr<UAnimMontage>* Entry = UPWAssetSettings::Get()->PowerMontages.Find(Key);
	if (Entry)
	{
		if (UAnimMontage* Montage = Entry->LoadSynchronous())
		{
			PlayAnimMontage(Montage);
		}
	}
}

void APWCharacterBase::ApplyVisual(const FPWCharacterVisual& Visual, const FLinearColor& PlaceholderColor)
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float HalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	const float Radius = Capsule->GetUnscaledCapsuleRadius();

	if (USkeletalMesh* SkelMesh = Visual.Mesh.LoadSynchronous())
	{
		GetMesh()->SetSkeletalMeshAsset(SkelMesh);
		PWLook::Paint(GetMesh(), Visual.Colors);
		if (UClass* AnimClass = Visual.AnimClass.LoadSynchronous())
		{
			bUseSimpleAnim = false;
			GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			GetMesh()->SetAnimInstanceClass(AnimClass);
		}
		else
		{
			// (Additive animations are layers, not whole poses: fine for a flinch or a recoil over the idle,
			// no use as the idle, the run, the stun or the fall itself.)
			auto Load = [](const TSoftObjectPtr<UAnimSequenceBase>& Soft, bool bLayerOk = false) -> UAnimSequence*
			{
				UAnimSequence* Sequence = Cast<UAnimSequence>(Soft.LoadSynchronous());
				return (Sequence && (bLayerOk || !Sequence->IsValidAdditive())) ? Sequence : nullptr;
			};
			auto LoadAll = [&Load](const TSoftObjectPtr<UAnimSequenceBase>& First, const TArray<TSoftObjectPtr<UAnimSequenceBase>>& More, TArray<TObjectPtr<UAnimSequence>>& Out, bool bLayerOk)
			{
				Out.Reset();
				if (UAnimSequence* Sequence = Load(First, bLayerOk))
				{
					Out.Add(Sequence);
				}
				for (const TSoftObjectPtr<UAnimSequenceBase>& Soft : More)
				{
					if (UAnimSequence* Sequence = Load(Soft, bLayerOk))
					{
						Out.AddUnique(Sequence);
					}
				}
			};
			SimpleIdle = Load(Visual.IdleAnim);
			SimpleMove = Load(Visual.MoveAnim);
			LoadAll(Visual.AttackAnim, Visual.AttackAnims, SimpleAttacks, true);
			LoadAll(Visual.DeathAnim, Visual.DeathAnims, SimpleDeaths, false);
			SimpleHeavyAttack = Load(Visual.HeavyAttackAnim, true);
			SimpleStun = Load(Visual.StunAnim);
			SimpleKnock = Load(Visual.KnockAnim);
			SimpleHits.Reset();
			for (int32 i = 0; i < 4; ++i)
			{
				SimpleHits.Add(Visual.HitAnims.IsValidIndex(i) ? Load(Visual.HitAnims[i], true) : nullptr);
			}
			LastSimpleAttack = INDEX_NONE;
			bUseSimpleAnim = SimpleIdle != nullptr;
			if (bUseSimpleAnim)
			{
				GetMesh()->SetAnimInstanceClass(UPWSimpleAnimInstance::StaticClass());
				GetSimpleAnim();
			}
		}
		GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -HalfHeight + Visual.ZOffset), FRotator(0.f, Visual.YawOffset, 0.f));
		GetMesh()->SetRelativeScale3D(FVector(Visual.Scale));
		MuzzleSocket = Visual.MuzzleSocket;
		PlaceholderBody->SetVisibility(false);
		return;
	}

	// Placeholder: a cylinder filling the capsule (BasicShapes cylinder is 100x100x100).
	PlaceholderBody->SetVisibility(true);
	PlaceholderBody->SetRelativeScale3D(FVector(Radius * 2.f / 100.f, Radius * 2.f / 100.f, HalfHeight * 2.f / 100.f));
	if (UMaterialInstanceDynamic* MID = PlaceholderBody->CreateDynamicMaterialInstance(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), PlaceholderColor);
	}
}

UPWSimpleAnimInstance* APWCharacterBase::GetSimpleAnim() const
{
	UPWSimpleAnimInstance* Simple = (bUseSimpleAnim && GetMesh()) ? Cast<UPWSimpleAnimInstance>(GetMesh()->GetAnimInstance()) : nullptr;
	if (Simple && !Simple->HasLocomotion())
	{
		Simple->SetLocomotion(SimpleIdle, SimpleMove);
	}
	return Simple;
}

int32 APWCharacterBase::GetNumSimpleHits() const
{
	int32 Count = 0;
	for (const UAnimSequence* Hit : SimpleHits)
	{
		Count += Hit ? 1 : 0;
	}
	return Count;
}

void APWCharacterBase::UpdateSimpleAnimation(float DeltaSeconds)
{
	if (bDead)
	{
		return;
	}

	// Held or asleep: stars overhead for everyone, and the stun loop for as long as it lasts.
	const bool bHeld = IsStunned();
	UPWSimpleAnimInstance* Simple = GetSimpleAnim();
	if (Simple && bHeld && SimpleStun && Simple->GetAction() != SimpleStun)
	{
		Simple->PlayAction(SimpleStun, 3, 0.15f, 0.25f, true);
	}
	else if (Simple && !bHeld && SimpleStun && Simple->GetAction() == SimpleStun)
	{
		Simple->StopAction(SimpleStun);
	}
	if (bHeld && !StunEffect)
	{
		StunEffect = APWPowerVisual::SpawnEffect(this, TEXT("Stunned"), FVector::ZeroVector, FRotator::ZeroRotator, 1.f, GetCapsuleComponent());
		if (StunEffect)
		{
			StunEffect->SetRelativeLocation(FVector(0.f, 0.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 20.f));
		}
	}
	else if (!bHeld && StunEffect)
	{
		StunEffect->DestroyComponent();
		StunEffect = nullptr;
	}
}

void APWCharacterBase::PlayHitReaction(const AActor* From)
{
	UPWSimpleAnimInstance* Simple = GetSimpleAnim();
	if (!Simple || bDead || !GetWorld() || GetWorld()->GetTimeSeconds() - LastHitReaction < 0.45)
	{
		return;
	}
	const int32 Side = GetHitSide(From);
	UAnimSequence* Hit = SimpleHits.IsValidIndex(Side) ? SimpleHits[Side].Get() : nullptr;
	if (!Hit)
	{
		for (UAnimSequence* Other : SimpleHits)
		{
			Hit = Hit ? Hit : Other;
		}
	}
	if (Hit && Simple->PlayAction(Hit, 1, 0.06f, 0.2f))
	{
		LastHitReaction = GetWorld()->GetTimeSeconds();
	}
}

int32 APWCharacterBase::GetHitSide(const AActor* From) const
{
	if (!From || From == this)
	{
		return 0;
	}
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale(From->GetActorLocation() - GetActorLocation());
	return FMath::Abs(Local.X) >= FMath::Abs(Local.Y) ? (Local.X >= 0.f ? 0 : 1) : (Local.Y < 0.f ? 2 : 3);
}

void APWCharacterBase::OnKnockedBack(float Strength, float UpStrength)
{
	UPWSimpleAnimInstance* Simple = GetSimpleAnim();
	if (Simple && SimpleKnock && !bDead && (UpStrength >= 200.f || Strength >= 500.f))
	{
		Simple->PlayAction(SimpleKnock, 2, 0.08f, 0.3f);
	}
}

bool APWCharacterBase::IsUsingPlaceholder() const
{
	return PlaceholderBody && PlaceholderBody->IsVisible();
}
