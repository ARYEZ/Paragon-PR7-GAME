#include "Characters/PWPlayerCharacter.h"
#include "Camera/CameraActor.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/ChildActorComponent.h"
#include "InputCoreTypes.h"
#include "Game/PWContactNPC.h"
#include "AI/PWEnemyAIController.h"
#include "Characters/PWEnemyCharacter.h"
#include "Core/PWSound.h"
#include "Components/AudioComponent.h"
#include "Animation/PWSimpleAnimInstance.h"
#include "Core/PWLook.h"
#include "Core/PWFeel.h"
#include "Actors/PWCityLook.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "GAS/PWCombatLibrary.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimInstance.h"
#include "Actors/PWPowerVisual.h"
#include "ParagonWorld.h"
#include "Kismet/GameplayStatics.h"
#include "UI/PWHUD.h"
#include "Core/PWAssetSettings.h"
#include "Game/PWGameMode.h"
#include "Actors/PWStoryStage.h"
#include "Game/PWZones.h"
#include "Game/PWPlayerState.h"
#include "GAS/PWPlayerPowers.h"
#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GAS/PWAttributeSet.h"
#include "GAS/PWGameplayAbility.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

#define LOCTEXT_NAMESPACE "PWPlayer"

APWPlayerCharacter::APWPlayerCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	TeamId = PWTeam::Heroes;
	CharacterName = LOCTEXT("HeroName", "Phase");
	HealthRegenPerSecond = 2.f;
	EnduranceRegenPerSecond = 6.f;
	TravelPower = UPWAbility_Flight::StaticClass();

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 600.f;
	Move->JumpZVelocity = 700.f;
	Move->AirControl = 0.5f;
	Move->MaxAcceleration = 2800.f; // off the mark at once

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 450.f;
	CameraBoom->SocketOffset = FVector(0.f, 70.f, 60.f);
	CameraBoom->bUsePawnControlRotation = true;
	// The camera follows a moment behind, so starts, stops and jumps are seen. (Turning it is as direct as ever.)
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 14.f;
	CameraBoom->CameraLagMaxDistance = 70.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	// Heavy motion blur makes fast camera turns in combat unreadable.
	FollowCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	FollowCamera->PostProcessSettings.MotionBlurAmount = 0.1f;

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void APWPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisual(UPWAssetSettings::Get()->Player, FLinearColor(0.3f, 0.4f, 1.f));
	ApplyCostume();
	PrepareAjaxMetaHuman();
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block); // the city's moving cars are solid to the hero only
}

void APWPlayerCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	ApplyLevelStats(true);
	SyncPowersFromPlayerState();
	ApplyCostume();
	if (APWPlayerState* PS = GetPWPlayerState())
	{
		if (PS->ConsumeCreationOffer())
		{
			bCreateScreen = true;
		}
	}
}

APWPlayerState* APWPlayerCharacter::GetPWPlayerState() const
{
	return GetPlayerState<APWPlayerState>();
}

void APWPlayerCharacter::ApplyLevelStats(bool bRefill)
{
	const APWPlayerState* PS = GetPWPlayerState();
	CharacterLevel = PS ? PS->GetHeroLevel() : 1;
	const float MaxHealth = (200.f + 25.f * (CharacterLevel - 1)) * (PS ? APWPlayerState::GetArchetypeHealthScale(PS->GetArchetype()) : 1.f);
	const float MaxEndurance = 100.f + 5.f * (CharacterLevel - 1);
	SetMaxVitals(MaxHealth, MaxEndurance, bRefill);
}

void APWPlayerCharacter::SyncPowersFromPlayerState()
{
	if (const APWPlayerState* PS = GetPWPlayerState())
	{
		for (const TSubclassOf<UPWGameplayAbility>& Power : PS->GetPowers())
		{
			GrantAbility(Power);
		}
	}
	TravelPowers = { UPWAbility_Flight::StaticClass(), UPWAbility_SuperJump::StaticClass(), UPWAbility_SuperSpeed::StaticClass(), UPWAbility_Teleport::StaticClass() };
	for (const TSubclassOf<UPWGameplayAbility>& Power : TravelPowers)
	{
		GrantAbility(Power);
	}
	const APWPlayerState* TravelPS = GetPWPlayerState();
	TravelPower = TravelPowers[TravelPS ? FMath::Clamp(TravelPS->GetTravelChoice(), 0, TravelPowers.Num() - 1) : 0];
}

void APWPlayerCharacter::CycleTravelPower()
{
	if (TravelPowers.Num() == 0 || bDead)
	{
		return;
	}
	if (IsPowerActive(TravelPower))
	{
		TryActivatePower(TravelPower); // switch the old one off
	}
	const int32 Next = (TravelPowers.IndexOfByKey(TravelPower) + 1) % TravelPowers.Num();
	TravelPower = TravelPowers[Next];
	if (APWPlayerState* PS = GetPWPlayerState())
	{
		PS->SetTravelChoice(Next);
	}
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		const UPWGameplayAbility* CDO = TravelPower->GetDefaultObject<UPWGameplayAbility>();
		GM->ShowMessage(FString::Printf(TEXT("Travel power: %s (F). %s"), *CDO->PowerName.ToString(), *CDO->Description.ToString()), CDO->PowerColor, 4.f);
	}
}

void APWPlayerCharacter::OnCycleTravel()
{
	PWSound::Play2D(this, TEXT("Click"));
	CycleTravelPower();
}

bool APWPlayerCharacter::IsFlying() const
{
	return GetCharacterMovement()->MovementMode == MOVE_Flying;
}

FVector APWPlayerCharacter::TraceAim(APWCharacterBase*& OutEnemy) const
{
	OutEnemy = nullptr;
	// Trace from the camera through the crosshair (screen center).
	// Use the controller's cached view rather than the camera component: turning the hero to
	// face a target drags the component along until the spring arm ticks again, which would
	// make a second aim query in the same frame point somewhere else.
	FVector CamLoc = FollowCamera->GetComponentLocation();
	FVector CamDir = FollowCamera->GetForwardVector();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		FRotator ViewRot;
		PC->GetPlayerViewPoint(CamLoc, ViewRot);
		CamDir = ViewRot.Vector();
	}
	FVector End = CamLoc + CamDir * 10000.f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PlayerAim), false, this);

	// Scenery under the crosshair.
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, CamLoc, End, ECC_Visibility, Params))
	{
		// Ignore hits between the camera and the hero.
		if (FVector::DotProduct(Hit.ImpactPoint - GetActorLocation(), CamDir) > 0.f)
		{
			End = Hit.ImpactPoint;
		}
	}

	// Enemies under (or close to) the crosshair win over the scenery behind them. Without this
	// the shot is aimed at a far wall and, because the camera sits over the shoulder, slides
	// past a nearby enemy. The fat sweep doubles as a little aim assist.
	const float HeroDepth = FMath::Max(0.f, FVector::DotProduct(GetActorLocation() - CamLoc, CamDir));
	const FVector SweepStart = CamLoc + CamDir * (HeroDepth + 60.f);
	if (FVector::DotProduct(End - SweepStart, CamDir) > 0.f)
	{
		TArray<FHitResult> Hits;
		GetWorld()->SweepMultiByObjectType(Hits, SweepStart, End, FQuat::Identity,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(35.f), Params);
		for (const FHitResult& PawnHit : Hits)
		{
			APWCharacterBase* Other = Cast<APWCharacterBase>(PawnHit.GetActor());
			if (Other && !Other->IsDead() && UPWCombatLibrary::CanAttack(this, Other))
			{
				OutEnemy = Other;
				return Other->GetActorLocation();
			}
		}
	}
	return End;
}

FVector APWPlayerCharacter::GetAimPoint() const
{
	// A selected target wins: powers go to it wherever the camera is pointing.
	if (const APWCharacterBase* Target = GetCurrentTarget())
	{
		return Target->GetActorLocation();
	}
	APWCharacterBase* Enemy = nullptr;
	return TraceAim(Enemy);
}

APWCharacterBase* APWPlayerCharacter::GetCurrentTarget() const
{
	APWCharacterBase* Target = CurrentTarget.Get();
	return (Target && !Target->IsDead()) ? Target : nullptr;
}

void APWPlayerCharacter::SetCurrentTarget(APWCharacterBase* NewTarget)
{
	CurrentTarget = (NewTarget && !NewTarget->IsDead() && UPWCombatLibrary::CanAttack(this, NewTarget)) ? NewTarget : nullptr;
}

APWCharacterBase* APWPlayerCharacter::GetPowerTarget() const
{
	if (APWCharacterBase* Target = GetCurrentTarget())
	{
		return Target;
	}
	return GetAimedEnemy();
}

TArray<APWCharacterBase*> APWPlayerCharacter::GetSightedEnemies() const
{
	TArray<APWCharacterBase*> Seen;
	const FVector Eyes = GetActorLocation() + FVector(0.f, 0.f, 60.f);
	// Only the world hides an enemy: other people standing in the way do not.
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (TActorIterator<APWCharacterBase> It(GetWorld()); It; ++It)
	{
		APWCharacterBase* Other = *It;
		if (Other == this || Other->IsDead() || Other->GetTeamId() == GetTeamId() || Other->IsHidden())
		{
			continue;
		}
		if (FVector::DistSquared(Other->GetActorLocation(), GetActorLocation()) > FMath::Square(5000.f))
		{
			continue;
		}
		FCollisionQueryParams Params(NAME_None, false, this);
		Params.AddIgnoredActor(Other);
		FHitResult Wall;
		// Chest first, then the head: an enemy behind a low wall or a car is still in sight.
		const FVector Chest = Other->GetActorLocation();
		const FVector Head = Chest + FVector(0.f, 0.f, Other->GetSimpleCollisionHalfHeight() * 0.8f);
		if (GetWorld()->LineTraceSingleByObjectType(Wall, Eyes, Chest, Solid, Params)
			&& GetWorld()->LineTraceSingleByObjectType(Wall, Eyes, Head, Solid, Params))
		{
			continue;
		}
		Seen.Add(Other);
	}
	const FVector Here = GetActorLocation();
	Seen.Sort([Here](const APWCharacterBase& A, const APWCharacterBase& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Here) < FVector::DistSquared(B.GetActorLocation(), Here);
	});
	return Seen;
}

void APWPlayerCharacter::TargetNearest()
{
	const TArray<APWCharacterBase*> Seen = GetSightedEnemies();
	if (Seen.Num() > 0)
	{
		SetCurrentTarget(Seen[0]);
		FaceNewTarget();
	}
}

void APWPlayerCharacter::CycleTarget()
{
	const TArray<APWCharacterBase*> Seen = GetSightedEnemies();
	if (Seen.Num() == 0)
	{
		return;
	}
	const int32 Index = Seen.IndexOfByKey(GetCurrentTarget());
	SetCurrentTarget(Seen[(Index + 1) % Seen.Num()]);
	FaceNewTarget();
}

void APWPlayerCharacter::FaceNewTarget()
{
	const APWCharacterBase* Target = GetCurrentTarget();
	if (!Target)
	{
		return;
	}
	FaceTargetUntil = GetWorld()->GetTimeSeconds() + 0.45;
	// The view only follows when the target would otherwise be out of the picture.
	FVector ViewLoc = GetActorLocation();
	FRotator ViewRot = GetActorRotation();
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->GetPlayerViewPoint(ViewLoc, ViewRot);
	}
	bFaceWithView = FVector::DotProduct((Target->GetActorLocation() - ViewLoc).GetSafeNormal(), ViewRot.Vector()) < 0.6f;
}

bool APWPlayerCharacter::bTipsEnabled = true;

void APWPlayerCharacter::UpdateTips()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bTipsEnabled || Now < NextTipCheck || Now < TipUntil + 3.0)
	{
		return; // (three quiet seconds between one tip and the next)
	}
	NextTipCheck = Now + 0.5;
	APWPlayerState* PS = GetPWPlayerState();
	const APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();
	if (!PS || !GM || bDead || bEnhanceScreen || bInfoScreen || bMapScreen || bJournalScreen || bCreateScreen)
	{
		return;
	}
	const bool bWanted[APWPlayerState::NumTips] = {
		PS->GetHeroLevel() == 1 && GM->GetMissionState() == EPWMissionState::NotStarted,
		GM->GetMissionState() == EPWMissionState::Active,
		GetHealth() < GetMaxHealth() * 0.5f,
		PS->GetPendingChoices().Num() > 0,
		PS->GetInspirations().Num() > 0,
		PS->GetInfluence() >= 200,
		PS->GetXPDebt() > 0,
		PS->GetHeroLevel() >= 2,
		PS->GetHeroLevel() == 1 && PS->GetArchetype() == 0 && GM->GetMissionState() == EPWMissionState::Active,
	};
	for (int32 Tip = 0; Tip < APWPlayerState::NumTips; ++Tip)
	{
		if (bWanted[Tip] && !PS->HasSeenTip(Tip))
		{
			CurrentTip = Tip;
			TipUntil = Now + TipDuration;
			PS->MarkTipSeen(Tip);
			return;
		}
	}
}

void APWPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (AjaxVisual.IsValid() || bAjaxVisible)
	{
		if (!HasAjaxMetaHuman())
		{
			if (bAjaxVisible) { SetAjaxComparison(false); }
		}
		else if (APlayerController* AjaxPC = Cast<APlayerController>(GetController()))
		{
			if (AjaxPC->WasInputKeyJustPressed(EKeys::Backslash)) { SetAjaxComparison(!bAjaxVisible); }
		}
	}
	UpdateHeroAnimation();
	if (UPWSimpleAnimInstance* Simple = (OwnAirAnim && !bDead) ? GetSimpleAnim() : nullptr)
	{
		// A body without an Animation Blueprint has no falling pose of its own: one loop serves the jump, the fall and flight.
		const bool bInAir = GetCharacterMovement()->IsFalling() || IsFlying();
		if (bInAir && !Simple->IsActionPlaying())
		{
			Simple->PlayAction(OwnAirAnim, 0, 0.15f, 0.2f, true);
		}
		else if (!bInAir && Simple->GetAction() == OwnAirAnim)
		{
			Simple->StopAction(OwnAirAnim);
		}
	}
	UpdateTips();
	if (GetWorld()->GetTimeSeconds() < FaceTargetUntil)
	{
		const APWCharacterBase* Target = GetCurrentTarget();
		if (Target && !bDead)
		{
			const float Yaw = (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
			// (While running the body follows the legs, as always: the turn is for a hero standing or hovering.)
			if (GetVelocity().SizeSquared2D() < FMath::Square(30.f))
			{
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 14.f));
			}
			if (bFaceWithView && GetController())
			{
				const FRotator View = GetController()->GetControlRotation();
				GetController()->SetControlRotation(FMath::RInterpTo(View, FRotator(View.Pitch, Yaw, 0.f), DeltaSeconds, 9.f));
			}
		}
		else
		{
			FaceTargetUntil = 0.0;
		}
	}
	SafeGroundTimer -= DeltaSeconds;
	if (SafeGroundTimer <= 0.f)
	{
		SafeGroundTimer = 0.5f;
		UpdateSafeGround();
	}

	// A queued power fires the moment it has recharged.
	if (QueuedPower && !bDead && GetCooldownRemaining(QueuedPower) <= 0.f && !IsStunned() && !IsCharging())
	{
		const TSubclassOf<UPWGameplayAbility> Power = QueuedPower;
		QueuedPower = nullptr;
		TryActivatePower(Power);
	}

	// Auto-attack: keep the first power going on the selected target.
	if (bAutoAttack && !bDead && !bResting && !IsStunned() && !IsCharging() && !QueuedPower)
	{
		const APWPlayerState* AutoPS = GetPWPlayerState();
		APWCharacterBase* AutoTarget = GetCurrentTarget();
		if (AutoPS && AutoPS->GetPowers().Num() > 0 && AutoTarget && !AutoTarget->IsDead())
		{
			const TSubclassOf<UPWGameplayAbility> Power = AutoPS->GetPowers()[0];
			const UPWGameplayAbility* CDO = Power->GetDefaultObject<UPWGameplayAbility>();
			const bool bInRange = CDO->MaxTargetRange <= 0.f || FVector::DistSquared(AutoTarget->GetActorLocation(), GetActorLocation()) <= FMath::Square(CDO->MaxTargetRange);
			// Checked here so a target that is too far or too costly does not spam "out of range" messages.
			if (bInRange && GetCooldownRemaining(Power) <= 0.f && GetEndurance() >= CDO->EnduranceCost * GetPowerCostScale(Power))
			{
				TryActivatePower(Power);
			}
		}
	}

	// Rest.
	if (bResting && !bDead)
	{
		AddEndurance(GetMaxEndurance() * RestEndurancePerSecond * DeltaSeconds);
		if (GetHealth() < GetMaxHealth())
		{
			GetAbilitySystemComponent()->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(),
				FMath::Min(GetMaxHealth(), GetHealth() + GetMaxHealth() * RestHealthPerSecond * DeltaSeconds));
		}
		if (GetHealth() >= GetMaxHealth() && GetEndurance() >= GetMaxEndurance())
		{
			SetResting(false);
		}
	}

	// Sprint.
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (bSprinting && !bDead)
	{
		if (Move->IsMovingOnGround() && GetVelocity().SizeSquared2D() > FMath::Square(50.f))
		{
			AddEndurance(-SprintEndurancePerSecond * DeltaSeconds);
			if (GetEndurance() < 1.f)
			{
				SetSprinting(false);
			}
		}
	}
	Move->MaxWalkSpeed = ((TravelSpeed > 0.f && !bDead) ? TravelSpeed : ((bSprinting && !bDead) ? SprintSpeed : WalkSpeed)) * GetSlowFactor();
	// The way down is quicker than the way up, or an ordinary jump floats. Super Jump, flight and being thrown keep their arc.
	const bool bPlainDrop = Move->IsFalling() && GetVelocity().Z < 0.f && Move->JumpZVelocity < 1000.f && !bKnocked && !bDead;
	Move->GravityScale = bPlainDrop ? FMath::Max(0.5f, PWFeel::Get().FallGravity) : 1.f;

	// Drop targets that died or were left far behind.
	if (CurrentTarget.IsValid())
	{
		const APWCharacterBase* Target = CurrentTarget.Get();
		if (Target->IsDead() || FVector::DistSquared(Target->GetActorLocation(), GetActorLocation()) > FMath::Square(8000.f))
		{
			CurrentTarget = nullptr;
		}
	}
	UpdateTalk(DeltaSeconds);
	UpdateCameraFeel(DeltaSeconds);
	UpdateWind(DeltaSeconds);
}

// ---------------------------------------------------------------------------
// Talking
// ---------------------------------------------------------------------------

bool APWPlayerCharacter::IsFightNear() const
{
	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead() || It->GetTeamId() == GetTeamId()) { continue; }
		const float Distance = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		const APWEnemyAIController* Mind = Cast<APWEnemyAIController>(It->GetController());
		if (Distance < 500.f || (Distance < 2500.f && Mind && Mind->GetCombatTarget())) { return true; }
	}
	return false;
}

void APWPlayerCharacter::StartTalk(APWContactNPC* Who, const FString& Name, const FString& Line)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!Who || !PC || bDead || !PWFeel::Get().bTalkCloseUp || IsFightNear())
	{
		return;
	}
	const USkeletalMeshComponent* Body = Who->GetBodyMesh();
	const FVector Head = Body && Body->GetBoneIndex(TEXT("head")) != INDEX_NONE ? Body->GetBoneLocation(TEXT("head")) + FVector(0.f, 0.f, 6.f) : Who->GetActorLocation() + FVector(0.f, 0.f, 70.f);
	const FVector Here = Who->GetActorLocation();
	const FVector Middle(Here.X, Here.Y, Head.Z); // (the head is wherever the idle has it; they are about to turn round)
	const FVector ToHero = (GetActorLocation() - Here).GetSafeNormal2D();
	// From beside the hero, on whichever side is clear.
	FVector From = FVector::ZeroVector;
	float Side = 0.f;
	for (const float Angle : { 30.f, -30.f, 50.f, -50.f })
	{
		const FVector Try = Middle + ToHero.RotateAngleAxis(Angle, FVector::UpVector) * 175.f + FVector(0.f, 0.f, 4.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(PWTalk), false, this);
		Params.AddIgnoredActor(Who);
		if (!GetWorld()->SweepSingleByChannel(Hit, Middle, Try, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14.f), Params))
		{
			From = Try;
			Side = Angle > 0.f ? 1.f : -1.f;
			break;
		}
	}
	if (Side == 0.f)
	{
		return; // boxed in: the words still show at the top as they always did
	}
	if (!TalkCamera)
	{
		TalkCamera = GetWorld()->SpawnActor<ACameraActor>();
		if (!TalkCamera) { return; }
		UCameraComponent* Lens = TalkCamera->GetCameraComponent();
		Lens->bConstrainAspectRatio = false;
		Lens->SetFieldOfView(34.f);
		// The street behind goes soft, as with a portrait lens.
		FPostProcessSettings& Lensing = Lens->PostProcessSettings;
		Lensing.bOverride_DepthOfFieldFstop = true;
		Lensing.DepthOfFieldFstop = 1.8f;
		Lensing.bOverride_DepthOfFieldFocalDistance = true;
		Lensing.DepthOfFieldFocalDistance = 170.f;
		Lensing.bOverride_MotionBlurAmount = true;
		Lensing.MotionBlurAmount = 0.f;
		TalkLamp = NewObject<USpotLightComponent>(TalkCamera);
		TalkLamp->SetupAttachment(Lens);
		TalkLamp->SetMobility(EComponentMobility::Movable);
		TalkLamp->SetIntensityUnits(ELightUnits::Candelas);
		TalkLamp->SetInnerConeAngle(8.f);
		TalkLamp->SetOuterConeAngle(26.f);
		TalkLamp->SetAttenuationRadius(420.f);
		TalkLamp->SetSourceRadius(22.f);
		TalkLamp->SetLightColor(FLinearColor(1.f, 0.93f, 0.85f));
		TalkLamp->RegisterComponent();
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, (Middle - From).GetSafeNormal2D());
	// The face sits a little to one side, looking into the picture.
	const FVector Look = Middle - Right * (Side * 11.f) + FVector(0.f, 0.f, -9.f);
	TalkCamera->SetActorLocationAndRotation(From, (Look - From).Rotation());
	TalkLamp->SetRelativeLocation(FVector(-20.f, -Side * 95.f, 60.f));
	TalkLamp->SetWorldRotation((Middle - TalkLamp->GetComponentLocation()).Rotation());
	TalkLamp->SetIntensity(6.f * FMath::Max(0.f, PWFeel::Get().TalkLight));
	TalkLamp->SetVisibility(true);

	TalkWith = Who;
	TalkName = Name;
	TalkLine = Line;
	TalkTime = 0.f;
	TalkLength = FMath::Clamp(2.2f + 0.05f * Line.Len(), 3.5f, 10.f);
	bTalking = true;
	SetResting(false);
	PC->SetViewTarget(TalkCamera); // a cut, as in a film: flying there would go through the hero
}

void APWPlayerCharacter::EndTalk()
{
	if (!bTalking)
	{
		return;
	}
	bTalking = false;
	if (TalkLamp) { TalkLamp->SetVisibility(false); }
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (PC && PC->GetViewTarget() == TalkCamera)
	{
		PC->SetViewTargetWithBlend(this, 0.35f, VTBlend_EaseInOut, 2.f);
	}
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->HoldMessages(TalkTime, TalkName + TEXT(":")); // what came up meanwhile was not on screen
	}
}

void APWPlayerCharacter::UpdateTalk(float DeltaSeconds)
{
	if (!bTalking)
	{
		return;
	}
	TalkTime += DeltaSeconds;
	const bool bScreen = bEnhanceScreen || bInfoScreen || bCreateScreen || IsMapOpen() || IsJournalOpen();
	if (TalkTime >= TalkLength || bDead || bScreen || IsFightNear() || IsStunned() || !TalkWith.IsValid() || !TalkWith->IsInRange(this) || (TalkTime > 0.25f && GetVelocity().SizeSquared() > FMath::Square(60.f)))
	{
		EndTalk();
	}
}

// ---------------------------------------------------------------------------
// Weight and impact
// ---------------------------------------------------------------------------

void APWPlayerCharacter::UpdateWind(float DeltaSeconds)
{
	// The air in the hero's ears: from a fast run up, sooner when off the ground.
	const float Speed = GetVelocity().Size();
	const float From = GetCharacterMovement()->IsMovingOnGround() ? 800.f : 500.f;
	const float Want = bDead ? 0.f : FMath::Pow(FMath::Clamp((Speed - From) / 1700.f, 0.f, 1.f), 0.8f);
	WindLoudness = FMath::FInterpTo(WindLoudness, Want, DeltaSeconds, Want > WindLoudness ? 4.f : 2.5f);
	if (WindLoudness < 0.02f && Want <= 0.f) { WindLoudness = 0.f; }
	if (!WindLoop && WindLoudness > 0.f) { WindLoop = PWSound::MakeLoop(this, TEXT("WindLoop"), nullptr); }
	PWSound::DriveLoop(WindLoop, TEXT("WindLoop"), WindLoudness, 0.8f + 0.5f * WindLoudness);
}

void APWPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	const bool bBig = GetCharacterMovement()->JumpZVelocity >= 1000.f;
	PWSound::Play(this, bBig ? TEXT("TakeOff") : TEXT("Swing"), GetActorLocation(), bBig ? 1.f : 0.5f, bBig ? 1.f : 0.8f);
}

float APWPlayerCharacter::GetRush() const
{
	return bDead ? 0.f : FMath::Clamp((GetVelocity().Size() - SprintSpeed - 50.f) / 900.f, 0.f, 1.f);
}

float APWPlayerCharacter::GetViewWidth() const
{
	return FollowCamera->FieldOfView;
}

FRotator APWPlayerCharacter::GetWantedLean(float DeltaSeconds, float& OutAboutMiddle)
{
	const float Facing = GetActorRotation().Yaw;
	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		TurnRate = FMath::FInterpTo(TurnRate, FMath::FindDeltaAngleDegrees(LastFacing, Facing) / DeltaSeconds, DeltaSeconds, 8.f);
	}
	LastFacing = Facing;
	OutAboutMiddle = IsFlying() ? 1.f : 0.f;
	if (bResting || IsStunned())
	{
		return FRotator::ZeroRotator;
	}
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector Speed = GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
	FRotator Want = FRotator::ZeroRotator;
	if (IsFlying())
	{
		const float Along = FMath::Clamp(Speed.X / FMath::Max(1.f, Move->MaxFlySpeed), -1.f, 1.f);
		Want.Pitch = -68.f * Along + 22.f * FMath::Clamp(Speed.Z / FMath::Max(1.f, Move->MaxFlySpeed), -1.f, 1.f) * FMath::Abs(Along);
		Want.Roll = FMath::Clamp(TurnRate * 0.14f, -32.f, 32.f) * FMath::Clamp(Speed.Size2D() / 600.f, 0.f, 1.f);
	}
	else if (Move->IsMovingOnGround())
	{
		const float Pace = Speed.Size2D() / 600.f;
		Want.Pitch = -3.f * FMath::Clamp(Pace - 1.f, 0.f, 1.f) - 12.f * GetRush();
		Want.Roll = FMath::Clamp(TurnRate * 0.02f * Pace, -1.f, 1.f) * FMath::Lerp(8.f, 18.f, GetRush());
	}
	// Powers are aimed from an upright body.
	const EPWHeroAnim Now = GetHeroAnimKind();
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const bool bBusy = Now != EPWHeroAnim::Fly && (Now != EPWHeroAnim::None || (Anim && Anim->IsAnyMontagePlaying()));
	return bBusy ? Want * 0.3f : Want;
}

FVector APWPlayerCharacter::GetModelDrift() const
{
	if (!IsFlying() || bDead || !GetWorld())
	{
		return FVector::ZeroVector;
	}
	// Hovering is never quite still.
	const float Still = 1.f - FMath::Clamp(GetVelocity().Size() / 400.f, 0.f, 1.f);
	return FVector(0.f, 0.f, 5.f * Still * FMath::Sin(GetWorld()->GetTimeSeconds() * 1.9f));
}

float APWPlayerCharacter::GetDustStride() const
{
	const float Speed = GetVelocity().Size2D();
	return Speed < 800.f ? 0.f : FMath::Lerp(210.f, 340.f, GetRush());
}

void APWPlayerCharacter::Landed(const FHitResult& Hit)
{
	const float Speed = -GetVelocity().Z;
	const int32 Before = HardLandings;
	Super::Landed(Hit);
	CameraDipSpeed -= FMath::Clamp(Speed * 0.22f, 0.f, 420.f) * FMath::Clamp(PWFeel::Get().Shake, 0.f, 1.f);
	if (HardLandings > Before && !bDead && !IsStunned() && GetVelocity().SizeSquared2D() < FMath::Square(250.f) && GetHeroAnimKind() == EPWHeroAnim::None)
	{
		if (UAnimSequence* Sequence = FindHeroAnim(TEXT("HardLanding")))
		{
			if (UAnimMontage* Montage = PlayHeroSequence(Sequence, 0.05f, 0.35f, 1, 0.75f, EPWHeroAnim::Gesture))
			{
				GetMesh()->GetAnimInstance()->Montage_SetPosition(Montage, 0.3f); // straight into the crouch
			}
		}
	}
}

void APWPlayerCharacter::UpdateCameraFeel(float DeltaSeconds)
{
	const FPWFeelSettings& Feel = PWFeel::Get();
	if (!bCracksWarm && GetCharacterMovement()->IsMovingOnGround())
	{
		bCracksWarm = true;
		PWFeel::WarmUp(this, GetActorLocation() + GetActorForwardVector() * 80.f);
	}
	DeltaSeconds = FMath::Min(DeltaSeconds, 0.05f);
	// The knees give on landing, and so does the view: a spring that settles without bouncing on.
	CameraDipSpeed += (-190.f * CameraDip - 21.f * CameraDipSpeed) * DeltaSeconds;
	CameraDip += CameraDipSpeed * DeltaSeconds;

	// Only sideways, up, down and tilting: the middle of the view never moves off what it was aimed at.
	const float Amp = FMath::Square(CameraShake) * FMath::Max(0.f, Feel.Shake);
	const float T = GetWorld() ? GetWorld()->GetTimeSeconds() * 22.f : 0.f;
	const float Kick = FMath::Square(CameraKick) * FMath::Max(0.f, Feel.Shake);
	const FVector Jolt(-34.f * Kick, FMath::PerlinNoise1D(T) * 26.f * Amp, FMath::PerlinNoise1D(T + 71.3f) * 26.f * Amp + CameraDip);
	FollowCamera->SetRelativeLocationAndRotation(Jolt, FRotator(0.f, 0.f, FMath::PerlinNoise1D(T * 0.8f + 33.7f) * 5.f * Amp));
	CameraShake = FMath::Max(0.f, CameraShake - 1.7f * DeltaSeconds);
	CameraKick = FMath::Max(0.f, CameraKick - 4.5f * DeltaSeconds);

	const float Rush = GetRush() * FMath::Max(0.f, Feel.SpeedView);
	CameraBaseView = FMath::FInterpTo(CameraBaseView, 90.f + 13.f * Rush, DeltaSeconds, 3.5f);
	FollowCamera->SetFieldOfView(CameraBaseView + 6.f * Kick);
	CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, 450.f + 60.f * Rush, DeltaSeconds, 3.f);
	FollowCamera->PostProcessSettings.MotionBlurAmount = 0.1f + 0.2f * Rush;

	// Anyone the camera is standing inside of is not drawn (their shadow stays): a giant between the camera and the hero
	// is otherwise a screen full of the inside of its back.
	CameraHideTime -= DeltaSeconds;
	if (CameraHideTime <= 0.f)
	{
		CameraHideTime = 0.1f;
		NumCameraHidden = 0;
		const FVector Eye = FollowCamera->GetComponentLocation();
		for (TActorIterator<APWCharacterBase> It(GetWorld()); It; ++It)
		{
			if (*It == this)
			{
				continue;
			}
			const UCapsuleComponent* Capsule = It->GetCapsuleComponent();
			const FVector Extent = It->GetMesh() ? It->GetMesh()->Bounds.BoxExtent : FVector::ZeroVector;
			// (The model of a big villain reaches well past its capsule; its bounds are generous, so only part of them counts.)
			const float Reach = FMath::Max(Capsule->GetScaledCapsuleRadius() + 45.f, 0.6f * FMath::Min(Extent.X, Extent.Y));
			const FVector Off = Eye - It->GetActorLocation();
			const bool bInside = Off.SizeSquared2D() < FMath::Square(Reach) && FMath::Abs(Off.Z) < FMath::Max(Capsule->GetScaledCapsuleHalfHeight(), Extent.Z) + 40.f;
			NumCameraHidden += bInside ? 1 : 0;
			TInlineComponentArray<UMeshComponent*> Meshes(*It);
			for (UMeshComponent* Part : Meshes)
			{
				if (Part->bRenderInMainPass == bInside)
				{
					Part->SetRenderInMainPass(!bInside);
					Part->SetRenderInDepthPass(!bInside);
				}
			}
		}
	}
}

void APWPlayerCharacter::SetSprinting(bool bEnable)
{
	bSprinting = bEnable && !bDead;
}

void APWPlayerCharacter::SetResting(bool bEnable)
{
	bEnable = bEnable && !bDead && !IsFlying() && !IsStunned();
	if (bEnable == bResting)
	{
		return;
	}
	bResting = bEnable;
	if (bResting)
	{
		bSprinting = false;
		QueuedPower = nullptr;
	}
}

void APWPlayerCharacter::OnToggleRest()
{
	if (!bResting && (IsFlying() || bDead))
	{
		return;
	}
	SetResting(!bResting);
}

void APWPlayerCharacter::OnDamaged(float Amount, AActor* DamageInstigator)
{
	Super::OnDamaged(Amount, DamageInstigator);
	if (Amount >= 0.5f)
	{
		EndTalk();
		SetResting(false);
	}
	if (!bDead && Amount >= GetMaxHealth() * 0.1f)
	{
		APWPowerVisual::PlayVoice(this, TEXT("HeroPainHeavy"), 2.f);
	}
	else if (!bDead && Amount >= GetMaxHealth() * 0.03f)
	{
		APWPowerVisual::PlayVoice(this, TEXT("HeroPain"), 3.f);
	}
}

float APWPlayerCharacter::GetPowerDamageScale(const UClass* AbilityClass) const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? PS->GetDamageScale(AbilityClass) : 1.f;
}

float APWPlayerCharacter::GetPowerAccuracyBonus(const UClass* AbilityClass) const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? PS->GetAccuracyBonus(AbilityClass) : 0.f;
}

float APWPlayerCharacter::GetPowerCostScale(const UClass* AbilityClass) const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? PS->GetCostScale(AbilityClass) * APWPlayerState::GetArchetypeEnduranceScale(PS->GetArchetype()) : 1.f;
}

float APWPlayerCharacter::GetPowerRechargeScale(const UClass* AbilityClass) const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? PS->GetRechargeScale(AbilityClass) * APWPlayerState::GetArchetypeRechargeScale(PS->GetArchetype()) : 1.f;
}

float APWPlayerCharacter::GetInnateResistance() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? APWPlayerState::GetArchetypeResistance(PS->GetArchetype()) : 0.f;
}

float APWPlayerCharacter::GetInnateDamageScale() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? APWPlayerState::GetArchetypeDamageScale(PS->GetArchetype()) : 1.f;
}

float APWPlayerCharacter::GetCriticalChance() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? APWPlayerState::GetArchetypeCritChance(PS->GetArchetype()) : 0.f;
}

float APWPlayerCharacter::GetControlDurationScale() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? APWPlayerState::GetArchetypeControlScale(PS->GetArchetype()) : 1.f;
}

bool APWPlayerCharacter::DrawsAggro() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS && APWPlayerState::GetArchetypeReflect(PS->GetArchetype()) > 0.f; // the Bulwark
}

float APWPlayerCharacter::GetReflectFraction() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? APWPlayerState::GetArchetypeReflect(PS->GetArchetype()) : 0.f;
}

void APWPlayerCharacter::OnCycleArchetype()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (!bInfoScreen && !bCreateScreen)
	{
		// In play, I is "who is that?": the Field File of whoever is selected. It never changes the target or an attack.
		APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>();
		if (Mode && !bDead && !bEnhanceScreen && !bMapScreen && !bJournalScreen) { Mode->InspectTarget(this); }
		return;
	}
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS || !(bInfoScreen || bCreateScreen) || bDead)
	{
		return;
	}
	const int32 Next = (PS->GetArchetype() + 1) % APWPlayerState::NumArchetypes;
	const int32 Cost = PS->GetArchetypeChangeCost();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Cost > 0 && Now > ArchetypeArmedUntil)
	{
		// Past level 1 a change costs influence: ask twice.
		ArchetypeArmedUntil = Now + 4.0;
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("Become a %s for %d influence? Press I again to confirm."), *APWPlayerState::GetArchetypeName(Next), Cost), FLinearColor(1.f, 0.85f, 0.2f), 4.f);
		}
		return;
	}
	ArchetypeArmedUntil = 0.0;
	PS->SetArchetype(Next);
}

void APWPlayerCharacter::UpdateSafeGround()
{
	const FVector Loc = GetActorLocation();
	// The insides of mission doors are far under the streets on purpose; the game mode looks after the hero down there.
	if (const APWGameMode* Doors = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		if (Doors->IsHeroInside())
		{
			return;
		}
	}
	// Below everything walkable in the level?
	const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	const ANavigationData* NavData = Nav ? Nav->GetDefaultNavDataInstance() : nullptr;
	bool bLost = NavData && NavData->GetBounds().IsValid && Loc.Z < NavData->GetBounds().Min.Z - 300.f;
	// Or underneath the terrain? (Looking up from the street never shows the terrain: it only has a top side.)
	if (!bLost)
	{
		FHitResult Above;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(SafeGround), false, this);
		if (GetWorld()->LineTraceSingleByObjectType(Above, Loc, Loc + FVector(0.f, 0.f, 20000.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			bLost = Above.GetActor() && Above.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape"));
		}
	}
	if (bLost)
	{
		if (bHasSafeGround)
		{
			GetCharacterMovement()->StopMovementImmediately();
			SetActorLocation(LastSafeGround + FVector(0.f, 0.f, 30.f), false, nullptr, ETeleportType::TeleportPhysics);
			if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
			{
				GM->ShowMessage(TEXT("You slipped under the street. Back on solid ground."), FLinearColor(1.f, 0.6f, 0.4f), 4.f);
			}
		}
		return;
	}
	if (GetCharacterMovement()->IsMovingOnGround())
	{
		LastSafeGround = Loc;
		bHasSafeGround = true;
	}
}

USkeletalMesh* APWPlayerCharacter::GetCostumeMesh(int32 Index)
{
	const TArray<FPWCostume>& Extra = UPWAssetSettings::Get()->Costumes;
	if (!Extra.IsValidIndex(Index - 1))
	{
		return nullptr;
	}
	// (A costume without a model of its own is the standard model in other colours.)
	USkeletalMesh* Own = Extra[Index - 1].Mesh.LoadSynchronous();
	return Own ? Own : UPWAssetSettings::Get()->Player.Mesh.LoadSynchronous();
}

void APWPlayerCharacter::ApplyCostume()
{
	if (AjaxVisual.IsValid()) { return; } // Keep the preview's Phase source skeleton fixed.
	const APWPlayerState* PS = GetPWPlayerState();
	USkeletalMesh* Standard = UPWAssetSettings::Get()->Player.Mesh.LoadSynchronous();
	if (!PS || !Standard || !GetMesh())
	{
		return; // placeholder cylinder: nothing to dress
	}
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	const FPWCostume* Look = Settings->Costumes.IsValidIndex(PS->GetCostume() - 1) ? &Settings->Costumes[PS->GetCostume() - 1] : nullptr;
	// A costume with a skeleton of its own brings its own way of standing, running and striking.
	USkeletalMesh* OwnModel = (Look && !Look->Body.IdleAnim.IsNull()) ? Look->Mesh.LoadSynchronous() : nullptr;
	if (OwnModel)
	{
		if (!bOwnBody || GetMesh()->GetSkeletalMeshAsset() != OwnModel)
		{
			StopHeroAnim(0.f);
			StopEmote();
			FPWCharacterVisual Body = Look->Body;
			Body.Mesh = Look->Mesh;
			Body.AnimClass.Reset();
			ApplyVisual(Body, FLinearColor(0.3f, 0.4f, 1.f));
			bOwnBody = true;
			if (UPWSimpleAnimInstance* Simple = GetSimpleAnim())
			{
				Simple->bPinToSpot = true; // its strikes are made to lunge: the game moves the hero, not the animation
			}
			OwnAirAnim = Cast<UAnimSequence>(Look->AirAnim.LoadSynchronous());
			OwnEmoteAnim = Cast<UAnimSequence>(Look->EmoteAnim.LoadSynchronous());
		}
		CostumePaintedParts = PWLook::Wear(GetMesh(), *Look, Look->Body.Scale);
		return;
	}
	if (bOwnBody)
	{
		// Back to the standard body: its pieces come off and the Player's animation returns.
		bOwnBody = false;
		OwnAirAnim = nullptr;
		OwnEmoteAnim = nullptr;
		PWLook::Wear(GetMesh(), FPWCostume(), 1.f);
		ApplyVisual(Settings->Player, FLinearColor(0.3f, 0.4f, 1.f));
	}
	USkeletalMesh* Wanted = GetCostumeMesh(PS->GetCostume());
	if (!Wanted)
	{
		Wanted = Standard;
	}
	if (GetMesh()->GetSkeletalMeshAsset() != Wanted)
	{
		GetMesh()->SetSkeletalMeshAsset(Wanted);
	}
	// Several costumes are one model in different colours.
	const TArray<FPWCostume>& Extra = UPWAssetSettings::Get()->Costumes;
	const int32 Index = PS->GetCostume() - 1;
	CostumePaintedParts = PWLook::Paint(GetMesh(), Extra.IsValidIndex(Index) ? Extra[Index].Colors : UPWAssetSettings::Get()->Player.Colors);
}

void APWPlayerCharacter::OnToggleInk()
{
	PWSound::Play2D(this, TEXT("Click"));
	APWCityLook* Look = APWCityLook::Get(this);
	if (!Look) { return; }
	if (Look->HasInk()) { Look->ToggleInk(); }
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(!Look->HasInk() ? TEXT("Comic ink is not installed") : Look->IsInkOn() ? TEXT("Comic ink: on") : TEXT("Comic ink: off"), FLinearColor(0.7f, 0.9f, 1.f), 3.f);
	}
}

void APWPlayerCharacter::OnCycleCityLook()
{
	PWSound::Play2D(this, TEXT("Click"));
	APWCityLook* Look = APWCityLook::Get(this);
	if (!Look || Look->GetNumLooks() < 2)
	{
		return;
	}
	Look->NextLook();
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(FString::Printf(TEXT("City look: %s  (%d of %d)"), *Look->GetLookName(Look->GetLook()), Look->GetLook() + 1, Look->GetNumLooks()), FLinearColor(0.7f, 0.9f, 1.f), 3.f);
	}
}

void APWPlayerCharacter::OnCycleCostume()
{
	PWSound::Play2D(this, TEXT("Click"));
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS || bDead || APWPlayerState::GetNumCostumes() < 2) // (works with the info screen closed too: that is where you can see the hero)
	{
		return;
	}
	PS->SetCostume((PS->GetCostume() + 1) % APWPlayerState::GetNumCostumes());
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(FString::Printf(TEXT("Costume: %s"), *APWPlayerState::GetCostumeName(PS->GetCostume())), FLinearColor(0.7f, 0.9f, 1.f), 3.f);
	}
}

void APWPlayerCharacter::OnCyclePowerSet()
{
	PWSound::Play2D(this, TEXT("Click"));
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS || !(bInfoScreen || bCreateScreen) || bDead)
	{
		return;
	}
	const int32 Next = (PS->GetPowerSet() + 1) % APWPlayerState::NumPowerSets;
	const int32 Lost = PS->GetNumSetPicks();
	const int32 Cost = PS->GetArchetypeChangeCost();
	const double Now = GetWorld()->GetTimeSeconds();
	if (Cost > 0 && Now > PowerSetArmedUntil)
	{
		// Past level 1 a change costs influence: ask twice.
		PowerSetArmedUntil = Now + 4.0;
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("Swap your starting powers for the %s set for %d influence?%s Press F5 again to confirm."), *APWPlayerState::GetPowerSetName(Next), Cost, Lost > 0 ? TEXT(" Your other powers of this set come back as new picks.") : TEXT("")), FLinearColor(1.f, 0.85f, 0.2f), 4.f);
		}
		return;
	}
	PowerSetArmedUntil = 0.0;
	PS->SetPowerSet(Next);
}

void APWPlayerCharacter::OnToggleEnhance()
{
	PWSound::Play2D(this, TEXT("Click"));
	bEnhanceScreen = !bEnhanceScreen;
	bInfoScreen = false;
	bMapScreen = false;
	bJournalScreen = false;
}

void APWPlayerCharacter::SetMapOpen(bool bOpen)
{
	bMapScreen = bOpen;
	if (bOpen)
	{
		bEnhanceScreen = false;
		bInfoScreen = false;
		bJournalScreen = false;
	}
}

void APWPlayerCharacter::SetJournalOpen(bool bOpen)
{
	bJournalScreen = bOpen;
	if (bOpen)
	{
		JournalPage = 0;
		bEnhanceScreen = false;
		bInfoScreen = false;
		bMapScreen = false;
	}
}

void APWPlayerCharacter::OnToggleJournal()
{
	PWSound::Play2D(this, TEXT("Click"));
	// Missions, then Zone Mastery, then shut.
	if (!bJournalScreen) { SetJournalOpen(true); }
	else if (JournalPage == 0) { JournalPage = 1; }
	else if (const APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>(); JournalPage == 1 && Mode && Mode->GetStoryStage() && Mode->GetStoryStage()->IsStarted()) { JournalPage = 2; }
	else if (JournalPage == 1 || JournalPage == 2) { JournalPage = 3; }
	// (The faction Field Files, then the files a zone's mastery asks for.)
	else if (JournalPage == 3) { JournalPage = 4; }
	else { SetJournalOpen(false); }
}

int32 APWPlayerCharacter::GetEmoteCount()
{
	return UPWAssetSettings::Get()->HeroEmotes.Num();
}

FString APWPlayerCharacter::GetEmoteName(int32 Index)
{
	static const TCHAR* const Names[] = { TEXT("Talk to the hand"), TEXT("Give me a break"), TEXT("Headphones"), TEXT("No, no, no") };
	return Index >= 0 && Index < UE_ARRAY_COUNT(Names) ? Names[Index] : FString::Printf(TEXT("Emote %d"), Index + 1);
}

bool APWPlayerCharacter::IsEmoting() const
{
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	return Anim && EmoteMontage && Anim->Montage_IsPlaying(EmoteMontage);
}

void APWPlayerCharacter::StopEmote()
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && EmoteMontage && Anim->Montage_IsPlaying(EmoteMontage))
	{
		Anim->Montage_Stop(0.2f, EmoteMontage);
	}
	EmoteMontage = nullptr;
}

bool APWPlayerCharacter::PlayEmote(int32 Index)
{
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || bDead || IsStunned() || !Settings->HeroEmotes.IsValidIndex(Index) || GetCharacterMovement()->IsFalling())
	{
		return false;
	}
	if (bUseSimpleAnim)
	{
		// (The emotes are made for the standard body: another body has one gesture of its own.)
		UPWSimpleAnimInstance* Simple = GetSimpleAnim();
		if (!Simple || !OwnEmoteAnim)
		{
			return false;
		}
		SetResting(false);
		return Simple->PlayAction(OwnEmoteAnim, 1, 0.2f, 0.25f);
	}
	UAnimSequence* Gesture = Settings->HeroEmotes[Index].LoadSynchronous();
	if (!Gesture)
	{
		return false;
	}
	SetResting(false);
	EmoteMontage = Anim->PlaySlotAnimationAsDynamicMontage(Gesture, GetPowerSlot(), 0.25f, 0.25f, 1.f, 1);
	return EmoteMontage != nullptr;
}

// ---------------------------------------------------------------------------
// The hero's own animations
// ---------------------------------------------------------------------------

FName APWPlayerCharacter::GetPowerSlot() const
{
	if (CachedPowerSlot.IsNone())
	{
		// Where the power animations play: whatever slot the pack's montages were authored for.
		CachedPowerSlot = TEXT("DefaultSlot");
		for (const TPair<FName, TSoftObjectPtr<UAnimMontage>>& Pair : UPWAssetSettings::Get()->PowerMontages)
		{
			const UAnimMontage* Known = Pair.Value.LoadSynchronous();
			if (Known && Known->SlotAnimTracks.Num() > 0 && Known->GetSkeleton() && GetMesh() && GetMesh()->GetSkeletalMeshAsset() && Known->GetSkeleton() == GetMesh()->GetSkeletalMeshAsset()->GetSkeleton())
			{
				CachedPowerSlot = Known->SlotAnimTracks[0].SlotName;
				break;
			}
		}
	}
	return CachedPowerSlot;
}

bool APWPlayerCharacter::HasFullBodyCurve(const UAnimSequence* Sequence)
{
	return Sequence && Sequence->HasCurveData(TEXT("FullBody"), false);
}

UAnimSequence* APWPlayerCharacter::FindHeroAnim(FName Key) const
{
	const TSoftObjectPtr<UAnimSequence>* Entry = UPWAssetSettings::Get()->HeroAnims.Find(Key);
	UAnimSequence* Sequence = (Entry && !Entry->IsNull()) ? Entry->LoadSynchronous() : nullptr;
	return (Sequence && !Sequence->IsValidAdditive()) ? Sequence : nullptr;
}

bool APWPlayerCharacter::HasPowerAnimation(FName Key) const
{
	return !GetPowerAnimationName(Key).IsNone();
}

FName APWPlayerCharacter::GetPowerAnimationName(FName Key) const
{
	if (const UAnimSequence* Own = FindHeroAnim(Key))
	{
		return Own->GetFName();
	}
	const TSoftObjectPtr<UAnimMontage>* Entry = UPWAssetSettings::Get()->PowerMontages.Find(Key);
	const UAnimMontage* Montage = (Entry && !Entry->IsNull()) ? Entry->LoadSynchronous() : nullptr;
	return Montage ? Montage->GetFName() : NAME_None;
}

UAnimMontage* APWPlayerCharacter::PlayHeroSequence(UAnimSequence* Sequence, float BlendIn, float BlendOut, int32 Loops, float MaxSeconds, EPWHeroAnim Kind, float StartAt)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Sequence || Sequence->IsValidAdditive() || bUseSimpleAnim)
	{
		return nullptr;
	}
	UAnimMontage* Montage = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, GetPowerSlot(), BlendIn, BlendOut, 1.f, FMath::Max(1, Loops), -1.f, StartAt);
	if (!Montage)
	{
		return nullptr;
	}
	HeroAnimMontage = Montage;
	HeroAnimKind = Kind;
	HeroAnimName = Sequence->GetFName();
	GetWorldTimerManager().ClearTimer(HeroAnimTimer);
	if (MaxSeconds > 0.f && Sequence->GetPlayLength() * FMath::Max(1, Loops) > MaxSeconds + 0.1f)
	{
		// Long flourishes are cut short so the hero is never stuck in one.
		TWeakObjectPtr<UAnimMontage> WeakMontage(Montage);
		GetWorldTimerManager().SetTimer(HeroAnimTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakMontage]()
		{
			UAnimInstance* Now = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
			if (Now && WeakMontage.IsValid() && !bDead && Now->Montage_IsPlaying(WeakMontage.Get()))
			{
				Now->Montage_Stop(0.3f, WeakMontage.Get());
			}
		}), MaxSeconds, false);
	}
	return Montage;
}

void APWPlayerCharacter::StopHeroAnim(float BlendOut)
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && HeroAnimMontage && Anim->Montage_IsPlaying(HeroAnimMontage))
	{
		Anim->Montage_Stop(BlendOut, HeroAnimMontage);
	}
	GetWorldTimerManager().ClearTimer(HeroAnimTimer);
}

EPWHeroAnim APWPlayerCharacter::GetHeroAnimKind() const
{
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	return (Anim && HeroAnimMontage && Anim->Montage_IsActive(HeroAnimMontage)) ? HeroAnimKind : EPWHeroAnim::None;
}

FName APWPlayerCharacter::GetHeroAnimPlaying() const
{
	return GetHeroAnimKind() != EPWHeroAnim::None ? HeroAnimName : FName();
}

void APWPlayerCharacter::PlayMontageByKey(FName Key)
{
	if (!bDead && !bUseSimpleAnim)
	{
		if (UAnimSequence* Own = FindHeroAnim(Key))
		{
			StopEmote();
			// The Arclight blasts leave at once, so their wind-up is skipped: the hand comes up with the shot, not after it.
			static const TMap<FName, float> Starts = { { TEXT("ArcBolt"), 0.13f }, { TEXT("ArcCannon"), 0.2f }, { TEXT("Starburst"), 0.18f }, { TEXT("ArcWave"), 0.25f }, { TEXT("Longshot"), 0.15f }, { TEXT("Daybreak"), 0.15f } };
			const float StartAt = FMath::Min(Starts.FindRef(Key), Own->GetPlayLength() * 0.4f);
			if (PlayHeroSequence(Own, StartAt > 0.f ? 0.05f : 0.1f, 0.22f, 1, 1.8f, EPWHeroAnim::Cast, StartAt))
			{
				return;
			}
		}
		// One of the pack's own montages: whatever of ours was playing gives way to it.
		HeroAnimKind = EPWHeroAnim::None;
		GetWorldTimerManager().ClearTimer(HeroAnimTimer);
	}
	Super::PlayMontageByKey(Key);
}

bool APWPlayerCharacter::PlayGesture(FName Key, float MaxSeconds, bool bEvenOverMontage)
{
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || bDead || IsStunned() || IsFlying() || GetCharacterMovement()->IsFalling() || (!bEvenOverMontage && Anim->IsAnyMontagePlaying()))
	{
		return false;
	}
	UAnimSequence* Sequence = FindHeroAnim(Key);
	return Sequence && PlayHeroSequence(Sequence, 0.2f, 0.3f, 1, MaxSeconds, EPWHeroAnim::Gesture) != nullptr;
}

void APWPlayerCharacter::PlayHitReaction(const AActor* From)
{
	Super::PlayHitReaction(From);
	const UWorld* World = GetWorld();
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !World || bDead || bUseSimpleAnim || IsStunned() || World->GetTimeSeconds() - LastHeroFlinch < 0.6)
	{
		return;
	}
	// A flinch never cuts a cast, a knock-back or one of the pack's attack montages short.
	const EPWHeroAnim Now = GetHeroAnimKind();
	if (Now == EPWHeroAnim::Cast || Now == EPWHeroAnim::Knock || Now == EPWHeroAnim::Death || (Now == EPWHeroAnim::None && Anim->IsAnyMontagePlaying() && !IsEmoting()))
	{
		return;
	}
	static const FName Keys[] = { TEXT("HitFront"), TEXT("HitBack"), TEXT("HitLeft"), TEXT("HitRight") };
	UAnimSequence* Sequence = FindHeroAnim(Keys[FMath::Clamp(GetHitSide(From), 0, 3)]);
	Sequence = Sequence ? Sequence : FindHeroAnim(Keys[0]);
	if (!Sequence || (HasFullBodyCurve(Sequence) && GetVelocity().SizeSquared2D() > FMath::Square(60.f)))
	{
		return; // (a whole-body flinch would freeze the legs of a running hero)
	}
	if (PlayHeroSequence(Sequence, 0.06f, 0.2f, 1, 0.3f, EPWHeroAnim::Flinch))
	{
		LastHeroFlinch = World->GetTimeSeconds();
		EmoteMontage = nullptr;
	}
}

void APWPlayerCharacter::OnKnockedBack(float Strength, float UpStrength)
{
	Super::OnKnockedBack(Strength, UpStrength);
	if (bDead || bUseSimpleAnim || (UpStrength < 200.f && Strength < 500.f))
	{
		return;
	}
	if (UAnimSequence* Sequence = FindHeroAnim(TEXT("Knock")))
	{
		StopEmote();
		PlayHeroSequence(Sequence, 0.08f, 0.3f, 1, 1.5f, EPWHeroAnim::Knock);
	}
}

bool APWPlayerCharacter::PlayDeathAnimation()
{
	UAnimSequence* Sequence = bDiedOnGround ? FindHeroAnim(TEXT("Death")) : nullptr;
	UAnimMontage* Montage = Sequence ? PlayHeroSequence(Sequence, 0.1f, 0.f, 1, 0.f, EPWHeroAnim::Death) : nullptr;
	if (Montage)
	{
		Montage->bEnableAutoBlendOut = false; // stays down
	}
	return Montage != nullptr;
}

void APWPlayerCharacter::UpdateHeroAnimation()
{
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || bDead || bUseSimpleAnim)
	{
		return;
	}
	if (!QueuedGesture.IsNone())
	{
		if (GetWorld()->GetTimeSeconds() > QueuedGestureUntil || PlayGesture(QueuedGesture, 3.f, true))
		{
			QueuedGesture = NAME_None;
		}
	}
	// Held or asleep: the stun loop for as long as it lasts.
	const EPWHeroAnim Now = GetHeroAnimKind();
	if (IsStunned())
	{
		if (Now != EPWHeroAnim::Stun && Now != EPWHeroAnim::Knock)
		{
			if (UAnimSequence* Sequence = FindHeroAnim(TEXT("Stun")))
			{
				StopEmote();
				PlayHeroSequence(Sequence, 0.15f, 0.25f, 999, 0.f, EPWHeroAnim::Stun);
			}
		}
	}
	else if (Now == EPWHeroAnim::Stun)
	{
		StopHeroAnim(0.25f);
	}

	// At speed through the air: stretched out, one arm leading. Powers, flinches and knock-backs take over whenever they come.
	const bool bFast = IsFlying() && !IsStunned() && GetVelocity().Size2D() > (Now == EPWHeroAnim::Fly ? 350.f : 700.f);
	if (Now == EPWHeroAnim::Fly)
	{
		if (bFast)
		{
			// One held moment of the animation, eased to and fro so that she is never a statue.
			Anim->Montage_SetPosition(HeroAnimMontage, FlyPoseTime + 0.05f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.3f));
		}
		else
		{
			StopHeroAnim(0.3f);
		}
	}
	else if (bFast && Now == EPWHeroAnim::None && !Anim->IsAnyMontagePlaying())
	{
		if (UAnimMontage* Montage = PlayHeroSequence(FindHeroAnim(TEXT("FlyPose")), 0.3f, 0.3f, 1, 0.f, EPWHeroAnim::Fly))
		{
			Montage->bEnableAutoBlendOut = false;
			Anim->Montage_SetPosition(Montage, FlyPoseTime);
			Anim->Montage_SetPlayRate(Montage, 0.001f);
		}
	}
}

void APWPlayerCharacter::OnEmote()
{
	if (IsEnhanceScreenOpen())
	{
		UseInspirationKey(5); // the shop's sixth item
		return;
	}
	const int32 Count = GetEmoteCount();
	if (Count <= 0)
	{
		return;
	}
	const int32 Index = NextEmote % Count;
	if (PlayEmote(Index))
	{
		NextEmote = Index + 1;
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("Emote: %s   (J for the next one)"), *GetEmoteName(Index)), FLinearColor(0.8f, 0.8f, 1.f), 2.5f);
		}
	}
}

void APWPlayerCharacter::OnToggleMap()
{
	PWSound::Play2D(this, TEXT("Click"));
	SetMapOpen(!bMapScreen);
}

void APWPlayerCharacter::OnToggleAutoAttack()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (IsEnhanceScreenOpen())
	{
		UseInspirationKey(4); // the shop's fifth item
		return;
	}
	bAutoAttack = !bAutoAttack;
	const APWPlayerState* PS = GetPWPlayerState();
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		const FString Name = (PS && PS->GetPowers().Num() > 0) ? PS->GetPowers()[0]->GetDefaultObject<UPWGameplayAbility>()->PowerName.ToString() : FString(TEXT("your first power"));
		GM->ShowMessage(bAutoAttack
			? FString::Printf(TEXT("Auto-attack on: %s fires by itself at your selected target."), *Name)
			: FString(TEXT("Auto-attack off.")), FLinearColor(0.6f, 1.f, 0.6f), 3.f);
	}
}

void APWPlayerCharacter::OnConfirm()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (!bCreateScreen)
	{
		// On the journal, Enter takes a street job off the police band.
		APWGameMode* Band = IsJournalOpen() ? GetWorld()->GetAuthGameMode<APWGameMode>() : nullptr;
		if (Band && Band->StartPoliceBandJob())
		{
			SetJournalOpen(false);
		}
		return;
	}
	bCreateScreen = false;
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->ShowMessage(TEXT("Good luck out there, hero. H shows the controls."), FLinearColor(0.7f, 0.9f, 1.f), 5.f);
	}
}

void APWPlayerCharacter::OnToggleInfo()
{
	PWSound::Play2D(this, TEXT("Click"));
	bCreateScreen = false;
	bInfoScreen = !bInfoScreen;
	bEnhanceScreen = false;
	bMapScreen = false;
	bJournalScreen = false;
}

void APWPlayerCharacter::ForgetPowers(const TArray<TSubclassOf<UPWGameplayAbility>>& Removed)
{
	for (const TSubclassOf<UPWGameplayAbility>& Power : Removed)
	{
		if (!Power || !AbilitySystem)
		{
			continue;
		}
		if (IsPowerActive(Power))
		{
			TryActivatePower(Power); // a toggle: switch it off
		}
		if (const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromClass(Power))
		{
			AbilitySystem->CancelAbilityHandle(Spec->Handle);
			AbilitySystem->ClearAbility(Spec->Handle);
		}
		if (QueuedPower == Power)
		{
			QueuedPower = nullptr;
		}
	}
	ActiveTray = 0;
	EnhanceSelection = 0;
}

void APWPlayerCharacter::OnRespec()
{
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS || !bEnhanceScreen || bDead)
	{
		return;
	}
	// Two presses, so a slip of the finger does not cost a build.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now > RespecArmedUntil)
	{
		RespecArmedUntil = Now + 4.0;
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
		{
			GM->ShowMessage(FString::Printf(TEXT("Respec for %d influence? Press K again to confirm."), PS->GetRespecCost()), FLinearColor(1.f, 0.85f, 0.2f), 4.f);
		}
		return;
	}
	RespecArmedUntil = 0.0;
	PS->Respec();
}

void APWPlayerCharacter::OnCycleTitle()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (APWPlayerState* PS = GetPWPlayerState())
	{
		PS->CycleTitle();
	}
}

void APWPlayerCharacter::OnCycleNotoriety()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (APWPlayerState* PS = GetPWPlayerState())
	{
		PS->SetNotoriety((PS->GetNotoriety() + 1) % APWPlayerState::NumNotorietyLevels);
	}
}

void APWPlayerCharacter::UseChoiceKey(int32 ChoiceIndex)
{
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS)
	{
		return;
	}
	if (bEnhanceScreen)
	{
		if (PS->GetPowers().IsValidIndex(EnhanceSelection) && ChoiceIndex <= static_cast<int32>(EPWEnhancement::Accuracy))
		{
			PS->BuyEnhancement(PS->GetPowers()[EnhanceSelection], static_cast<EPWEnhancement>(ChoiceIndex));
		}
		return;
	}
	PS->ChoosePower(ChoiceIndex);
}

void APWPlayerCharacter::UsePowerSlot(int32 SlotIndex)
{
	const APWPlayerState* PS = GetPWPlayerState();
	if (!PS || !PS->GetPowers().IsValidIndex(SlotIndex) || bDead)
	{
		return;
	}
	if (bEnhanceScreen)
	{
		EnhanceSelection = SlotIndex; // the screen borrows the number keys
		return;
	}
	SetResting(false);
	const TSubclassOf<UPWGameplayAbility> Power = PS->GetPowers()[SlotIndex];

	// Attacking the enemy under the crosshair makes it your target, so follow-up powers stay on it.
	if (!GetCurrentTarget())
	{
		SetCurrentTarget(GetAimedEnemy());
	}

	// Still recharging, or another power is charging up: queue it (press again to cancel).
	if (GetCooldownRemaining(Power) > 0.f || IsCharging())
	{
		QueuedPower = (QueuedPower == Power) ? nullptr : Power;
		return;
	}
	QueuedPower = nullptr;
	TryActivatePower(Power);
}

void APWPlayerCharacter::OnToggleSprint()
{
	PWSound::Play2D(this, TEXT("Click"));
	SetSprinting(!bSprinting);
}

void APWPlayerCharacter::OnUseInspiration(int32 Slot)
{
	UseInspirationKey(Slot);
}

void APWPlayerCharacter::UseInspirationKey(int32 Slot)
{
	APWPlayerState* PS = GetPWPlayerState();
	if (!PS)
	{
		return;
	}
	if (IsEnhanceScreenOpen())
	{
		// (Z X V B, then G and J: the shop sells six and the tray only has four keys.)
		static const EPWInspiration ForSale[] = { EPWInspiration::SecondWind, EPWInspiration::ClearMind, EPWInspiration::Surge, EPWInspiration::BreakFree,
			EPWInspiration::LuckyBreak, EPWInspiration::IronHide };
		if (Slot >= 0 && Slot < UE_ARRAY_COUNT(ForSale))
		{
			PS->BuyInspiration(ForSale[Slot]);
		}
		return;
	}
	PS->UseInspiration(Slot);
}

void APWPlayerCharacter::OnUseTempPower()
{
	APWPlayerState* PS = GetPWPlayerState();
	if (PS && !bDead && PS->UseTempPower())
	{
		SetResting(false);
	}
}

void APWPlayerCharacter::OnNextTarget()
{
	if (!bDead)
	{
		PWSound::Play2D(this, TEXT("Click"), 0.7f, 1.3f);
		TargetNearest();
	}
}

void APWPlayerCharacter::OnCycleTarget()
{
	if (!bDead)
	{
		PWSound::Play2D(this, TEXT("Click"), 0.7f, 1.3f);
		CycleTarget();
	}
}

void APWPlayerCharacter::OnSelectTarget()
{
	// Click an enemy under the crosshair to select it. Clicking empty space keeps the current target.
	if (APWCharacterBase* Enemy = GetAimedEnemy())
	{
		SetCurrentTarget(Enemy);
	}
}

APWCharacterBase* APWPlayerCharacter::GetAimedEnemy() const
{
	APWCharacterBase* Enemy = nullptr;
	TraceAim(Enemy);
	return Enemy;
}

void APWPlayerCharacter::HandleDeath(AActor* Killer)
{
	bDiedOnGround = !bDead && GetCharacterMovement()->IsMovingOnGround();
	GetWorldTimerManager().ClearTimer(HeroAnimTimer);
	Super::HandleDeath(Killer);
	bResting = false;
	QueuedPower = nullptr;
	APWPowerVisual::PlayVoice(this, TEXT("HeroDeath"));

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->OnPlayerDied(this);
	}
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

namespace
{
	UInputAction* MakeAction(UObject* Outer, const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(Outer, Name);
		Action->ValueType = Type;
		return Action;
	}
}

void APWPlayerCharacter::BuildInput()
{
	InputContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Hero"));

	MoveAction = MakeAction(this, TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(this, TEXT("IA_Look"), EInputActionValueType::Axis2D);
	AscendAction = MakeAction(this, TEXT("IA_Ascend"), EInputActionValueType::Boolean);
	DescendAction = MakeAction(this, TEXT("IA_Descend"), EInputActionValueType::Boolean);
	FlightAction = MakeAction(this, TEXT("IA_Flight"), EInputActionValueType::Boolean);
	InteractAction = MakeAction(this, TEXT("IA_Interact"), EInputActionValueType::Boolean);
	HelpAction = MakeAction(this, TEXT("IA_Help"), EInputActionValueType::Boolean);
	NextTargetAction = MakeAction(this, TEXT("IA_NextTarget"), EInputActionValueType::Boolean);
	CycleTargetAction = MakeAction(this, TEXT("IA_CycleTarget"), EInputActionValueType::Boolean);
	SelectTargetAction = MakeAction(this, TEXT("IA_SelectTarget"), EInputActionValueType::Boolean);
	NewHeroAction = MakeAction(this, TEXT("IA_NewHero"), EInputActionValueType::Boolean);

	// WASD -> Axis2D (X = right, Y = forward), same layout as the UE template.
	InputContext->MapKey(MoveAction, EKeys::D);
	{
		FEnhancedActionKeyMapping& Map = InputContext->MapKey(MoveAction, EKeys::A);
		Map.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	{
		FEnhancedActionKeyMapping& Map = InputContext->MapKey(MoveAction, EKeys::W);
		Map.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
	}
	{
		FEnhancedActionKeyMapping& Map = InputContext->MapKey(MoveAction, EKeys::S);
		Map.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(this));
		Map.Modifiers.Add(NewObject<UInputModifierNegate>(this));
	}
	{
		FEnhancedActionKeyMapping& Map = InputContext->MapKey(LookAction, EKeys::Mouse2D);
		UInputModifierNegate* InvertY = NewObject<UInputModifierNegate>(this);
		InvertY->bX = false;
		InvertY->bY = true;
		InvertY->bZ = false;
		Map.Modifiers.Add(InvertY);
	}

	InputContext->MapKey(AscendAction, EKeys::SpaceBar);
	InputContext->MapKey(DescendAction, EKeys::C);
	InputContext->MapKey(DescendAction, EKeys::LeftControl);
	InputContext->MapKey(FlightAction, EKeys::F);
	InputContext->MapKey(InteractAction, EKeys::E);
	InputContext->MapKey(HelpAction, EKeys::H);
	AutoAttackAction = MakeAction(this, TEXT("IA_AutoAttack"), EInputActionValueType::Boolean);
	InputContext->MapKey(AutoAttackAction, EKeys::G);
	InfoAction = MakeAction(this, TEXT("IA_Info"), EInputActionValueType::Boolean);
	InputContext->MapKey(InfoAction, EKeys::P);
	TitleAction = MakeAction(this, TEXT("IA_Title"), EInputActionValueType::Boolean);
	InputContext->MapKey(TitleAction, EKeys::U);
	ArchetypeAction = MakeAction(this, TEXT("IA_Archetype"), EInputActionValueType::Boolean);
	InputContext->MapKey(ArchetypeAction, EKeys::I);
	PowerSetAction = MakeAction(this, TEXT("IA_PowerSet"), EInputActionValueType::Boolean);
	InputContext->MapKey(PowerSetAction, EKeys::F5);
	ConfirmAction = MakeAction(this, TEXT("IA_Confirm"), EInputActionValueType::Boolean);
	InputContext->MapKey(ConfirmAction, EKeys::Enter);
	CostumeAction = MakeAction(this, TEXT("IA_Costume"), EInputActionValueType::Boolean);
	InputContext->MapKey(CostumeAction, EKeys::F6);
	CityLookAction = MakeAction(this, TEXT("IA_CityLook"), EInputActionValueType::Boolean);
	InputContext->MapKey(CityLookAction, EKeys::F8);
	InkAction = MakeAction(this, TEXT("IA_Ink"), EInputActionValueType::Boolean);
	InputContext->MapKey(InkAction, EKeys::F7);
	RespecAction = MakeAction(this, TEXT("IA_Respec"), EInputActionValueType::Boolean);
	InputContext->MapKey(RespecAction, EKeys::K);
	NotorietyAction = MakeAction(this, TEXT("IA_Notoriety"), EInputActionValueType::Boolean);
	InputContext->MapKey(NotorietyAction, EKeys::O);
	EnhanceAction = MakeAction(this, TEXT("IA_Enhance"), EInputActionValueType::Boolean);
	InputContext->MapKey(EnhanceAction, EKeys::N);
	JournalAction = MakeAction(this, TEXT("IA_Journal"), EInputActionValueType::Boolean);
	InputContext->MapKey(JournalAction, EKeys::L);
	EmoteAction = MakeAction(this, TEXT("IA_Emote"), EInputActionValueType::Boolean);
	InputContext->MapKey(EmoteAction, EKeys::J);
	MapAction = MakeAction(this, TEXT("IA_Map"), EInputActionValueType::Boolean);
	InputContext->MapKey(MapAction, EKeys::M);
	CycleTravelAction = MakeAction(this, TEXT("IA_CycleTravel"), EInputActionValueType::Boolean);
	InputContext->MapKey(CycleTravelAction, EKeys::T);
	SwapTrayAction = MakeAction(this, TEXT("IA_SwapTray"), EInputActionValueType::Boolean);
	InputContext->MapKey(SwapTrayAction, EKeys::Y);
	// (Not the backtick as well: in a development build that key opens Unreal's console.)
	RestAction = MakeAction(this, TEXT("IA_Rest"), EInputActionValueType::Boolean);
	InputContext->MapKey(RestAction, EKeys::R);
	TempPowerAction = MakeAction(this, TEXT("IA_TempPower"), EInputActionValueType::Boolean);
	InputContext->MapKey(TempPowerAction, EKeys::Q);
	SprintAction = MakeAction(this, TEXT("IA_Sprint"), EInputActionValueType::Boolean);
	InputContext->MapKey(SprintAction, EKeys::LeftShift);
	const FKey InspirationKeys[] = { EKeys::Z, EKeys::X, EKeys::V, EKeys::B };
	InspirationActions.Reset();
	for (int32 i = 0; i < UE_ARRAY_COUNT(InspirationKeys); ++i)
	{
		UInputAction* Action = MakeAction(this, *FString::Printf(TEXT("IA_Inspiration%d"), i + 1), EInputActionValueType::Boolean);
		InputContext->MapKey(Action, InspirationKeys[i]);
		InspirationActions.Add(Action);
	}
	InputContext->MapKey(NextTargetAction, EKeys::Tab);
	// (The key left of 1. Unreal's own console is moved off it in DefaultInput.ini.)
	InputContext->MapKey(CycleTargetAction, EKeys::Tilde);
	InputContext->MapKey(SelectTargetAction, EKeys::LeftMouseButton);
	InputContext->MapKey(NewHeroAction, EKeys::F10);

	const FKey PowerKeys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	PowerActions.Reset();
	for (int32 i = 0; i < UE_ARRAY_COUNT(PowerKeys); ++i)
	{
		UInputAction* Action = MakeAction(this, *FString::Printf(TEXT("IA_Power%d"), i + 1), EInputActionValueType::Boolean);
		InputContext->MapKey(Action, PowerKeys[i]);
		PowerActions.Add(Action);
	}

	const FKey ChoiceKeys[] = { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4 }; // (F4: the fourth enhancement type)
	ChoiceActions.Reset();
	for (int32 i = 0; i < UE_ARRAY_COUNT(ChoiceKeys); ++i)
	{
		UInputAction* Action = MakeAction(this, *FString::Printf(TEXT("IA_Choice%d"), i + 1), EInputActionValueType::Boolean);
		InputContext->MapKey(Action, ChoiceKeys[i]);
		ChoiceActions.Add(Action);
	}
}

void APWPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	BuildInput();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->ClearAllMappings();
			Subsystem->AddMappingContext(InputContext, 0);
		}
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogParagonWorld, Error, TEXT("Input component is not an EnhancedInputComponent. Check Config/DefaultInput.ini."));
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APWPlayerCharacter::OnMove);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &APWPlayerCharacter::OnLook);
	Input->BindAction(AscendAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnAscendStarted);
	Input->BindAction(AscendAction, ETriggerEvent::Triggered, this, &APWPlayerCharacter::OnAscendHeld);
	Input->BindAction(AscendAction, ETriggerEvent::Completed, this, &APWPlayerCharacter::OnAscendReleased);
	Input->BindAction(DescendAction, ETriggerEvent::Triggered, this, &APWPlayerCharacter::OnDescendHeld);
	Input->BindAction(FlightAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleFlight);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnInteract);
	Input->BindAction(HelpAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleHelp);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleSprint);
	Input->BindAction(RestAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleRest);
	Input->BindAction(TempPowerAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnUseTempPower);
	Input->BindAction(CycleTravelAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleTravel);
	Input->BindAction(SwapTrayAction, ETriggerEvent::Started, this, &APWPlayerCharacter::SwapTray);
	Input->BindAction(EnhanceAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleEnhance);
	Input->BindAction(MapAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleMap);
	Input->BindAction(EmoteAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnEmote);
	Input->BindAction(JournalAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleJournal);
	Input->BindAction(InfoAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleInfo);
	Input->BindAction(AutoAttackAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleAutoAttack);
	Input->BindAction(NotorietyAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleNotoriety);
	Input->BindAction(TitleAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleTitle);
	Input->BindAction(RespecAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnRespec);
	Input->BindAction(ArchetypeAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleArchetype);
	Input->BindAction(PowerSetAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCyclePowerSet);
	Input->BindAction(CostumeAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleCostume);
	Input->BindAction(CityLookAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleCityLook);
	Input->BindAction(InkAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnToggleInk);
	Input->BindAction(ConfirmAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnConfirm);
	for (int32 i = 0; i < InspirationActions.Num(); ++i)
	{
		Input->BindAction(InspirationActions[i], ETriggerEvent::Started, this, &APWPlayerCharacter::OnUseInspiration, i);
	}
	Input->BindAction(NextTargetAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnNextTarget);
	Input->BindAction(CycleTargetAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnCycleTarget);
	Input->BindAction(SelectTargetAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnSelectTarget);
	Input->BindAction(NewHeroAction, ETriggerEvent::Started, this, &APWPlayerCharacter::OnNewHero);

	for (int32 i = 0; i < PowerActions.Num(); ++i)
	{
		Input->BindAction(PowerActions[i], ETriggerEvent::Started, this, &APWPlayerCharacter::OnPowerSlot, i);
	}
	for (int32 i = 0; i < ChoiceActions.Num(); ++i)
	{
		Input->BindAction(ChoiceActions[i], ETriggerEvent::Started, this, &APWPlayerCharacter::OnChoosePower, i);
	}
}

void APWPlayerCharacter::OnMove(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (!Controller || bDead)
	{
		return;
	}
	if (IsStunned())
	{
		return; // held
	}
	if (EmoteMontage && Axis.SizeSquared() > 0.04f)
	{
		StopEmote(); // walking off ends the gesture
	}
	if (Axis.SizeSquared() > 0.04f && GetHeroAnimKind() == EPWHeroAnim::Gesture)
	{
		StopHeroAnim(0.2f);
	}
	if (!Axis.IsNearlyZero(0.2f))
	{
		EndTalk();
		SetResting(false);
	}
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix Matrix(YawRotation);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Matrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void APWPlayerCharacter::OnLook(const FInputActionValue& Value)
{
	if (bTalking) { return; } // or the view would come back pointing somewhere else
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void APWPlayerCharacter::OnAscendStarted()
{
	EndTalk();
	if (!IsFlying() && !bDead)
	{
		Jump();
	}
}

void APWPlayerCharacter::OnAscendHeld()
{
	if (IsFlying())
	{
		AddMovementInput(FVector::UpVector, 1.f);
	}
}

void APWPlayerCharacter::OnAscendReleased()
{
	StopJumping();
}

void APWPlayerCharacter::OnDescendHeld()
{
	if (IsFlying())
	{
		AddMovementInput(FVector::UpVector, -1.f);
	}
}

void APWPlayerCharacter::OnPowerSlot(int32 SlotIndex)
{
	// While a story's choices are up, the number keys answer it.
	if (APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>(); Mode && !bDead && Mode->StoryChoice(SlotIndex))
	{
		PWSound::Play2D(this, TEXT("Click"));
		return;
	}
	EndTalk();
	UsePowerSlot(SlotIndex + ActiveTray * TraySize);
}

int32 APWPlayerCharacter::GetTrayCount() const
{
	const APWPlayerState* PS = GetPWPlayerState();
	return PS ? FMath::Max(1, FMath::DivideAndRoundUp(PS->GetPowers().Num(), TraySize)) : 1;
}

void APWPlayerCharacter::SwapTray()
{
	PWSound::Play2D(this, TEXT("Click"));
	ActiveTray = (ActiveTray + 1) % GetTrayCount();
	if (bEnhanceScreen)
	{
		EnhanceSelection = ActiveTray * TraySize; // the screen lists the tray the number keys drive
	}
}

void APWPlayerCharacter::OnToggleFlight()
{
	SetResting(false);
	TryActivatePower(TravelPower);
}

void APWPlayerCharacter::OnInteract()
{
	if (bTalking && TalkTime > 0.3f)
	{
		EndTalk(); // heard enough
		return;
	}
	if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>())
	{
		GM->TryInteract(this);
	}
}

void APWPlayerCharacter::OnChoosePower(int32 ChoiceIndex)
{
	UseChoiceKey(ChoiceIndex);
}

void APWPlayerCharacter::OnToggleHelp()
{
	PWSound::Play2D(this, TEXT("Click"));
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (APWHUD* HUD = Cast<APWHUD>(PC->GetHUD()))
		{
			HUD->ToggleHelp();
		}
	}
}

void APWPlayerCharacter::OnNewHero()
{
	// Destructive, so it takes two presses within three seconds.
	const double Now = GetWorld()->GetTimeSeconds();
	APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();
	if (Now - LastNewHeroPress > 3.0)
	{
		LastNewHeroPress = Now;
		if (GM)
		{
			GM->ShowMessage(TEXT("Press F10 again to erase your saved hero and start over at level 1."), FLinearColor(1.f, 0.5f, 0.3f), 3.f);
		}
		return;
	}
	if (APWPlayerState* PS = GetPWPlayerState())
	{
		PS->EraseSavedProgress();
	}
	// A new hero starts in the city, wherever the old one stood.
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
	const APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>();
	const FPWZoneDef* City = UPWZoneSubsystem::Find(UPWZoneSubsystem::CityId);
	if (Zones) { Zones->ForgetSession(); }
	if (Mode && !Mode->IsCityZone() && City)
	{
		UGameplayStatics::OpenLevel(this, FName(*City->Map));
		return;
	}
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

#undef LOCTEXT_NAMESPACE

FString APWPlayerCharacter::GetCameraDebugString() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	return FString::Printf(TEXT("ctrl=%s ctrlRot=%s viewTarget=%s | boomLoc=%s boomRot=%s camLoc=%s camRot=%s camActive=%d armDist=%.0f | actorRot=%s"),
		*GetNameSafe(GetController()),
		PC ? *PC->GetControlRotation().ToCompactString() : TEXT("-"),
		PC ? *GetNameSafe(PC->GetViewTarget()) : TEXT("-"),
		*CameraBoom->GetComponentLocation().ToCompactString(), *CameraBoom->GetComponentRotation().ToCompactString(),
		*FollowCamera->GetComponentLocation().ToCompactString(), *FollowCamera->GetComponentRotation().ToCompactString(),
		FollowCamera->IsActive(), FVector::Dist(FollowCamera->GetComponentLocation(), GetActorLocation()),
		*GetActorRotation().ToCompactString());
}
