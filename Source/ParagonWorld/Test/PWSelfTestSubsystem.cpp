#include "Test/PWSelfTestSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMeshSocket.h"
#include "GameFramework/HUD.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Actors/PWEnergyFX.h"
#include "Actors/PWArchive.h"
#include "Actors/PWCrossing.h"
#include "Game/PWStoryArc.h"
#include "Game/PWFieldFiles.h"
#include "Actors/PWPlaque.h"
#include "Game/PWMastery.h"
#include "Game/PWSaveGame.h"
#include "Actors/PWInterior.h"
#include "Actors/PWMissionDoor.h"
#include "Actors/PWPsychicFX.h"
#include "Components/PrimitiveComponent.h"
#include "NiagaraComponent.h"
#include "Misc/Parse.h"
#include "Animation/SkeletalMeshActor.h"
#include "Core/PWLook.h"
#include "Core/PWHeldMesh.h"
#include "UI/PWHUDArt.h"
#include "Actors/PWCityLife.h"
#include "Actors/PWCityLook.h"
#include "Engine/PostProcessVolume.h"
#include "Animation/PWSimpleAnimInstance.h"
#include "Particles/ParticleSystemComponent.h"
#include "Actors/PWProjectile.h"
#include "Core/PWAssetSettings.h"
#include "Core/PWFeel.h"
#include "Actors/PWHostage.h"
#include "Actors/PWExplorationMarker.h"
#include "Actors/PWPowerVisual.h"
#include "Actors/PWMissionObject.h"
#include "GAS/PWEnemyPowers.h"
#include "Characters/PWAllyCharacter.h"
#include "ParagonWorld.h"
#include "AI/PWEnemyAIController.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWContactNPC.h"
#include "Game/PWGameMode.h"
#include "Game/PWPlayerState.h"
#include "Game/PWSaveGame.h"
#include "Game/PWZones.h"
#include "Actors/PWZoneBuilder.h"
#include "Actors/PWZoneCrowd.h"
#include "GAS/PWCombatLibrary.h"
#include "GAS/PWPlayerPowers.h"
#include "GAS/PWAttributeSet.h"
#include "UI/PWHUD.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "NavigationSystem.h"
#include "NavMesh/RecastNavMesh.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationPath.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Core/PWSound.h"
#include "Misc/App.h"

bool UPWSelfTestSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWSelfTest")))
	{
		return false;
	}
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

TStatId UPWSelfTestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPWSelfTestSubsystem, STATGROUP_Tickables);
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

APWPlayerCharacter* UPWSelfTestSubsystem::Hero() const
{
	return Cast<APWPlayerCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

APWPlayerState* UPWSelfTestSubsystem::HeroState() const
{
	return Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(GetWorld(), 0));
}

APWGameMode* UPWSelfTestSubsystem::GM() const
{
	return GetWorld()->GetAuthGameMode<APWGameMode>();
}

APWEnemySpawnGroup* UPWSelfTestSubsystem::FindGroup(bool bMissionTarget) const
{
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (It->IsMissionTarget() == bMissionTarget && (bMissionTarget || AliveMembers(*It).Num() > 0))
		{
			return *It;
		}
	}
	return nullptr;
}

TArray<APWEnemyCharacter*> UPWSelfTestSubsystem::AliveMembers(const APWEnemySpawnGroup* Group) const
{
	TArray<APWEnemyCharacter*> Result;
	if (Group)
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Group->GetMembers())
		{
			if (Member.IsValid() && !Member->IsDead())
			{
				Result.Add(Member.Get());
			}
		}
	}
	return Result;
}

static bool PWHasPsiStrokes(UWorld* World, EPWPsi Style)
{
	for (TActorIterator<APWPsychicFX> It(World); It; ++It)
	{
		if (It->GetStyle() != Style || !It->HasStrokes() || It->GetActorEnableCollision()) { continue; }
		TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
		bool bRibbon = false;
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->GetComponentTransform().ContainsNaN()) { return false; }
			if (UNiagaraComponent* System = Cast<UNiagaraComponent>(Part))
			{
				const FName Expected = Style == EPWPsi::Bolt ? TEXT("Core1") : Style == EPWPsi::Drain ? TEXT("Core2") : TEXT("Core3");
				bRibbon |= System->ComponentHasTag(Expected) && System->GetAsset() && System->IsActive();
			}
		}
		const bool bBeamCast = Style == EPWPsi::Bolt || Style == EPWPsi::Lance || Style == EPWPsi::Drain || Style == EPWPsi::Storm;
		if (!bBeamCast || bRibbon || !FParse::Param(FCommandLine::Get(), TEXT("PWRequirePsiLasers"))) { return true; }
	}
	return false;
}

void UPWSelfTestSubsystem::TeleportHero(const FVector& Location)
{
	if (APWPlayerCharacter* H = Hero())
	{
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(Location + FVector(0.f, 0.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void UPWSelfTestSubsystem::RefillHero()
{
	if (APWPlayerCharacter* H = Hero())
	{
		H->SetMaxVitals(H->GetMaxHealth(), H->GetMaxEndurance(), true);
	}
}

/** Where each ambusher appeared, to measure the ground it covers afterwards. */
static TArray<FVector> GAmbushStarts;
static int32 GPlacesBefore = 0;

FString UPWSelfTestSubsystem::Describe(const APWCharacterBase* C) const
{
	if (!C)
	{
		return TEXT("<null>");
	}
	const USkeletalMeshComponent* Mesh = C->GetMesh();
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	const UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
	FString AnimDesc = Anim ? Anim->GetClass()->GetName() : TEXT("none");
	if (UAnimSingleNodeInstance* Single = Cast<UAnimSingleNodeInstance>(const_cast<UAnimInstance*>(Anim)))
	{
		AnimDesc += FString::Printf(TEXT(" playing=%s"), *GetNameSafe(Single->GetCurrentAsset()));
	}
	if (const UPWSimpleAnimInstance* Simple = Cast<UPWSimpleAnimInstance>(Anim))
	{
		AnimDesc += FString::Printf(TEXT(" playing=%s"), *GetNameSafe(Simple->GetCurrentSequence()));
	}
	const FBoxSphereBounds Bounds = Mesh ? Mesh->Bounds : FBoxSphereBounds();
	const float CapsuleBottom = C->GetActorLocation().Z - C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	return FString::Printf(
		TEXT("%s '%s' L%d HP %.0f/%.0f End %.0f/%.0f | mesh=%s visible=%d placeholder=%d simpleAnim=%d anim=[%s] | loc=%s capsuleBottomZ=%.0f meshBoundsZ=[%.0f..%.0f] boundsExtent=%s | move=%d vel=%.0f"),
		*C->GetClass()->GetName(), *C->GetCharacterName().ToString(), C->GetCharacterLevel(),
		C->GetHealth(), C->GetMaxHealth(), C->GetEndurance(), C->GetMaxEndurance(),
		*GetNameSafe(Asset), Mesh ? Mesh->IsVisible() : 0, C->IsUsingPlaceholder(), C->IsUsingSimpleAnim(), *AnimDesc,
		*C->GetActorLocation().ToCompactString(), CapsuleBottom,
		Bounds.Origin.Z - Bounds.BoxExtent.Z, Bounds.Origin.Z + Bounds.BoxExtent.Z, *Bounds.BoxExtent.ToCompactString(),
		static_cast<int32>(C->GetCharacterMovement()->MovementMode), C->GetVelocity().Size());
}

void UPWSelfTestSubsystem::Check(bool bCondition, const FString& What)
{
	(bCondition ? Passes : Fails)++;
	const FString Line = FString::Printf(TEXT("  [%s] %s"), bCondition ? TEXT("PASS") : TEXT("FAIL"), *What);
	Report += Line + LINE_TERMINATOR;
	UE_LOG(LogParagonWorld, Display, TEXT("SELFTEST%s"), *Line);
}

void UPWSelfTestSubsystem::PressKey(const FKey& Key, float HoldSeconds)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0); // the default keyboard
	PC->InputKey(FInputKeyEventArgs(nullptr, Device, Key, IE_Pressed, 0));
	TWeakObjectPtr<APlayerController> WeakPC(PC);
	FTimerHandle Handle;
	GetWorld()->GetTimerManager().SetTimer(Handle, [WeakPC, Device, Key]()
	{
		if (WeakPC.IsValid())
		{
			WeakPC->InputKey(FInputKeyEventArgs(nullptr, Device, Key, IE_Released, 0));
		}
	}, HoldSeconds, false);
}

APWEnemyCharacter* UPWSelfTestSubsystem::SpawnKeyTarget()
{
	APWPlayerCharacter* H = Hero();
	if (!H || !GM())
	{
		return nullptr;
	}
	const FVector From = H->GetActorLocation();
	// Start with where the camera already looks, so it does not have to swing round before the villain is on screen.
	const float BaseYaw = H->GetControlRotation().Yaw;
	FVector Spot = From + FRotator(0.f, BaseYaw, 0.f).Vector() * 600.f;
	for (int32 Step = 0; Step < 12; ++Step)
	{
		const FVector Candidate = From + FRotator(0.f, BaseYaw + Step * 30.f, 0.f).Vector() * 600.f;
		FVector Feet;
		FHitResult Block;
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
		const bool bOpen = GM()->IsOpenStreet(FVector(Candidate.X, Candidate.Y, From.Z - 88.f), Feet);
		if (bOpen && !GetWorld()->LineTraceSingleByObjectType(Block, From, FVector(Candidate.X, Candidate.Y, From.Z), Solid, FCollisionQueryParams(NAME_None, false, H)))
		{
			Spot = FVector(Candidate.X, Candidate.Y, From.Z);
			break;
		}
	}
	const FRotator Facing(0.f, (Spot - From).Rotation().Yaw, 0.f);
	H->SetActorRotation(Facing);
	if (H->GetController()) { H->GetController()->SetControlRotation(FRotator(-8.f, Facing.Yaw, 0.f)); }
	const FTransform At(FRotator(0.f, Facing.Yaw + 180.f, 0.f), Spot + FVector(0.f, 0.f, 40.f));
	APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (V)
	{
		V->SetupEnemy(EPWEnemyRank::Boss, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		V->Stun(30.f);
	}
	return V;
}

bool UPWSelfTestSubsystem::PlaceProbeHero(const FVector& Around, float Distance)
{
	APWPlayerCharacter* H = Hero();
	if (!H || !GM())
	{
		return false;
	}
	const float FirstYaw = (H->GetActorLocation() - Around).Rotation().Yaw;
	for (const float Scale : { 1.f, 0.75f, 1.25f })
	{
		for (int32 Step = 0; Step < 16; ++Step)
		{
			const FVector Candidate = Around + FRotator(0.f, FirstYaw + Step * 22.5f, 0.f).Vector() * Distance * Scale;
			FVector Feet;
			FHitResult Wall;
			if (GM()->IsOpenStreet(FVector(Candidate.X, Candidate.Y, Around.Z - 88.f), Feet)
				&& !GetWorld()->LineTraceSingleByObjectType(Wall, Feet + FVector(0.f, 0.f, 120.f), Around + FVector(0.f, 0.f, 30.f), FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(NAME_None, false, H)))
			{
				TeleportHero(Feet);
				return true;
			}
		}
	}
	return false;
}

void UPWSelfTestSubsystem::ProbeTick()
{
	APWPlayerCharacter* H = Hero();
	APWPlayerState* PS = HeroState();
	APWEnemySpawnGroup* Group = StreetGroup.Get();
	if (!H || !PS || !Group || ProbeOutcome != 0)
	{
		return;
	}
	const TArray<APWEnemyCharacter*> Alive = AliveMembers(Group);
	const float HealthLeft = H->GetHealth() / FMath::Max(1.f, H->GetMaxHealth());
	if (Alive.Num() == 0 || H->IsDead() || HealthLeft < 0.15f)
	{
		ProbeOutcome = Alive.Num() == 0 ? 1 : 2;
		ProbeEnd = GetWorld()->GetTimeSeconds();
		ProbeHealthLeft = HealthLeft;
		ProbeLeft = Alive.Num();
		H->AddDamageResistance(1.f, 20.f); // the probe is over: nobody finishes the hero off
		for (APWEnemyCharacter* E : Alive) { E->Destroy(); }
		GetWorld()->GetTimerManager().ClearTimer(ProbeTimer);
		return;
	}
	// What a new player does: pick the nearest villain and press 3, 2, 1, whichever is ready.
	APWEnemyCharacter* Nearest = nullptr;
	for (APWEnemyCharacter* E : Alive)
	{
		if (!Nearest || FVector::DistSquared(E->GetActorLocation(), H->GetActorLocation()) < FVector::DistSquared(Nearest->GetActorLocation(), H->GetActorLocation())) { Nearest = E; }
	}
	H->SetCurrentTarget(Nearest);
	AimTarget = Nearest;
	float Dist = FVector::Dist(Nearest->GetActorLocation(), H->GetActorLocation());
	if (Dist > 2000.f)
	{
		// A villain that ran off or went home: a player would walk after it.
		if (PlaceProbeHero(Nearest->GetActorLocation(), 900.f)) { Dist = 900.f; }
	}
	const int32 Order[3] = { Dist < 450.f ? 2 : 1, 1, 0 };
	for (const int32 Slot : Order)
	{
		if (PS->GetPowers().IsValidIndex(Slot) && H->GetCooldownRemaining(PS->GetPowers()[Slot]) <= 0.f && H->TryActivatePower(PS->GetPowers()[Slot]))
		{
			break;
		}
	}
}

void UPWSelfTestSubsystem::NoteSurvivors(APWEnemySpawnGroup* Group)
{
	APWPlayerCharacter* H = Hero();
	if (!H || !Group)
	{
		return;
	}
	for (APWEnemyCharacter* E : AliveMembers(Group))
	{
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
		FHitResult Wall;
		const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Wall, H->GetActorLocation(), E->GetActorLocation(), ECC_Visibility, FCollisionQueryParams(NAME_None, false, H));
		Note(FString::Printf(TEXT("left standing: %s %.0f/%.0f health at %s, %.0f m from the hero (hero Z %.0f), AI state %d, target %s, fleeing %d, held %d, speed %.0f, in the way: %s"),
			*E->GetCharacterName().ToString(), E->GetHealth(), E->GetMaxHealth(), *E->GetActorLocation().ToCompactString(), FVector::Dist(E->GetActorLocation(), H->GetActorLocation()) / 100.f, H->GetActorLocation().Z,
			AI ? static_cast<int32>(AI->GetState()) : -1, (AI && AI->GetCombatTarget()) ? *AI->GetCombatTarget()->GetName() : TEXT("none"), (AI && AI->IsFleeing()) ? 1 : 0, E->IsStunned() ? 1 : 0, E->GetVelocity().Size(),
			(bBlocked && Wall.GetActor() && Wall.GetActor() != E) ? *Wall.GetActor()->GetName() : TEXT("nothing")));
	}
}

void UPWSelfTestSubsystem::Note(const FString& Text)
{
	Report += TEXT("  - ") + Text + LINE_TERMINATOR;
	UE_LOG(LogParagonWorld, Display, TEXT("SELFTEST  - %s"), *Text);
}

void UPWSelfTestSubsystem::Shot(const FString& Name)
{
	const FString File = OutDir / (Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(File, true, false);
	Note(FString::Printf(TEXT("screenshot %s.png"), *Name));
}

void UPWSelfTestSubsystem::Flush()
{
	FFileHelper::SaveStringToFile(Report, *(OutDir / TEXT("report.txt")));
}

void UPWSelfTestSubsystem::Add(const TCHAR* Name, float Delay, TFunction<void()> Run)
{
	FStep& Step = Steps.AddDefaulted_GetRef();
	Step.Name = Name;
	Step.Delay = Delay;
	Step.Run = MoveTemp(Run);
}

void UPWSelfTestSubsystem::Finish()
{
	bFinished = true;
	Report += FString::Printf(TEXT("%sRESULT: %d passed, %d failed%s"), LINE_TERMINATOR, Passes, Fails, LINE_TERMINATOR);
	Flush();
	UE_LOG(LogParagonWorld, Display, TEXT("SELFTEST RESULT: %d passed, %d failed"), Passes, Fails);
	FPlatformMisc::RequestExit(false);
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UPWSelfTestSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bFinished || !GetWorld() || !GetWorld()->HasBegunPlay())
	{
		return;
	}

	if (!bBuilt)
	{
		if (!Hero())
		{
			return; // wait for the pawn
		}
		bBuilt = true;
		OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SelfTest"));
		// (The zone probe changes level as it goes: what it has written so far is kept.)
		UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(GetWorld());
		const bool bCarriedOn = Zones && Zones->ProbeStage > 0;
		if (!bCarriedOn)
		{
			IFileManager::Get().DeleteDirectory(*OutDir, false, true);
		}
		IFileManager::Get().MakeDirectory(*OutDir, true);
		float Warmup = 20.f;
		FParse::Value(FCommandLine::Get(), TEXT("PWSelfTestWarmup="), Warmup);
		UPWCombatLibrary::bAlwaysHit = true; // scripted checks must not depend on dice
		UPWCombatLibrary::bResonance = false; // nor on how many hits came before (switched on for its own check)
		APWPlayerCharacter::bTipsEnabled = false; // tips stay out of the other pictures
		APWGameMode::EnhancementDropRollOverride = 1.f; // no lucky drops while other checks count enhancements
		// Collect garbage far more often than the default 61 s: a model or material that is still being
		// drawn after its last user is gone then crashes the test here, not a player three minutes in.
		if (IConsoleVariable* GCInterval = IConsoleManager::Get().FindConsoleVariable(TEXT("gc.TimeBetweenPurgingPendingKillObjects")))
		{
			GCInterval->Set(5.f, ECVF_SetByCode);
		}
		BuildSteps();
		if (Steps.Num() > 0)
		{
			Steps[0].Delay = Warmup;
		}
		Report = FString::Printf(TEXT("Paragon World self-test  map=%s%s"), *GetWorld()->GetMapName(), LINE_TERMINATOR);
		if (bCarriedOn)
		{
			Report = Zones->ProbeReport + LINE_TERMINATOR + Report;
			Passes = Zones->ProbePasses;
			Fails = Zones->ProbeFails;
			if (Steps.Num() > 0) { Steps[0].Delay = 3.f; }
		}
	}

	// Nothing is judged while a change of zone is under way.
	if (GM() && (GM()->IsArriving() || GM()->IsDeparting()))
	{
		return;
	}

	if (bFlying)
	{
		FlyTick();
		return;
	}

	// Keep the crosshair on the current target.
	if (AimTarget.IsValid())
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
		{
			if (PC->PlayerCameraManager)
			{
				const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
				PC->SetControlRotation((AimTarget->GetActorLocation() - Cam).Rotation());
			}
		}
	}

	if (!Steps.IsValidIndex(StepIndex))
	{
		if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(GetWorld()))
		{
			// The zone probe between two of its stages: the next level is on its way, and picks the run up again.
			if (Zones->ProbeStage > 0 && Zones->ProbeStage != 5)
			{
				StepTimer += DeltaTime;
				if (StepTimer < 40.f) { return; }
				Check(false, FString::Printf(TEXT("the change of level after stage %d happened"), Zones->ProbeStage - 1));
			}
		}
		Finish();
		return;
	}

	StepTimer += DeltaTime;
	FStep& Step = Steps[StepIndex];
	if (StepTimer >= Step.Delay)
	{
		StepTimer = 0.f;
		Report += FString::Printf(TEXT("%s[%02d] %s%s"), LINE_TERMINATOR, StepIndex, *Step.Name, LINE_TERMINATOR);
		UE_LOG(LogParagonWorld, Display, TEXT("SELFTEST [%02d] %s"), StepIndex, *Step.Name);
		Step.Run();
		if (const APWPlayerCharacter* H = Hero())
		{
			const APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
			FVector ViewLoc = FVector::ZeroVector; FRotator ViewRot = FRotator::ZeroRotator;
			if (PC) { PC->GetPlayerViewPoint(ViewLoc, ViewRot); }
			Note(FString::Printf(TEXT("CAM heroLoc=%s view=%s / %s | %s"), *H->GetActorLocation().ToCompactString(), *ViewLoc.ToCompactString(), *ViewRot.ToCompactString(), *H->GetCameraDebugString()));
		}
		Flush();
		++StepIndex;
		if (UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(GetWorld()))
		{
			Zones->ProbeReport = Report;
			Zones->ProbePasses = Passes;
			Zones->ProbeFails = Fails;
		}
	}
}

// ---------------------------------------------------------------------------
// Script
// ---------------------------------------------------------------------------

void UPWSelfTestSubsystem::BuildSteps()
{
	const TSubclassOf<UPWGameplayAbility> Bolt = UPWAbility_MindBolt::StaticClass();
	const TSubclassOf<UPWGameplayAbility> Lance = UPWAbility_PsionicLance::StaticClass();
	const TSubclassOf<UPWGameplayAbility> Burst = UPWAbility_KineticBurst::StaticClass();

	if (FParse::Param(FCommandLine::Get(), TEXT("PWZoneProbe")))
	{
		AddZoneProbeSteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWZoneLook")))
	{
		AddZoneLookSteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWArchiveProbe")))
	{
		AddArchiveSteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWCrossingProbe")))
	{
		AddCrossingSteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWZoneFly")))
	{
		AddZoneFlySteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWCardLook")))
	{
		AddCardLookSteps();
		return;
	}
	bGhostProbe = FParse::Param(FCommandLine::Get(), TEXT("PWGhostProbe"));
	if (bGhostProbe || FParse::Param(FCommandLine::Get(), TEXT("PWNationProbe")))
	{
		AddNationFightSteps();
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWGateLook")))
	{
		AddGateLookSteps();
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWSaveProbe")))
	{
		// A different, short run, meant to be started twice with -PWSelfTestSave (the self-test's own save slot):
		// the first run is a brand-new hero who makes the create-your-hero choices with real key presses;
		// the second run checks that those choices came back from the save.
		Add(TEXT("Save probe: start"), 4.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = HeroState();
			if (!H || !PS) { return; }
			if (!APWPlayerState::IsSavingEnabled()) { Note(TEXT("SAVEPROBE: saving is off - run with -PWSelfTestSave")); return; }
			const USkeletalMesh* Worn = H->GetMesh() ? H->GetMesh()->GetSkeletalMeshAsset() : nullptr;
			Note(FString::Printf(TEXT("SAVEPROBE: %s hero, level %d, panel %s, %s / %s / %s, wearing %s"), PS->WasLoadedFromSave() ? TEXT("saved") : TEXT("new"), PS->GetHeroLevel(),
				H->IsCreateScreenOpen() ? TEXT("open") : TEXT("closed"), *APWPlayerState::GetArchetypeName(PS->GetArchetype()), *APWPlayerState::GetPowerSetName(PS->GetPowerSet()),
				*APWPlayerState::GetCostumeName(PS->GetCostume()), Worn ? *Worn->GetName() : TEXT("nothing")));
			if (!PS->WasLoadedFromSave())
			{
				Check(H->IsCreateScreenOpen(), TEXT("a brand-new hero is offered the create-your-hero panel"));
				Shot(TEXT("60_new_hero_panel"));
				return;
			}
			const bool bKept = PS->GetArchetype() == 1 && PS->GetPowerSet() == 1 && PS->GetCostume() == 1;
			Check(bKept, TEXT("archetype, power set and costume came back from the save"));
			const bool bWorn = Worn && Worn == APWPlayerCharacter::GetCostumeMesh(1);
			Check(bWorn, TEXT("the saved hero is wearing the saved costume"));
			Check(!H->IsCreateScreenOpen(), TEXT("a saved hero is not offered the create-your-hero panel again"));
			const TArray<TSubclassOf<UPWGameplayAbility>> Starters = APWPlayerState::GetStarterPowers(1);
			const bool bPowers = Starters.Num() > 0 && PS->GetPowers().Num() > 0 && PS->GetPowers()[0] == Starters[0];
			Check(bPowers, TEXT("the saved hero has the chosen set's first power"));
		});
		static const FKey Presses[] = { EKeys::I, EKeys::F5, EKeys::F6 };
		for (const FKey& Key : Presses)
		{
			Add(TEXT("Save probe: choose"), 1.f, [this, Key]()
			{
				const APWPlayerState* PS = HeroState();
				if (PS && !PS->WasLoadedFromSave() && APWPlayerState::IsSavingEnabled()) { PressKey(Key); }
			});
		}
		Add(TEXT("Save probe: chosen"), 1.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			const APWPlayerState* PS = HeroState();
			if (!H || !PS || PS->WasLoadedFromSave() || !APWPlayerState::IsSavingEnabled()) { return; }
			const bool bChosen = PS->GetArchetype() == 1 && PS->GetPowerSet() == 1 && PS->GetCostume() == 1 && H->IsCreateScreenOpen();
			Check(bChosen, FString::Printf(TEXT("I, F5 and F6 make the choices on the panel (%s / %s / %s)"), *APWPlayerState::GetArchetypeName(PS->GetArchetype()),
				*APWPlayerState::GetPowerSetName(PS->GetPowerSet()), *APWPlayerState::GetCostumeName(PS->GetCostume())));
			Shot(TEXT("61_new_hero_chosen"));
		});
		Add(TEXT("Save probe: begin"), 1.f, [this]()
		{
			const APWPlayerState* PS = HeroState();
			if (PS && !PS->WasLoadedFromSave() && APWPlayerState::IsSavingEnabled()) { PressKey(EKeys::Enter); }
		});
		Add(TEXT("Save probe: done"), 1.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			const APWPlayerState* PS = HeroState();
			if (!H || !PS || PS->WasLoadedFromSave() || !APWPlayerState::IsSavingEnabled()) { return; }
			Check(!H->IsCreateScreenOpen(), TEXT("Enter starts the game"));
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWPackProbe")))
	{
		// A gallery, not a test: the models and effects of the newer packs, for a person to choose from.
		static FVector PackHome;
		static float PackYaw = 0.f;
		static TArray<TWeakObjectPtr<AActor>> PackRow;
		auto PackSpot = [](float Forward, float Right) { const FRotator R(0.f, PackYaw, 0.f); return PackHome + R.Vector() * Forward + FRotationMatrix(R).GetUnitAxis(EAxis::Y) * Right; };
		#define PWMU TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/")
		#define PWBE TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/")
		#define PWAR TEXT("/Game/ArianaCharacter/Meshes/Characters/Combines/")
		static const TCHAR* const Models[] = {
			PWMU TEXT("Meshes/Murdock.Murdock"), PWMU TEXT("Skins/Tier2/Merc/Meshes/Murdock_Merc.Murdock_Merc"), PWMU TEXT("Skins/CS_MatteBlack/Mesh/Murdock_SF.Murdock_SF"), PWMU TEXT("Skins/Tier_1_5/Wasteland/Mesh/Murdock_Wasteland_GDC.Murdock_Wasteland_GDC"),
			PWMU TEXT("Skins/A_Executioner/Mesh/Murdock_Executioner.Murdock_Executioner"), PWMU TEXT("Skins/Tier_1_5/Shogun/Meshes/Murdock_Shogun_GDC.Murdock_Shogun_GDC"), PWMU TEXT("Skins/CS_Magma/Mesh/Murdock_Magma.Murdock_Magma"), PWMU TEXT("Skins/Tier2/Corrupt/Meshes/Murdock_Corrupt.Murdock_Corrupt"),
			PWBE TEXT("Meshes/Belica.Belica"), PWBE TEXT("Skins/PolarStrike/Meshes/Belica_PolarStrike.Belica_PolarStrike"), PWBE TEXT("Skins/HeavyArmor/Meshes/Belica_HeavyArmor.Belica_HeavyArmor"), PWBE TEXT("Skins/Everfrost/Meshes/Belica_Everfrost.Belica_Everfrost"),
			PWAR TEXT("SK_Ariana_B.SK_Ariana_B"), PWAR TEXT("SK_Ariana_C.SK_Ariana_C"), PWAR TEXT("SK_Ariana_D.SK_Ariana_D"), PWAR TEXT("SK_Ariana_C.SK_Ariana_C") };
		Add(TEXT("Pack probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			RefillHero();
			H->AddDamageResistance(0.99f, 600.f);
			if (APWEnemyCharacter* Probe = SpawnKeyTarget()) { Probe->Destroy(); }
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			PackYaw = H->GetControlRotation().Yaw;
			PackHome = H->GetActorLocation();
			H->SetActorHiddenInGame(true);
			if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, PackYaw, 0.f)); }
		});
		for (int32 Row = 0; Row < 4; ++Row)
		{
			Add(TEXT("Pack probe: models"), 0.5f, [this, Row, PackSpot]()
			{
				for (const TWeakObjectPtr<AActor>& A : PackRow) { if (A.IsValid()) { A->Destroy(); } }
				PackRow.Reset();
				for (int32 i = 0; i < 4; ++i)
				{
					const TCHAR* Path = Models[Row * 4 + i];
					USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, Path);
					if (!Model) { Note(FString::Printf(TEXT("PACK model MISSING %s"), Path)); continue; }
					ASkeletalMeshActor* A = GetWorld()->SpawnActor<ASkeletalMeshActor>(PackSpot(-100.f, (i - 1.5f) * 120.f) - FVector(0.f, 0.f, 92.f), FRotator(0.f, PackYaw + 90.f + 20.f, 0.f));
					if (!A) { continue; }
					A->GetSkeletalMeshComponent()->SetMobility(EComponentMobility::Movable);
					A->SetActorEnableCollision(false); // or the camera is pushed forward past the row
					A->GetSkeletalMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					A->GetSkeletalMeshComponent()->SetSkeletalMeshAsset(Model);
					if (Row == 3)
					{
						// (This pack's hair is a piece of its own.)
						const int32 Hair[] = { 1, 2, 3, 5 };
						FPWCostume Look;
						Look.ExtraSocket = TEXT("HAIR");
						Look.Extras.Add(TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_%d.SK_Hair_%d"), Hair[i], Hair[i]))));
						PWLook::Wear(A->GetSkeletalMeshComponent(), Look, 1.f);
					}
					const bool bMurdock = Row < 2;
					if (UAnimSequenceBase* Idle = LoadObject<UAnimSequenceBase>(nullptr, Row == 3 ? TEXT("/Game/ArianaCharacter/Animations/InPlace/Locomotions/Basic/Anim_Idle1.Anim_Idle1") : bMurdock ? PWMU TEXT("Animations/Idle.Idle") : i % 2 ? PWBE TEXT("Animations/Idle.Idle") : PWBE TEXT("Animations/Idle_Relaxed.Idle_Relaxed"))) { A->GetSkeletalMeshComponent()->PlayAnimation(Idle, true); }
					PackRow.Add(A);
					FString Bones;
					for (int32 b = 0; b < Model->GetRefSkeleton().GetNum(); ++b)
					{
						const FString Bone = Model->GetRefSkeleton().GetBoneName(b).ToString();
						if (Bone.Contains(TEXT("gun")) || Bone.Contains(TEXT("weapon")) || Bone.Contains(TEXT("pistol")) || Bone.Contains(TEXT("drone")) || Bone.Contains(TEXT("muzzle")) || Bone.Contains(TEXT("holster"))) { Bones += Bone + TEXT(" "); }
					}
					FString Slots;
					for (const FSkeletalMaterial& SM : Model->GetMaterials()) { Slots += SM.MaterialSlotName.ToString() + TEXT(" "); }
					Note(FString::Printf(TEXT("PACK model %s, skeleton %s, bones: %s, slots: %s"), *Model->GetName(), *GetNameSafe(Model->GetSkeleton()), *Bones, *Slots));
				}
			});
			Add(TEXT("Pack probe: models picture"), 4.f, [this, Row]() { Shot(FString::Printf(TEXT("p1_models_%d"), Row + 1)); });
		}
		#undef PWMU
		#undef PWAR
		#undef PWBE
		#define PWIB TEXT("/Game/InfinityBladeEffects/Effects/")
		static const TCHAR* const Effects[] = {
			TEXT("FX_Mobile/Fire/combat/P_FireBall_Base"), TEXT("FX_Mobile/Fire/combat/P_FireBall_Weaker"), TEXT("FX_Mobile/Fire/combat/P_FireBall_Strong"), TEXT("FX_Mobile/Fire/combat/P_FireBall_Strong_MuzzFlash_01"),
			TEXT("FX_Mobile/Fire/combat/P_Ranged_Firey_Impact"), TEXT("FX_Mobile/Fire/combat/P_Ranged_Firey_ImpactLg"), TEXT("FX_Combat_Base/Impact/P_Impact_Enemy_Fire_Strong"), TEXT("FX_Mobile/Fire/combat/P_FireBall_Strong_Death_01"),
			TEXT("FX_Mobile/Fire/combat/P_Fire_AOE_Blast_mobile"), TEXT("FX_Mobile/Fire/combat/P_Charged_AOE_Fire_02"), TEXT("FX_Mobile/Fire/combat/P_AOE_Fire_CircleAttack"), TEXT("FX_Combat_Base/WeaponCombo/P_IB_OneShotAOE"),
			TEXT("FX_Mobile/Fire/combat/P_EnemyOnFire"), TEXT("FX_Mobile/Fire/combat/P_LineToPoint_Blast_Fire_02"), TEXT("FX_Mobile/Fire/combat/P_JumpAndDive_Fire_02"), TEXT("FX_Mobile/Fire/combat/P_Shout_Fire_02"),
			TEXT("FX_Mobile/combat/P_Shout_00"), TEXT("FX_Combat_Lightning/P_DOT_Lightning_01"), TEXT("FX_Mobile/combat/P_Charged_AOE_Untyped_00"), TEXT("FX_Mobile/combat/P_TapVortex_Activate"),
			TEXT("FX_Ability/Heal/P_Heal_Target"), TEXT("FX_Ability/Heal/P_Health_Player_Buff_Ping_01"), TEXT("FX_Ability/Defense/P_Shield_Spawn"), TEXT("FX_Ability/Defense/P_Shield_Sphere_Buff"),
			TEXT("FX_Archive/P_Teleport_Target"), TEXT("FX_Ability/Summon/P_Summon_Portal"), TEXT("FX_Archive/P_Enrage_Base"), TEXT("FX_Combat_Base/Impact/P_Impact_Enemy_Strong"),
			TEXT("FX_Combat_Base/WeaponCombo/P_Combo_Finish_Untyped_01"), TEXT("FX_Combat_Base/WeaponCombo/P_Combo_Finish_Fire_01"), TEXT("FX_Combat_Base/Resurrection/P_Resurrection_02"), TEXT("FX_Cines/cinema03/P_CIN_IB_Explosion"),
			TEXT("FX_Ambient/Fire/P_Fire_Torch_01"), TEXT("FX_Ambient/Fire/P_small_Fire_Trunks"), TEXT("FX_Ambient/Fire/P_Env_Fire_Grate_01"), TEXT("FX_Ambient/Fire/P_Fire_wallTorch_noSmoke_mobile"), TEXT("FX_Monsters/FX_Monster_Elemental/Fire/P_ElementalFire_Med"), TEXT("FX_Monsters/FX_Monster_Elemental/Fire/P_ElementalFire_Lg"), TEXT("FX_Monsters/FX_Monster_Gruntling/Bomber/P_TorchFire"), TEXT("FX_Monsters/FX_Monster_Gruntling/Master/P_StackFire") };
		for (int32 Batch = 0; Batch < UE_ARRAY_COUNT(Effects) / 4; ++Batch)
		{
			Add(TEXT("Pack probe: effects"), Batch == 0 ? 1.f : 4.2f, [this, Batch, PackSpot]()
			{
				for (const TWeakObjectPtr<AActor>& A : PackRow) { if (A.IsValid()) { A->Destroy(); } }
				PackRow.Reset();
				FString Names;
				for (int32 i = 0; i < 4; ++i)
				{
					const FString Rel = Effects[Batch * 4 + i];
					const FString Name = FPaths::GetBaseFilename(Rel);
					const bool bMade = APWPowerVisual::SpawnEffectAsset(this, *FString::Printf(TEXT("%s%s.%s"), PWIB, *Rel, *Name), PackSpot(500.f, (i - 1.5f) * 280.f), FRotator::ZeroRotator) != nullptr;
					Names += Name + (bMade ? TEXT("  ") : TEXT(" (MISSING)  "));
				}
				Note(FString::Printf(TEXT("PACK effects %d, left to right: %s"), Batch + 1, *Names));
			});
			Add(TEXT("Pack probe: early"), 0.25f, [this, Batch]() { Shot(FString::Printf(TEXT("p2_fx%d_a"), Batch + 1)); });
			Add(TEXT("Pack probe: later"), 0.5f, [this, Batch]() { Shot(FString::Printf(TEXT("p2_fx%d_b"), Batch + 1)); });
		}
		#undef PWIB
		// The powers that use them, on a boss that can take it.
		struct FUse { const TCHAR* Name; UClass* Power; float Early; };
		static const FUse Uses[] = { { TEXT("dart"), UPWAbility_EmberDart::StaticClass(), 0.1f }, { TEXT("lance"), UPWAbility_SearingLance::StaticClass(), 0.15f }, { TEXT("flashfire"), UPWAbility_Flashfire::StaticClass(), 0.2f },
			{ TEXT("barrier"), UPWAbility_PsiBarrier::StaticClass(), 0.4f }, { TEXT("teleport"), UPWAbility_Teleport::StaticClass(), 0.15f } };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Uses); ++i)
		{
			Add(TEXT("Pack probe: ready"), i == 0 ? 4.f : 2.f, [this, i, PackSpot]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				H->SetActorHiddenInGame(false);
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
				RefillHero();
				H->GetAbilitySystemComponent()->GiveAbility(FGameplayAbilitySpec(Uses[i].Power, 1, INDEX_NONE, H));
				if (i >= 3) { return; }
				const FTransform T(FRotator(0.f, PackYaw + 180.f, 0.f), PackSpot(i == 2 ? 380.f : 600.f, 120.f) + FVector(0.f, 0.f, 40.f));
				APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (!V) { return; }
				V->SetupEnemy(EPWEnemyRank::Boss, 8, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
				V->FinishSpawning(T);
				V->Stun(8.f);
				H->SetCurrentTarget(V);
			});
			Add(TEXT("Pack probe: use"), 1.f, [this, i]()
			{
				TGuardValue<bool> Sure(UPWCombatLibrary::bAlwaysHit, true);
				if (APWPlayerCharacter* H = Hero()) { Note(FString::Printf(TEXT("PACK power %s used=%d"), Uses[i].Name, H->TryActivatePower(Uses[i].Power))); }
			});
			Add(TEXT("Pack probe: power early"), Uses[i].Early, [this, i]() { Shot(FString::Printf(TEXT("p3_%s_a"), Uses[i].Name)); });
			Add(TEXT("Pack probe: power later"), 0.5f, [this, i]() { Shot(FString::Printf(TEXT("p3_%s_b"), Uses[i].Name)); });
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWPeopleProbe")))
	{
		// A gallery, not a test: talking to both contacts in every light, then each of the extra villain bodies beside the usual one.
		static float Yaw = 0.f;
		static FVector Home;
		static TArray<TWeakObjectPtr<APWEnemyCharacter>> Pair;
		Add(TEXT("People probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			H->AddDamageResistance(1.f, 900.f);
			Yaw = H->GetControlRotation().Yaw;
			Home = H->GetActorLocation();
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
		});
		for (int32 i = 0; i < 4; ++i)
		{
			Add(TEXT("People probe: walk up"), 0.5f, [this, i]()
			{
				if (APWCityLook* Look = APWCityLook::Get(this)) { Look->SetLook(i % 3); }
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != Hero()->GetTeamId()) { It->Destroy(); } }
				for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
				{
					if (It->bRiftContact != (i == 3)) { continue; }
					TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 190.f + It->GetActorRightVector() * 60.f);
					if (AController* C = Hero()->GetController()) { C->SetControlRotation((It->GetActorLocation() - Hero()->GetActorLocation()).Rotation()); }
				}
			});
			Add(TEXT("People probe: talk"), 2.f, [this]() { GM()->TryInteract(Hero()); Note(FString::Printf(TEXT("PEOPLE talking %d to %s: %s"), Hero()->IsTalking(), *Hero()->GetTalkName(), *Hero()->GetTalkLine())); });
			Add(TEXT("People probe: picture"), 0.25f, [this, i]() { Shot(FString::Printf(TEXT("E_talk%d_a"), i + 1)); });
			Add(TEXT("People probe: picture"), 2.6f, [this, i]() { Shot(FString::Printf(TEXT("E_talk%d_b"), i + 1)); });
			Add(TEXT("People probe: over"), 0.4f, [this]() { Hero()->EndTalk(); });
			Add(TEXT("People probe: picture"), 0.8f, [this, i]() { Shot(FString::Printf(TEXT("E_talk%d_c"), i + 1)); });
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("PWTalkOnly"))) { Add(TEXT("Done"), 1.f, [this]() {}); return; }
		for (int32 i = 0; i < UPWAssetSettings::Get()->VillainLooks.Num(); ++i)
		{
			Add(TEXT("People probe: villains"), 0.5f, [this, i]()
			{
				APWPlayerCharacter* H = Hero();
				if (i == 0) { if (APWCityLook* Look = APWCityLook::Get(this)) { Look->SetLook(0); } TeleportHero(Home); }
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-6.f, Yaw, 0.f)); }
				H->SetActorHiddenInGame(true);
				const FString Kind = UPWAssetSettings::Get()->VillainLooks[i].Kind.ToString();
				const EPWFaction Side = APWEnemyCharacter::FactionOfKind(Kind);
				const EPWEnemyRank Rank = Kind.EndsWith(TEXT("Ranged")) ? EPWEnemyRank::RangedMinion : Kind.EndsWith(TEXT("Lieutenant")) ? EPWEnemyRank::Lieutenant : EPWEnemyRank::MeleeMinion;
				Pair.Reset();
				for (int32 k = 0; k < 2; ++k)
				{
					APWEnemyCharacter::VillainLookOverride = k ? i : -1;
					const FRotator R(0.f, Yaw, 0.f);
					const FTransform T(FRotator(0.f, Yaw + (k ? 160.f : 200.f), 0.f), Home + R.Vector() * 60.f + FRotationMatrix(R).GetUnitAxis(EAxis::Y) * (k ? 170.f : -60.f) + FVector(0.f, 0.f, 20.f));
					APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
					if (!V) { continue; }
					V->SetupEnemy(Rank, 1, nullptr, FText::GetEmpty(), Side);
					V->AutoPossessAI = EAutoPossessAI::Disabled;
					V->FinishSpawning(T);
					Pair.Add(V);
					Note(FString::Printf(TEXT("PEOPLE villain %s: look %d, model %s, %d attacks, %d flinches"), *V->GetCharacterName().ToString(), V->GetVillainLook(), *GetNameSafe(V->GetMesh()->GetSkeletalMeshAsset()), V->GetNumSimpleAttacks(), V->GetNumSimpleHits()));
				}
				APWEnemyCharacter::VillainLookOverride = -2;
			});
			Add(TEXT("People probe: picture"), 2.f, [this, i]() { Shot(FString::Printf(TEXT("E_gang%d_a_idle"), i + 1)); });
			Add(TEXT("People probe: attack"), 0.2f, [this]() { for (auto& V : Pair) { if (V.IsValid()) { V->PlayMontageByKey(TEXT("MinionShot")); } } });
			Add(TEXT("People probe: picture"), 0.15f, [this, i]() { Shot(FString::Printf(TEXT("E_gang%d_b_attack"), i + 1)); });
			Add(TEXT("People probe: run"), 0.8f, [this]() { for (auto& V : Pair) { if (V.IsValid()) { V->GetCharacterMovement()->Velocity = V->GetActorForwardVector() * 400.f; V->LaunchCharacter(V->GetActorForwardVector() * 450.f + FVector(0.f, 0.f, 60.f), true, true); } } });
			Add(TEXT("People probe: stun"), 1.f, [this]() { for (auto& V : Pair) { if (V.IsValid()) { V->Stun(3.f); } } });
			Add(TEXT("People probe: picture"), 1.f, [this, i]() { Shot(FString::Printf(TEXT("E_gang%d_c_stun"), i + 1)); });
			Add(TEXT("People probe: fall"), 0.2f, [this]() { for (auto& V : Pair) { if (V.IsValid()) { UPWCombatLibrary::ApplyDamage(Hero(), V.Get(), 99999.f); } } });
			Add(TEXT("People probe: picture"), 0.9f, [this, i]() { Shot(FString::Printf(TEXT("E_gang%d_d_fall"), i + 1)); });
		}
		Add(TEXT("Done"), 1.f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWPortraitProbe")))
	{
		// A photo studio, not a test: close-ups of whoever is listed in Saved/Portraits.txt, one per line:
		//   picture;model;animation;extra pieces;hidden parts;hidden bones;face or body
		// ("person N", "citizen N" or "hero N" as the model takes that look from the asset settings.)
		struct FSitter { FString Name, Model, Anim; TArray<FString> Extras, Parts, Bones; bool bFace = false; };
		static TArray<FSitter> Sitters;
		static TWeakObjectPtr<ACameraActor> Camera;
		static TWeakObjectPtr<ASkeletalMeshActor> Sitter;
		static float StudioYaw = 0.f;
		static FVector StudioHome;
		Sitters.Reset();
		TArray<FString> Lines;
		FFileHelper::LoadFileToStringArray(Lines, *(FPaths::ProjectSavedDir() / TEXT("Portraits.txt")));
		for (const FString& Line : Lines)
		{
			TArray<FString> F;
			if (Line.ParseIntoArray(F, TEXT(";"), false) < 7) { continue; }
			FSitter& One = Sitters.AddDefaulted_GetRef();
			One.Name = F[0]; One.Model = F[1]; One.Anim = F[2];
			F[3].ParseIntoArray(One.Extras, TEXT(",")); F[4].ParseIntoArray(One.Parts, TEXT(",")); F[5].ParseIntoArray(One.Bones, TEXT(","));
			One.bFace = F[6].TrimStartAndEnd() == TEXT("face");
		}
		Add(TEXT("Portraits: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
			if (!PC || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			H->AddDamageResistance(1.f, 900.f);
			StudioYaw = H->GetControlRotation().Yaw;
			StudioHome = H->GetActorLocation() - FVector(0.f, 0.f, H->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			H->SetActorHiddenInGame(true);
			if (PC->MyHUD) { PC->MyHUD->bShowHUD = false; }
			Camera = GetWorld()->SpawnActor<ACameraActor>(StudioHome, FRotator::ZeroRotator);
			Camera->GetCameraComponent()->SetFieldOfView(30.f);
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			PC->SetViewTarget(Camera.Get());
		});
		auto Load = [](const FString& Path) { return FString::Printf(TEXT("/Game/%s.%s"), *Path, *FPaths::GetBaseFilename(Path)); };
		for (int32 i = 0; i < Sitters.Num(); ++i)
		{
			Add(TEXT("Portraits: next"), 0.3f, [this, i, Load]()
			{
				const FSitter& One = Sitters[i];
				if (Sitter.IsValid()) { Sitter->Destroy(); }
				Sitter = GetWorld()->SpawnActor<ASkeletalMeshActor>(StudioHome, FRotator(0.f, StudioYaw + 90.f + 18.f, 0.f));
				if (!Sitter.IsValid()) { return; }
				USkeletalMeshComponent* Body = Sitter->GetSkeletalMeshComponent();
				Body->SetMobility(EComponentMobility::Movable);
				Sitter->SetActorEnableCollision(false);
				FPWCostume Look;
				Look.Scale = 1.f;
				const UPWAssetSettings* Settings = UPWAssetSettings::Get();
				FString Kind, Number;
				const TArray<FPWCostume>* From = nullptr;
				if (One.Model.Split(TEXT(" "), &Kind, &Number)) { From = Kind == TEXT("person") ? &Settings->CityLife.People : Kind == TEXT("citizen") ? &Settings->Civilians : &Settings->Costumes; }
				if (From && From->IsValidIndex(FCString::Atoi(*Number) - 1)) { Look = (*From)[FCString::Atoi(*Number) - 1]; }
				else { Look.Mesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Load(One.Model))); Look.ExtraSocket = TEXT("HAIR"); }
				for (const FString& E : One.Extras) { Look.Extras.Add(TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(Load(E)))); }
				Look.HideParts.Append(One.Parts);
				for (const FString& B : One.Bones) { Look.HideBones.Add(*B); }
				PWLook::Wear(Body, Look, 1.f);
				UAnimSequenceBase* Anim = One.Anim.IsEmpty() ? Look.IdleAnim.LoadSynchronous() : LoadObject<UAnimSequenceBase>(nullptr, *Load(One.Anim));
				if (Anim) { Body->PlayAnimation(Anim, true); Body->SetPosition(0.4f); }
				const USkeletalMesh* Model = Body->GetSkeletalMeshAsset();
				FString Slots;
				if (Model) { for (const FSkeletalMaterial& SM : Model->GetMaterials()) { Slots += SM.MaterialSlotName.ToString() + TEXT("=") + GetNameSafe(SM.MaterialInterface) + TEXT(" "); } }
				Note(FString::Printf(TEXT("PORTRAIT %s: model %s, animation %s, slots %s"), *One.Name, *GetNameSafe(Model), *GetNameSafe(Anim), *Slots));
			});
			Add(TEXT("Portraits: frame"), 0.4f, [this, i]()
			{
				if (!Sitter.IsValid() || !Camera.IsValid()) { return; }
				const FSitter& One = Sitters[i];
				const USkeletalMeshComponent* Body = Sitter->GetSkeletalMeshComponent();
				FVector Head = StudioHome + FVector(0.f, 0.f, 165.f);
				for (const TCHAR* Bone : { TEXT("head"), TEXT("Bip001-Head"), TEXT("Bip001 Head") }) { if (Body->GetBoneIndex(Bone) != INDEX_NONE) { Head = Body->GetBoneLocation(Bone) + FVector(0.f, 0.f, 7.f); break; } }
				const FVector Look = One.bFace ? Head : FVector(StudioHome.X, StudioHome.Y, StudioHome.Z + 98.f);
				const FVector From = Look - FRotator(0.f, StudioYaw, 0.f).Vector() * (One.bFace ? 115.f : 780.f) + FVector(0.f, 0.f, One.bFace ? 3.f : 20.f);
				Camera->SetActorLocationAndRotation(From, (Look - From).Rotation());
			});
			Add(TEXT("Portraits: picture"), 2.6f, [this, i]() { Shot(FString::Printf(TEXT("E_%s"), *Sitters[i].Name)); });
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWCharProbe")))
	{
		// A list, not a test: what each character model is made of and which colours its materials let us change.
		Add(TEXT("Character probe: materials"), 20.f, [this]()
		{
			const TCHAR* Paths[] = {
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_B.SK_Ariana_B"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_C.SK_Ariana_C"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Combines/SK_Ariana_D.SK_Ariana_D"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_1.SK_Hair_1"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_2.SK_Hair_2"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_3.SK_Hair_3"),
				TEXT("/Game/ArianaCharacter/Meshes/Characters/Seperates/Hairs/SK_Hair_5.SK_Hair_5"),
				TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Meshes/Murdock.Murdock"),
				TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier2/Merc/Meshes/Murdock_Merc.Murdock_Merc"),
				TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier2/Corrupt/Meshes/Murdock_Corrupt.Murdock_Corrupt"),
				TEXT("/Game/ParagonMurdock/Characters/Heroes/Murdock/Skins/Tier_1_5/Shogun/Meshes/Murdock_Shogun_GDC.Murdock_Shogun_GDC"),
				TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Meshes/Belica.Belica"),
				TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Skins/HeavyArmor/Meshes/Belica_HeavyArmor.Belica_HeavyArmor"),
				TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Skins/SpiderWitch/Meshes/Belica_SpiderWitch.Belica_SpiderWitch"),
				TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Skins/Biohazard/Meshes/Belica_Biohazard.Belica_Biohazard"),
				TEXT("/Game/ParagonLtBelica/Characters/Heroes/Belica/Skins/PolarStrike/Meshes/Belica_PolarStrike.Belica_PolarStrike"),
				TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Meshes/Phase_GDC.Phase_GDC"),
				TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Skins/Tier_1_5/Kitty/Meshes/Phase_Kitty_GDC.Phase_Kitty_GDC"),
				TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Skins/Tier_1_5/Pandapack/Meshes/Phase_Pandapack_GDC.Phase_Pandapack_GDC"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Meshes/Grux.Grux"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_1/Halloween/Meshes/GruxHalloween.GruxHalloween"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_1/War_Chief/Meshes/GruxWarchief.GruxWarchief"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_1_5/Chestplate/Meshes/GruxChestplate.GruxChestplate"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_2/Grux_Beetle_Molten/Meshes/GruxMolten.GruxMolten"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_2/Grux_Beetle_Red/Meshes/GruxBeetleRed.GruxBeetleRed"),
				TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Skins/Tier_2/Grux_Qilin/Meshes/GruxQilin.GruxQilin"),
				TEXT("/Game/ParagonMinions/Characters/Minions/Prime_Helix/Meshes/Prime_Helix.Prime_Helix"),
				TEXT("/Game/ParagonMinions/Characters/Buff/Buff_Green/Meshes/Buff_Green.Buff_Green") };
			for (const TCHAR* Path : Paths)
			{
				USkeletalMesh* SkelMesh = LoadObject<USkeletalMesh>(nullptr, Path);
				if (!SkelMesh) { Note(FString::Printf(TEXT("CHAR %s: MISSING"), Path)); continue; }
				Note(FString::Printf(TEXT("CHAR %s: skeleton %s, %d slots, radius %.0f"), *SkelMesh->GetName(), *GetNameSafe(SkelMesh->GetSkeleton()), SkelMesh->GetMaterials().Num(), SkelMesh->GetBounds().SphereRadius));
				FString Sockets;
				for (int32 s = 0; s < SkelMesh->NumSockets(); ++s) { Sockets += SkelMesh->GetSocketByIndex(s)->SocketName.ToString() + TEXT(" "); }
				Note(TEXT("CHAR   sockets: ") + Sockets);
				int32 Slot = 0;
				for (const FSkeletalMaterial& SM : SkelMesh->GetMaterials())
				{
					UMaterialInterface* M = SM.MaterialInterface;
					FString Line = FString::Printf(TEXT("CHAR   slot %d %s = %s (base %s):"), Slot++, *SM.MaterialSlotName.ToString(), *GetNameSafe(M), M ? *GetNameSafe(M->GetMaterial()) : TEXT("-"));
					if (M)
					{
						TArray<FMaterialParameterInfo> Infos; TArray<FGuid> Ids;
						M->GetAllVectorParameterInfo(Infos, Ids);
						for (const FMaterialParameterInfo& Info : Infos)
						{
							FLinearColor C;
							if (M->GetVectorParameterValue(Info, C)) { Line += FString::Printf(TEXT(" V:%s(%.2f,%.2f,%.2f)"), *Info.Name.ToString(), C.R, C.G, C.B); }
						}
						Infos.Reset(); Ids.Reset();
						M->GetAllScalarParameterInfo(Infos, Ids);
						for (const FMaterialParameterInfo& Info : Infos)
						{
							float F = 0.f;
							if (M->GetScalarParameterValue(Info, F)) { Line += FString::Printf(TEXT(" S:%s(%.2f)"), *Info.Name.ToString(), F); }
						}
					}
					Note(Line);
				}
			}
		});
		Add(TEXT("Done"), 1.f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWCastProbe")))
	{
		// A gallery, not a test: every costume on the hero, then the contacts and citizens in a row, then every boss look.
		static float CastYaw = 0.f;
		static FVector CastHome;
		static TArray<TWeakObjectPtr<AActor>> CastRow;
		Add(TEXT("Cast probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			RefillHero();
			H->AddDamageResistance(0.99f, 600.f);
			if (APWEnemyCharacter* Probe = SpawnKeyTarget()) { Probe->Destroy(); }
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			CastYaw = H->GetControlRotation().Yaw;
			CastHome = H->GetActorLocation();
			if (APWCityLook* Look = APWCityLook::Get(this)) { Look->SetLook(0); }
		});
		for (int32 i = 0; i < APWPlayerState::GetNumCostumes(); ++i)
		{
			Add(TEXT("Cast probe: costume"), 0.6f, [this, i]()
			{
				APWPlayerCharacter* H = Hero();
				APWPlayerState* PS = HeroState();
				if (!H || !PS) { return; }
				PS->SetCostume(i);
				H->SetActorRotation(FRotator(0.f, CastYaw + 160.f, 0.f));
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, CastYaw, 0.f)); }
				Note(FString::Printf(TEXT("CAST costume %d %s: model %s, %d parts recoloured"), i + 1, *APWPlayerState::GetCostumeName(i), *GetNameSafe(H->GetMesh()->GetSkeletalMeshAsset()), H->GetCostumePaintedParts()));
			});
			Add(TEXT("Cast probe: costume picture"), 0.8f, [this, i]() { Shot(FString::Printf(TEXT("c1_costume_%d"), i + 1)); });
		}
		auto ClearRow = [this]() { for (const TWeakObjectPtr<AActor>& A : CastRow) { if (A.IsValid()) { A->Destroy(); } } CastRow.Reset(); };
		auto Spot = [](float Forward, float Right) { const FRotator R(0.f, CastYaw, 0.f); return CastHome + R.Vector() * Forward + FRotationMatrix(R).GetUnitAxis(EAxis::Y) * Right; };
		Add(TEXT("Cast probe: people"), 0.5f, [this, Spot]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			if (APWPlayerState* PS = HeroState()) { PS->SetCostume(0); }
			H->SetActorHiddenInGame(true); // out of the picture, so the row is in clear view
			if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, CastYaw, 0.f)); }
			const FRotator Facing(0.f, CastYaw + 180.f, 0.f);
			int32 Place = 0;
			auto Where = [&Place, Spot]() { const float Right = (Place - 3) * 62.f; ++Place; return Spot(-170.f, Right) + FVector(0.f, 0.f, 6.f); };
			for (int32 Kind = 0; Kind < 2; ++Kind)
			{
				const FTransform T(Facing, Where());
				if (APWContactNPC* C = GetWorld()->SpawnActorDeferred<APWContactNPC>(APWContactNPC::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
				{
					C->bRiftContact = Kind == 1;
					C->MinLevel = 99;
					C->FinishSpawning(T);
					CastRow.Add(C);
					Note(FString::Printf(TEXT("CAST contact %d: model %s, %d parts recoloured"), Kind + 1, *GetNameSafe(C->GetBodyMesh()->GetSkeletalMeshAsset()), C->GetPaintedParts()));
				}
			}
			static const TCHAR* const People[] = { TEXT("Dr. Imre Solace"), TEXT("Councilwoman Adaeze Roth"), TEXT("Mina Calder"), TEXT("Professor Wen Halloran"), TEXT("Officer Tobias Reyne") };
			for (const TCHAR* Name : People)
			{
				if (APWHostage* P = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Where(), Facing))
				{
					P->Setup(Name);
					P->SetActorRotation(Facing);
					CastRow.Add(P);
					Note(FString::Printf(TEXT("CAST citizen %s: look %d, model %s, %d parts recoloured"), Name, P->GetLookIndex() + 1, *GetNameSafe(P->GetBodyMesh()->GetSkeletalMeshAsset()), P->GetPaintedParts()));
				}
			}
		});
		Add(TEXT("Cast probe: people picture"), 3.f, [this]() { Shot(TEXT("c2_people")); });
		static const TCHAR* const Bosses[] = { TEXT(""), TEXT("Ironjaw Vex"), TEXT("Brakka Stonehide"), TEXT("Gorehowl Dren"), TEXT("Mauler Thrix"), TEXT("Old Rivet"), TEXT("The Ledgerkeeper"), TEXT("The Burrower"),
			TEXT("Aurelian Vance"), TEXT("High Templar Oryn"), TEXT("Lady Corvane"), TEXT("The Gilded Hand") };
		for (int32 Row = 0; Row < UE_ARRAY_COUNT(Bosses); Row += 3)
		{
			Add(TEXT("Cast probe: bosses"), 0.5f, [this, Spot, ClearRow, Row]()
			{
				ClearRow();
				const FRotator Facing(0.f, CastYaw + 180.f, 0.f);
				for (int32 i = Row; i < FMath::Min<int32>(Row + 3, UE_ARRAY_COUNT(Bosses)); ++i)
				{
					const bool bGiltBoss = i >= 8;
					const FTransform T(Facing, Spot(260.f, (i - Row - 1) * 300.f) + FVector(0.f, 0.f, 60.f));
					if (APWEnemyCharacter* B = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
					{
						B->SetupEnemy(EPWEnemyRank::Boss, 1, nullptr, FText::FromString(Bosses[i]), bGiltBoss ? EPWFaction::Gilt : EPWFaction::Scrap);
						B->FinishSpawning(T);
						B->Stun(30.f);
						CastRow.Add(B);
						Note(FString::Printf(TEXT("CAST boss '%s' (%s): look %d, model %s"), Bosses[i], bGiltBoss ? TEXT("Gilt") : TEXT("Scrap"), B->GetBossLook() + 1, *GetNameSafe(B->GetMesh()->GetSkeletalMeshAsset())));
					}
				}
			});
			Add(TEXT("Cast probe: boss picture"), 3.f, [this, Row]() { Shot(FString::Printf(TEXT("c3_bosses_%d"), Row / 3 + 1)); });
		}
		Add(TEXT("Done"), 1.5f, [this, ClearRow]() { ClearRow(); if (APWPlayerCharacter* H = Hero()) { H->SetActorHiddenInGame(false); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWHeroBodyProbe")))
	{
		// A gallery, not a test: the hero in the last costume of the list (a body of its own), seen from the front in each of its poses.
		static TWeakObjectPtr<ACameraActor> BodyCamera;
		static TWeakObjectPtr<APWEnemyCharacter> BodyFoe;
		static auto Frame = [](UPWSelfTestSubsystem* Test, float Away = 380.f)
		{
			APWPlayerCharacter* H = Test->Hero();
			if (!H || !BodyCamera.IsValid()) { return; }
			const FVector At = H->GetActorLocation() + FVector(0.f, 0.f, 5.f);
			const FVector From = At + H->GetActorForwardVector() * Away + H->GetActorRightVector() * Away * 0.45f + FVector(0.f, 0.f, 25.f);
			BodyCamera->SetActorLocationAndRotation(From, (At - From).Rotation());
		};
		static auto Picture = [](UPWSelfTestSubsystem* Test, const TCHAR* Name)
		{
			APWPlayerCharacter* H = Test->Hero();
			const UPWSimpleAnimInstance* Simple = H ? H->GetSimpleAnim() : nullptr;
			Frame(Test);
			Test->Note(FString::Printf(TEXT("HEROBODY %s: own body %d, showing %s, %d tracks"), Name, H && H->HasOwnBody() ? 1 : 0, Simple ? *GetNameSafe(Simple->GetCurrentSequence()) : TEXT("-"), Simple ? Simple->GetNumTracks() : 0));
			Test->Shot(Name);
		};
		Add(TEXT("Hero body: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
			if (!PC || !GM() || !HeroState()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			HeroState()->SetCostume(APWPlayerState::GetNumCostumes() - 1);
			H->ApplyCostume();
			if (PC->MyHUD) { PC->MyHUD->bShowHUD = false; }
			BodyCamera = GetWorld()->SpawnActor<ACameraActor>(H->GetActorLocation(), FRotator::ZeroRotator);
			BodyCamera->GetCameraComponent()->SetFieldOfView(40.f);
			BodyCamera->GetCameraComponent()->bConstrainAspectRatio = false;
			PC->SetViewTarget(BodyCamera.Get());
			{
				// Someone to be hurt by, standing well out of the picture.
				const FTransform T(FRotator::ZeroRotator, H->GetActorLocation() - H->GetActorForwardVector() * 2500.f + FVector(0.f, 0.f, 20.f));
				BodyFoe = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (BodyFoe.IsValid())
				{
					BodyFoe->SetupEnemy(EPWEnemyRank::MeleeMinion, 1, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
					BodyFoe->AutoPossessAI = EAutoPossessAI::Disabled;
					BodyFoe->FinishSpawning(T);
				}
			}
			Note(FString::Printf(TEXT("HEROBODY costume %s, model %s, %d attacks, %d flinches"), *APWPlayerState::GetCostumeName(HeroState()->GetCostume()), *GetNameSafe(H->GetMesh()->GetSkeletalMeshAsset()), H->GetNumSimpleAttacks(), H->GetNumSimpleHits()));
		});
		Add(TEXT("Hero body: idle"), 1.5f, [this]() { Picture(this, TEXT("E_body01_idle")); });
		for (int32 i = 0; i < 6; ++i)
		{
			Add(TEXT("Hero body: run"), 0.1f, [this]() { if (Hero()) { Hero()->GetCharacterMovement()->Velocity = Hero()->GetActorForwardVector() * 600.f; } });
		}
		Add(TEXT("Hero body: run"), 0.05f, [this]() { Picture(this, TEXT("E_body02_run")); });
		Add(TEXT("Hero body: jump"), 1.0f, [this]() { if (Hero()) { Hero()->LaunchCharacter(FVector(0.f, 0.f, 900.f), true, true); } });
		Add(TEXT("Hero body: jump"), 0.55f, [this]() { Picture(this, TEXT("E_body03_air")); });
		for (int32 i = 0; i < 8; ++i)
		{
			Add(TEXT("Hero body: strike"), 1.6f, [this, i]()
			{
				// Each of the costume's strikes in turn (in play one is drawn at random).
				const FPWCostume& Look = UPWAssetSettings::Get()->Costumes.Last();
				UAnimSequence* Strike = Look.Body.AttackAnims.IsValidIndex(i) ? Cast<UAnimSequence>(Look.Body.AttackAnims[i].LoadSynchronous()) : nullptr;
				if (Hero() && Hero()->GetSimpleAnim() && Strike) { Hero()->GetSimpleAnim()->PlayAction(Strike, 2, 0.1f, 0.25f); }
			});
			Add(TEXT("Hero body: strike"), 0.3f, [this, i]() { Picture(this, *FString::Printf(TEXT("E_strike%d_a"), i + 1)); });
			Add(TEXT("Hero body: strike"), 0.25f, [this, i]() { Picture(this, *FString::Printf(TEXT("E_strike%d_b"), i + 1)); });
			Add(TEXT("Hero body: strike"), 0.25f, [this, i]() { Picture(this, *FString::Printf(TEXT("E_strike%d_c"), i + 1)); });
		}
		Add(TEXT("Hero body: hit"), 1.6f, [this]() { if (Hero() && BodyFoe.IsValid()) { UPWCombatLibrary::ApplyDamage(BodyFoe.Get(), Hero(), 5.f); } });
		Add(TEXT("Hero body: hit"), 0.2f, [this]() { Picture(this, TEXT("E_body10_hit")); });
		Add(TEXT("Hero body: emote"), 1.2f, [this]() { if (Hero()) { Hero()->PlayEmote(0); } });
		Add(TEXT("Hero body: emote"), 0.8f, [this]() { Picture(this, TEXT("E_body11_emote")); });
		Add(TEXT("Hero body: emote"), 0.6f, [this]() { Picture(this, TEXT("E_body11_emote_b")); });
		Add(TEXT("Hero body: fall"), 2.5f, [this]() { if (Hero() && BodyFoe.IsValid()) { UPWCombatLibrary::ApplyDamage(BodyFoe.Get(), Hero(), 100000000.f); } });
		Add(TEXT("Hero body: fall"), 1.3f, [this]() { Picture(this, TEXT("E_body12_fall")); });
		Add(TEXT("Done"), 1.f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWHudProbe")))
	{
		// A gallery, not a test: every state and every screen of the display, with a hero who has something to show on each.
		static FVector Home;
		static float Yaw = 0.f;
		static auto Villain = [](UPWSelfTestSubsystem* Test, EPWEnemyRank Rank, int32 Level, float Ahead, float Aside)
		{
			const FRotator R(0.f, Yaw, 0.f);
			const FTransform T(FRotator(0.f, Yaw + 180.f, 0.f), Home + R.Vector() * Ahead + FRotationMatrix(R).GetUnitAxis(EAxis::Y) * Aside + FVector(0.f, 0.f, 20.f));
			APWEnemyCharacter* V = Test->GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (V)
			{
				V->SetupEnemy(Rank, Level, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
				V->AutoPossessAI = EAutoPossessAI::Disabled;
				V->FinishSpawning(T);
			}
			return V;
		};
		Add(TEXT("Hud probe: first minute"), 20.f, [this]()
		{
			if (!Hero() || !GM()) { return; }
			GM()->CancelEvents();
			Home = Hero()->GetActorLocation();
			Yaw = Hero()->GetControlRotation().Yaw;
			Shot(TEXT("E_hud01_start"));
		});
		Add(TEXT("Hud probe: create"), 0.5f, [this]() { Hero()->SetCreateScreenOpen(true); });
		Add(TEXT("Hud probe: picture"), 1.f, [this]() { Shot(TEXT("E_hud02_create")); });
		Add(TEXT("Hud probe: talk"), 0.5f, [this]()
		{
			Hero()->SetCreateScreenOpen(false);
			for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
			{
				if (It->bRiftContact) { continue; }
				TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 190.f + It->GetActorRightVector() * 60.f);
				if (AController* C = Hero()->GetController()) { C->SetControlRotation((It->GetActorLocation() - Hero()->GetActorLocation()).Rotation()); }
			}
		});
		Add(TEXT("Hud probe: picture"), 1.f, [this]() { Shot(TEXT("E_hud03_prompt")); });
		Add(TEXT("Hud probe: talk"), 0.3f, [this]()
		{
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != Hero()->GetTeamId()) { It->Destroy(); } }
			GM()->TryInteract(Hero());
		});
		Add(TEXT("Hud probe: picture"), 2.6f, [this]() { Shot(TEXT("E_hud04_talk")); });
		Add(TEXT("Hud probe: level up"), 0.5f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = HeroState();
			H->EndTalk();
			TeleportHero(Home);
			H->AddDamageResistance(0.5f, 900.f);
			if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-8.f, Yaw, 0.f)); }
			int32 Guard = 0;
			while (PS->GetHeroLevel() < 8 && Guard++ < 40) { PS->AddXP(PS->GetXPForNextLevel()); }
			while (PS->GetPendingChoices().Num() > 0 && PS->GetPowers().Num() < 7) { PS->ChoosePower(0); }
			PS->AddXP(PS->GetXPForNextLevel() / 3);
			PS->AddInfluence(5625);
			PS->AddInspiration(EPWInspiration::SecondWind); PS->AddInspiration(EPWInspiration::Surge); PS->AddInspiration(EPWInspiration::LuckyBreak);
			Villain(this, EPWEnemyRank::MeleeMinion, 7, 700.f, -280.f);
			Villain(this, EPWEnemyRank::RangedMinion, 8, 900.f, 320.f);
			Victim = Villain(this, EPWEnemyRank::Lieutenant, 9, 560.f, 60.f);
		});
		Add(TEXT("Hud probe: picture"), 1.2f, [this]() { Shot(TEXT("E_hud05_choice")); });
		Add(TEXT("Hud probe: fight"), 0.3f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = HeroState();
			while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
			H->AddDamageBoost(0.25f, 60.f);
			PressKey(EKeys::Tab);
		});
		Add(TEXT("Hud probe: fight"), 0.4f, [this]()
		{
			Hero()->TryActivatePower(UPWAbility_MindBolt::StaticClass());
			if (Victim.IsValid()) { UPWCombatLibrary::ApplyDamage(Hero(), Victim.Get(), Victim->GetMaxHealth() * 0.35f); }
			if (Victim.IsValid()) { UPWCombatLibrary::ApplyDamage(Victim.Get(), Hero(), Hero()->GetMaxHealth() * 0.7f); }
		});
		Add(TEXT("Hud probe: picture"), 0.35f, [this]() { Shot(TEXT("E_hud06_fight")); });
		Add(TEXT("Hud probe: info"), 0.5f, [this]() { HeroState()->AddInfluence(20000); for (int32 i = 0; i < APWPlayerState::NumArchetypes; ++i) { if (APWPlayerState::GetArchetypeSummary(i).Contains(TEXT("taunt"))) { HeroState()->SetArchetype(i); } } HeroState()->SetPowerSet(2); HeroState()->AddPatrolXP(1700); Hero()->SetInfoScreenOpen(true); });
		Add(TEXT("Hud probe: picture"), 0.5f, [this]() { Shot(TEXT("E_hud07_info")); });
		Add(TEXT("Hud probe: enhance"), 0.3f, [this]() { Hero()->SetEnhanceScreenOpen(true); });
		Add(TEXT("Hud probe: picture"), 0.5f, [this]() { Shot(TEXT("E_hud08_enhance")); });
		Add(TEXT("Hud probe: map"), 0.3f, [this]() { Hero()->SetMapOpen(true); });
		Add(TEXT("Hud probe: picture"), 0.5f, [this]() { Shot(TEXT("E_hud09_map")); });
		Add(TEXT("Hud probe: journal"), 0.3f, [this]() { Hero()->SetJournalOpen(true); });
		Add(TEXT("Hud probe: picture"), 0.5f, [this]() { Shot(TEXT("E_hud10_journal")); });
		Add(TEXT("Hud probe: help"), 0.3f, [this]()
		{
			Hero()->SetJournalOpen(false);
			APlayerController* PC = Cast<APlayerController>(Hero()->GetController());
			if (APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr) { HUD->ToggleHelp(); }
		});
		Add(TEXT("Hud probe: picture"), 0.5f, [this]() { Shot(TEXT("E_hud11_help")); });
		Add(TEXT("Hud probe: full trays"), 0.3f, [this]()
		{
			APlayerController* PC = Cast<APlayerController>(Hero()->GetController());
			if (APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr) { HUD->ToggleHelp(); }
			APWPlayerState* PS = HeroState();
			int32 Guard = 0;
			while (PS->GetHeroLevel() < 20 && Guard++ < 60) { PS->AddXP(PS->GetXPForNextLevel()); }
			while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
			if (AController* C = Hero()->GetController()) { C->SetControlRotation(FRotator(-8.f, Yaw + 150.f, 0.f)); }
		});
		Add(TEXT("Hud probe: picture"), 1.f, [this]() { Shot(TEXT("E_hud12_trays")); });
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWIconProbe")))
	{
		// A gallery, not a test: every HUD picture on one sheet, then the HUD itself with a full tray.
		Add(TEXT("Icon probe: the sheet"), 20.f, [this]()
		{
			if (GM()) { GM()->CancelEvents(); }
			APWPlayerState* PS = HeroState();
			if (!PS) { return; }
			int32 Guard = 0;
			while (PS->GetHeroLevel() < 12 && Guard++ < 40) { PS->AddXP(PS->GetXPForNextLevel()); }
			while (PS->GetPendingChoices().Num() > 1) { PS->ChoosePower(0); }
			PS->AddInspiration(EPWInspiration::SecondWind); PS->AddInspiration(EPWInspiration::Surge); PS->AddInspiration(EPWInspiration::LuckyBreak); PS->AddInspiration(EPWInspiration::BreakFree);
			APWHUD::bShowIconSheet = true;
		});
		Add(TEXT("Icon probe: sheet picture"), 1.f, [this]() { Shot(TEXT("i1_sheet")); });
		Add(TEXT("Icon probe: the HUD"), 0.5f, [this]()
		{
			APWHUD::bShowIconSheet = false;
			if (APWPlayerCharacter* H = Hero()) { H->TryActivatePower(UPWAbility_MindBolt::StaticClass()); H->TryActivatePower(UPWAbility_KineticBurst::StaticClass()); }
		});
		Add(TEXT("Icon probe: HUD picture"), 0.8f, [this]() { Shot(TEXT("i2_hud")); });
		Add(TEXT("Icon probe: choose"), 0.3f, [this]() { if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } } });
		Add(TEXT("Icon probe: HUD picture later"), 1.5f, [this]() { Shot(TEXT("i3_hud")); });
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWNightProbe")))
	{
		// A gallery, not a test: the city in one look (-PWNightLook=N, the night by default), seen in four directions from two places.
		Add(TEXT("Night probe: set up"), 20.f, [this]()
		{
			int32 Which = 2;
			FParse::Value(FCommandLine::Get(), TEXT("PWNightLook="), Which);
			if (APWCityLook* Look = APWCityLook::Get(this)) { Look->SetLook(Which); Note(FString::Printf(TEXT("NIGHT look %d: %s"), Which, *Look->GetLookName(Which))); }
			if (GM()) { GM()->CancelEvents(); }
			if (APWPlayerCharacter* H = Hero()) { H->AddDamageResistance(0.99f, 600.f); }
		});
		for (int32 i = 0; i < 4; ++i)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				if (k == 0 && i > 0)
				{
					Add(TEXT("Night probe: greeting"), 1.7f, [this, i]() { Shot(FString::Printf(TEXT("E_greet%d"), i)); });
					Add(TEXT("Night probe: greeting, later"), 1.0f, [this, i]() { Shot(FString::Printf(TEXT("E_greet%db"), i)); });
				}
				Add(TEXT("Night probe: look"), k == 0 ? 6.f : 0.9f, [this, i, k]()
				{
					APWPlayerCharacter* H = Hero();
					if (H) { H->SetActorHiddenInGame(false); }
					Shot(FString::Printf(TEXT("E_night%d_%d"), i, k));
					if (!H) { return; }
					if (k == 3)
					{
						// On to the next contact: stand in front of them, looking at them.
						int32 Skip = i;
						for (TActorIterator<APWContactNPC> Contact(GetWorld()); Contact; ++Contact)
						{
							if (Skip-- > 0) { continue; }
							TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 300.f);
							H->SetActorHiddenInGame(true); // (out of the picture of the contact's greeting; back for the looks round)
							if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, (-Contact->GetHomeForward()).Rotation().Yaw, 0.f)); }
							return;
						}
					}
					if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, ((k + 1) % 4) * 90.f, 0.f)); }
				});
			}
		}
		Add(TEXT("Night probe: pulses"), 1.0f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			const FVector Fwd = FRotator(0.f, H->GetControlRotation().Yaw, 0.f).Vector();
			APWPowerVisual::SpawnPulse(this, H->GetActorLocation() + Fwd * 600.f, 400.f, FLinearColor(1.f, 0.25f, 0.1f), 1.4f);
			APWPowerVisual::SpawnPulse(this, H->GetActorLocation(), 700.f, FLinearColor(0.3f, 0.8f, 1.f), 1.4f);
		});
		Add(TEXT("Night probe: pulse picture"), 0.5f, [this]() { Shot(TEXT("E_pulse_0")); });
		Add(TEXT("Night probe: pulse picture"), 0.5f, [this]() { Shot(TEXT("E_pulse_1")); });
		Add(TEXT("Done"), 1.f, [this]() {});
		return;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWCityLifeProbe")))
	{
		// A gallery, not a test: traffic, people, signals and lit windows, with what the city was doing at each picture.
		Add(TEXT("City life probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			H->AddDamageResistance(0.99f, 600.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			const APWCityLook* Look = APWCityLook::Get(this);
			const APWCityLife* City = APWCityLife::Get(this);
			// One of everybody, for a close look; then a car that has to stop for the hero.
			Note(FString::Printf(TEXT("LIFE windows %d, signals %d, vents %d, parked cars put away %d"), Look ? Look->GetNumWindows() : 0, City ? City->GetNumSignals() : 0, City ? City->GetNumVents() : 0, City ? City->GetNumHidden() : 0));
		});
		for (int32 k = 0; k < 7; ++k)
		{
			Add(TEXT("City life probe: a car comes"), k == 0 ? 1.f : 3.f, [this, k]()
			{
				APWPlayerCharacter* H = Hero();
				APWCityLife* City = APWCityLife::Get(this);
				FVector Point, Along;
				if (!H || !City || !City->FindLane(FVector(4800.f, 7500.f, 0.f), Point, Along)) { return; }
				if (k >= 5) { if (APWCityLook* Look = APWCityLook::Get(this)) { Look->SetLook(2); } }
				TeleportHero(Point + FVector(0.f, 0.f, 120.f) - (k == 6 ? Along * 1150.f : FVector::ZeroVector));
				if (k != 6) { City->PutCarBefore(Point, 1500.f); }
				const FRotator View[] = {  FRotator(-8.f, 145.f, 0.f), FRotator(-8.f, 215.f, 0.f), FRotator(-20.f, 180.f, 0.f), FRotator(-6.f, 150.f, 0.f), FRotator(-12.f, 200.f, 0.f), FRotator(-8.f, 150.f, 0.f), FRotator(-8.f, 20.f, 0.f) };
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(View[k].Pitch, Along.Rotation().Yaw + View[k].Yaw, 0.f)); }
			});
			Add(TEXT("City life probe: car picture"), k == 6 ? 1.5f : 4.f, [this, k]() { Shot(FString::Printf(TEXT("V_car_%d"), k + 1)); });
		}
		for (int32 k = 0; k < 3; ++k)
		{
			Add(TEXT("City life probe: people come"), 1.5f, [this, k]()
			{
				APWCityLife* City = APWCityLife::Get(this);
				const FVector Where(6250.f, 8000.f + k * 300.f, 120.f);
				TeleportHero(Where);
				if (APWPlayerCharacter* H = Hero()) { if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-6.f, 90.f, 0.f)); } }
				for (int32 p = 0; City && p < 6; ++p) { City->PutPersonNear(Where + FVector(0.f, 350.f + p * 160.f, 0.f)); }
			});
			Add(TEXT("City life probe: people picture"), 1.5f, [this, k]() { Shot(FString::Printf(TEXT("V_people_%d"), k + 1)); });
		}
		struct FView { const TCHAR* Name; FVector Where; float Yaw; float Pitch; int32 Look; int32 Shots; };
		static const FView Views[] = {
			{ TEXT("junction"), FVector(3300.f, 11300.f, 120.f), 42.f, -6.f, 0, 4 }, { TEXT("avenue"), FVector(6100.f, 9000.f, 120.f), 110.f, -5.f, 0, 3 },
			{ TEXT("sidewalk"), FVector(0.f, 14150.f, 120.f), 5.f, -5.f, 0, 2 }, { TEXT("crossing"), FVector(3400.f, 4150.f, 120.f), -45.f, -5.f, 0, 3 },
			{ TEXT("signal"), FVector(4400.f, 11800.f, 120.f), 90.f, 4.f, 0, 1 }, { TEXT("roofs"), FVector(4800.f, 9500.f, 3200.f), 90.f, -30.f, 0, 2 },
			{ TEXT("sunset"), FVector(3300.f, 11300.f, 120.f), 42.f, -4.f, 1, 2 }, { TEXT("night_junction"), FVector(3300.f, 11300.f, 120.f), 42.f, 4.f, 2, 3 },
			{ TEXT("night_avenue"), FVector(6100.f, 9000.f, 120.f), 110.f, 3.f, 2, 2 }, { TEXT("night_roofs"), FVector(4800.f, 9500.f, 3200.f), 90.f, -15.f, 2, 1 } };
		for (const FView& View : Views)
		{
			Add(TEXT("City life probe: go there"), 1.f, [this, View]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				if (APWCityLook* Look = APWCityLook::Get(this)) { if (Look->GetLook() != View.Look) { Look->SetLook(View.Look); } }
				const bool bUp = View.Where.Z > 1000.f;
				if (H->IsFlying() != bUp) { H->TryActivatePower(H->GetTravelPower()); }
				TeleportHero(View.Where);
				if (bUp) { H->SetActorLocation(View.Where, false, nullptr, ETeleportType::TeleportPhysics); }
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.f)); }
			});
			for (int32 k = 0; k < View.Shots; ++k)
			{
				Add(TEXT("City life probe: picture"), k == 0 ? 7.f : 3.f, [this, View, k]()
				{
					extern ENGINE_API float GAverageFPS;
					Note(FString::Printf(TEXT("LIFE %s %d: %.0f frames a second"), View.Name, k + 1, GAverageFPS));
					if (const APWCityLife* City = APWCityLife::Get(this)) { for (const FString& Line : City->Describe()) { Note(TEXT("LIFE   ") + Line); } }
					Shot(FString::Printf(TEXT("V_%s_%d"), View.Name, k + 1));
				});
			}
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWSoundProbe")))
	{
		// Not a test: records what the game plays in a few short scenes, as wav files in Saved/BouncedWavFiles. (Run it without -nosound.)
		static FVector Go;
		static FVector SoundHome(2500.f, 2800.f, 120.f);
		static TWeakObjectPtr<APWEnemyCharacter> SoundTarget;
		static int32 StepsBefore = 0;
		auto Look = [this](float Yaw, float Pitch) { if (APWPlayerCharacter* H = Hero()) { if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); } } };
		auto Record = [this](float Seconds) { StepsBefore = PWSound::GetNumPlayed(TEXT("Step")); UAudioMixerBlueprintLibrary::StartRecordingOutput(this, Seconds); };
		auto Save = [this](const TCHAR* Name)
		{
			UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Name, TEXT(""));
			Note(FString::Printf(TEXT("SOUND %s: %d footsteps, %d sounds so far"), Name, PWSound::GetNumPlayed(TEXT("Step")) - StepsBefore, PWSound::GetNumPlayed()));
		};
		auto NewVictim = [this](const FVector& Where, float Health)
		{
			const FTransform At(FRotator(0.f, 0.f, 0.f), Where);
			APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { return; }
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, Hero()->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(At);
			if (AController* C = V->GetController()) { C->UnPossess(); C->Destroy(); }
			V->SetMaxVitals(Health, 100.f, true);
			SoundTarget = V;
		};
		Add(TEXT("Sound probe: set up"), 20.f, [this, Look]()
		{
			FApp::SetUnfocusedVolumeMultiplier(1.f); // the window may not be in front
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			H->AddDamageResistance(0.99f, 600.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			UPWCombatLibrary::bAlwaysHit = true;
			Go = FVector::ZeroVector;
			TeleportHero(SoundHome);
			Look(180.f, -10.f);
			static FTimerHandle GoTimer;
			GetWorld()->GetTimerManager().SetTimer(GoTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { if (APWPlayerCharacter* Now = Hero()) { if (!Go.IsZero()) { Now->AddMovementInput(Go, 1.f); } } }), 0.004f, true);
			Note(FString::Printf(TEXT("SOUND missing: [%s], unknown: [%s]"), *FString::Join(PWSound::GetMissing(), TEXT(" ")), *FString::Join(PWSound::GetUnknown(), TEXT(" "))));
		});
		Add(TEXT("Sound probe: quiet street"), 3.f, [Record]() { Record(4.f); });
		Add(TEXT("Sound probe: run"), 4.f, [Save]() { Save(TEXT("1_street_only")); });
		Add(TEXT("Sound probe: run"), 0.5f, [Record]() { Record(4.f); Go = FVector(-1.f, 0.f, 0.f); });
		Add(TEXT("Sound probe: stop"), 4.f, [this, Save]() { Note(FString::Printf(TEXT("SOUND ran at %.0f"), Hero() ? Hero()->GetVelocity().Size2D() : 0.f)); Save(TEXT("2_run")); Go = FVector::ZeroVector; TeleportHero(SoundHome); });
		// A jump, then off a roof.
		Add(TEXT("Sound probe: jump"), 1.5f, [this, Record]() { Record(6.f); if (APWPlayerCharacter* H = Hero()) { H->Jump(); } });
		Add(TEXT("Sound probe: long drop"), 2.f, [this]() { if (APWPlayerCharacter* H = Hero()) { H->StopJumping(); H->GetCharacterMovement()->StopMovementImmediately(); H->SetActorLocation(SoundHome + FVector(0.f, 0.f, 1600.f), false, nullptr, ETeleportType::TeleportPhysics); } });
		Add(TEXT("Sound probe: landed"), 4.f, [Save]() { Save(TEXT("3_jump_and_hard_landing")); });
		// Blows.
		Add(TEXT("Sound probe: victim"), 0.5f, [NewVictim, Look]() { Look(180.f, -10.f); NewVictim(SoundHome + FVector(-260.f, 0.f, 0.f), 100000.f); });
		Add(TEXT("Sound probe: blows"), 1.f, [Record]() { Record(8.f); });
		static const float Blows[] = { 5.f, 12.f, 25.f, 45.f, 60.f };
		for (const float Blow : Blows)
		{
			Add(TEXT("Sound probe: blow"), 0.7f, [this, Blow]() { if (SoundTarget.IsValid()) { UPWCombatLibrary::ApplyDamage(Hero(), SoundTarget.Get(), Blow); } });
		}
		Add(TEXT("Sound probe: last blow"), 1.f, [this]() { if (SoundTarget.IsValid()) { SoundTarget->SetMaxVitals(10.f, 100.f, true); UPWCombatLibrary::ApplyDamage(Hero(), SoundTarget.Get(), 60.f); } });
		Add(TEXT("Sound probe: down"), 2.5f, [Save]() { Save(TEXT("4_light_to_heavy_blows_and_a_knockout")); if (SoundTarget.IsValid()) { SoundTarget->Destroy(); } });
		// Every power in turn.
		static const TSubclassOf<UPWGameplayAbility> Attacks[] = { UPWAbility_MindBolt::StaticClass(), UPWAbility_PsionicLance::StaticClass(), UPWAbility_KineticBurst::StaticClass(), UPWAbility_TelekineticSlam::StaticClass(),
			UPWAbility_PsychicScream::StaticClass(), UPWAbility_MindStorm::StaticClass(), UPWAbility_MindLock::StaticClass(), UPWAbility_DrainPsyche::StaticClass(), UPWAbility_DreadWave::StaticClass(),
			UPWAbility_EmberDart::StaticClass(), UPWAbility_SearingLance::StaticClass(), UPWAbility_Flashfire::StaticClass(),
			UPWAbility_ArcBolt::StaticClass(), UPWAbility_ArcCannon::StaticClass(), UPWAbility_Starburst::StaticClass(), UPWAbility_ArcWave::StaticClass(), UPWAbility_Longshot::StaticClass(), UPWAbility_Daybreak::StaticClass() };
		static const TSubclassOf<UPWGameplayAbility> Helps[] = { UPWAbility_PsychicMend::StaticClass(), UPWAbility_PsiBarrier::StaticClass(), UPWAbility_Focus::StaticClass(), UPWAbility_MindVeil::StaticClass(),
			UPWAbility_PsionicEcho::StaticClass(), UPWAbility_Hush::StaticClass(), UPWAbility_SummonFamiliar::StaticClass(), UPWAbility_Teleport::StaticClass() };
		auto Use = [this, NewVictim](TSubclassOf<UPWGameplayAbility> Power)
		{
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			RefillHero();
			H->GrantAbility(Power);
			if (!SoundTarget.IsValid() || SoundTarget->IsDead()) { NewVictim(SoundHome + FVector(-700.f, 0.f, 0.f), 100000.f); }
			SoundTarget->SetActorLocation(SoundHome + FVector(-700.f, 0.f, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
			H->SetCurrentTarget(SoundTarget.Get());
			const int32 Before = PWSound::GetNumPlayed();
			const bool bUsed = H->TryActivatePower(Power);
			Note(FString::Printf(TEXT("SOUND power %s: used %d, sounds at once %d"), *Power->GetName(), bUsed ? 1 : 0, PWSound::GetNumPlayed() - Before));
		};
		Add(TEXT("Sound probe: attacks"), 1.f, [this, Record, Look]() { TeleportHero(SoundHome); Look(180.f, -5.f); Record(22.f); });
		for (const TSubclassOf<UPWGameplayAbility>& Power : Attacks) { Add(TEXT("Sound probe: attack"), 1.8f, [Power, Use]() { Use(Power); }); }
		Add(TEXT("Sound probe: attacks done"), 2.5f, [Save]() { Save(TEXT("5_attack_powers")); });
		Add(TEXT("Sound probe: other powers"), 0.5f, [Record]() { Record(16.f); });
		for (const TSubclassOf<UPWGameplayAbility>& Power : Helps) { Add(TEXT("Sound probe: other power"), 1.9f, [Power, Use]() { Use(Power); }); }
		Add(TEXT("Sound probe: other powers done"), 2.5f, [this, Save]() { Save(TEXT("6_support_powers")); for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { It->Destroy(); } TeleportHero(SoundHome); });
		// Flight.
		Add(TEXT("Sound probe: fly"), 1.f, [this, Record, Look]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			RefillHero();
			Record(7.f);
			if (!H->IsFlying()) { H->TryActivatePower(UPWAbility_Flight::StaticClass()); }
			Look(180.f, 5.f);
			Go = FVector(-0.6f, 0.f, 0.8f);
		});
		Add(TEXT("Sound probe: slow down"), 4.f, []() { Go = FVector::ZeroVector; });
		Add(TEXT("Sound probe: flown"), 3.f, [this, Save]() { Save(TEXT("7_flight")); if (APWPlayerCharacter* H = Hero()) { if (H->IsFlying()) { H->TryActivatePower(UPWAbility_Flight::StaticClass()); } } TeleportHero(SoundHome); });
		// In the way of a car.
		Add(TEXT("Sound probe: in the road"), 2.f, [this, Record]()
		{
			APWCityLife* City = APWCityLife::Get(this);
			FVector Point, Along;
			if (!City || !City->FindLane(FVector(4800.f, 7500.f, 0.f), Point, Along)) { Note(TEXT("SOUND no traffic")); return; }
			TeleportHero(Point + FVector(0.f, 0.f, 120.f));
			City->PutCarBefore(Point, 2800.f);
			Record(11.f);
		});
		Add(TEXT("Sound probe: traffic"), 11.f, [this, Save]() { Note(FString::Printf(TEXT("SOUND horns %d, engines started %d"), PWSound::GetNumPlayed(TEXT("Horn")), PWSound::GetNumPlayed(TEXT("CarLoop")))); Save(TEXT("8_standing_in_traffic")); });
		// Rewards and buttons.
		static const TCHAR* const Bells[] = { TEXT("Click"), TEXT("Deny"), TEXT("Pickup"), TEXT("MissionDone"), TEXT("LevelUp") };
		Add(TEXT("Sound probe: rewards"), 1.f, [this, Record]() { TeleportHero(SoundHome); Record(12.f); });
		for (const TCHAR* Bell : Bells) { Add(TEXT("Sound probe: reward"), 1.8f, [this, Bell]() { PWSound::Play2D(this, Bell); }); }
		Add(TEXT("Sound probe: rewards done"), 4.f, [Save]() { Save(TEXT("9_buttons_and_rewards")); });
		Add(TEXT("Done"), 3.f, []() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWDoorProbe")))
	{
		// Only the mission doors: a quick run while working on them.
		Add(TEXT("Door probe: settle"), 6.f, [this]() { if (GM()) { GM()->CancelEvents(); } });
		AddDoorSteps();
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWInteriorProbe")))
	{
		// A look round, not a test: one interior is loaded, its floor is written out as a list, and pictures are taken from all over it.
		static int32 Which = 0;
		FParse::Value(FCommandLine::Get(), TEXT("PWInterior="), Which);
		static TArray<FVector> Spots;
		Add(TEXT("Interior probe: open"), 20.f, [this]()
		{
			if (!GM()) { return; }
			GM()->CancelEvents();
			if (APWPlayerCharacter* H = Hero()) { H->AddDamageResistance(0.99f, 900.f); }
			GM()->OpenInterior(Which);
		});
		Add(TEXT("Interior probe: floor"), 45.f, [this]()
		{
			APWInterior* In = GM() ? GM()->GetInterior() : nullptr;
			if (!In) { Note(TEXT("INTERIOR none")); return; }
			Note(FString::Printf(TEXT("INTERIOR %s state=%d bare=%d bounds=%s .. %s floor=%d reachable=%d (hero only %d) entry=%s yaw=%.0f sky=%d slot=%s"), *In->GetPlaceName(), (int32)In->GetState(), In->IsBare(),
				*In->GetBounds().Min.ToCompactString(), *In->GetBounds().Max.ToCompactString(), In->GetFloor().Num(), In->GetNumReachable(), In->GetNumHeroOnly(), *In->GetEntry().ToCompactString(), In->GetEntryRotation().Yaw, In->GetNumSkyPieces(), *GM()->GetInteriorSlot().ToCompactString()));
			FString Csv;
			for (const FPWInteriorSpot& Spot : In->GetFloor()) { Csv += FString::Printf(TEXT("%.0f,%.0f,%.0f,%.0f,%d\n"), Spot.Location.X, Spot.Location.Y, Spot.Location.Z, Spot.Walk, Spot.bHeroOnly ? 1 : 0); }
			FFileHelper::SaveStringToFile(Csv, *(FPaths::ProjectSavedDir() / TEXT("SelfTest/interior_floor.csv")));
			Spots = In->PickSpots(9, 900.f);
			Spots.Insert(In->GetEntry(), 0);
			{
				// -PWSpots=x:y:z/x:y:z (the map's own coordinates) looks at chosen places instead.
				FString Wanted;
				if (FParse::Value(FCommandLine::Get(), TEXT("PWSpots="), Wanted))
				{
					TArray<FString> Parts;
					Wanted.ParseIntoArray(Parts, TEXT("/"));
					Spots.Reset();
					for (const FString& Part : Parts)
					{
						TArray<FString> N;
						Part.ParseIntoArray(N, TEXT(":"));
						if (N.Num() == 3) { Spots.Add(In->GetActorLocation() + FVector(FCString::Atof(*N[0]), FCString::Atof(*N[1]), FCString::Atof(*N[2]))); }
					}
				}
			}
			for (const FVector& Spot : Spots) { Note(FString::Printf(TEXT("INTERIOR spot %s"), *Spot.ToCompactString())); }
			In->SetHeroInside(true);
			TeleportHero(In->GetEntry());
			if (APWPlayerCharacter* H = Hero()) { if (AController* C = H->GetController()) { C->SetControlRotation(In->GetEntryRotation()); } }
		});
		for (int32 i = 0; i < 10; ++i)
		{
			for (int32 k = 0; k < 4; ++k)
			{
				Add(TEXT("Interior probe: look"), k == 0 ? 2.5f : 0.9f, [this, i, k]()
				{
					if (!Spots.IsValidIndex(i)) { return; }
					Shot(FString::Printf(TEXT("E_in%d_%d"), i, k));
					if (k == 3) { extern ENGINE_API float GAverageFPS; Note(FString::Printf(TEXT("INTERIOR spot %d: %.0f pictures a second"), i, GAverageFPS)); }
					const bool bNext = k == 3;
					if (bNext && Spots.IsValidIndex(i + 1)) { TeleportHero(Spots[i + 1]); }
					if (APWPlayerCharacter* H = Hero()) { if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-6.f, ((k + 1) % 4) * 90.f, 0.f)); } }
				});
			}
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWEnergyProbe")))
	{
		// A gallery, not a test: every Arclight power on a small gang, frame by frame, from the player's own view.
		struct FScene { const TCHAR* Name; UClass* Power; float First; float Step; int32 Frames; float Far; float Pitch; float Yaw = 180.f; };
		static const FScene Scenes[] = {
			{ TEXT("bolt"), UPWAbility_ArcBolt::StaticClass(), 0.03f, 0.05f, 6, 1100.f, -8.f },
			{ TEXT("cannon"), UPWAbility_ArcCannon::StaticClass(), 0.03f, 0.06f, 8, 1100.f, -8.f },
			{ TEXT("star"), UPWAbility_Starburst::StaticClass(), 0.05f, 0.07f, 10, 1100.f, -10.f },
			{ TEXT("wave"), UPWAbility_ArcWave::StaticClass(), 0.03f, 0.07f, 8, 700.f, -12.f },
			{ TEXT("long"), UPWAbility_Longshot::StaticClass(), 0.5f, 0.14f, 14, 1800.f, -6.f },
			{ TEXT("dawn"), UPWAbility_Daybreak::StaticClass(), 0.4f, 0.12f, 14, 450.f, -14.f },
			{ TEXT("sidebolt"), UPWAbility_ArcBolt::StaticClass(), 0.03f, 0.034f, 6, 1100.f, -4.f, 125.f },
			{ TEXT("sidecannon"), UPWAbility_ArcCannon::StaticClass(), 0.05f, 0.05f, 10, 1100.f, -4.f, 125.f },
			{ TEXT("sidelong"), UPWAbility_Longshot::StaticClass(), 1.3f, 0.07f, 12, 1600.f, -4.f, 125.f } };
		static FVector Home(2500.f, 2800.f, 120.f);
		Add(TEXT("Energy probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			H->AddDamageResistance(0.99f, 600.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } PS->SetPowerSet(2); for (const TSubclassOf<UPWGameplayAbility>& Pick : APWPlayerState::GetSetPicks(2)) { PS->LearnPower(Pick); } }
			UPWCombatLibrary::bAlwaysHit = true;
			UPWCombatLibrary::KnockRollOverride = 0.f;
			TeleportHero(Home);
		});
		for (int32 s = 0; s < UE_ARRAY_COUNT(Scenes); ++s)
		{
			Add(TEXT("Energy probe: gang"), 2.5f, [this, s]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
				RefillHero();
				TeleportHero(Home);
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(Scenes[s].Pitch, Scenes[s].Yaw, 0.f)); }
				APWEnemyCharacter* First = nullptr;
				for (int32 i = 0; i < 3; ++i)
				{
					const float Side[] = { 60.f, -230.f, 300.f };
					const FTransform T(FRotator(0.f, 0.f, 0.f), Home + FVector(-Scenes[s].Far - (i ? 130.f : 0.f), Side[i], 30.f));
					APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
					if (!V) { continue; }
					V->SetupEnemy(i == 0 ? EPWEnemyRank::Lieutenant : EPWEnemyRank::MeleeMinion, 12, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
					V->FinishSpawning(T);
					V->Stun(8.f);
					First = First ? First : V;
				}
				H->SetCurrentTarget(First);
				H->StartCooldown(Scenes[s].Power, 0.f);
			});
			Add(TEXT("Energy probe: before"), 1.1f, [this, s]()
			{
				int32 Alive = 0;
				for (TActorIterator<APWEnergyFX> It(GetWorld()); It; ++It) { ++Alive; }
				Note(FString::Printf(TEXT("ENERGY before %s: %d effects still there"), Scenes[s].Name, Alive));
				Shot(FString::Printf(TEXT("E_%s_00"), Scenes[s].Name));
			});
			Add(TEXT("Energy probe: use"), 0.1f, [this, s]()
			{
				if (APWPlayerCharacter* H = Hero()) { Note(FString::Printf(TEXT("ENERGY %s used=%d, effects so far %d"), Scenes[s].Name, H->TryActivatePower(Scenes[s].Power), APWEnergyFX::GetNumPlayed())); }
			});
			for (int32 k = 0; k < Scenes[s].Frames; ++k)
			{
				Add(TEXT("Energy probe: picture"), k == 0 ? Scenes[s].First : Scenes[s].Step, [this, s, k]() { Shot(FString::Printf(TEXT("E_%s_%02d"), Scenes[s].Name, k + 1)); });
			}
		}
		Add(TEXT("Energy probe: buttons"), 2.f, [this]() { APWHUD::bShowIconSheet = true; Shot(TEXT("E_icons")); });
		Add(TEXT("Energy probe: hero screen"), 0.5f, [this]() { APWHUD::bShowIconSheet = false; if (APWPlayerCharacter* H = Hero()) { H->SetInfoScreenOpen(true); } Shot(TEXT("E_hero")); });
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWFeelProbe")))
	{
		// A gallery, not a test: the hero running, flying and landing, and villains being hit, frame by frame.
		static FVector Drive;
		static FVector FeelHome(2500.f, 2800.f, 120.f);
		static TWeakObjectPtr<APWEnemyCharacter> Dummy;
		auto LookFrom = [this](float Yaw, float Pitch) { if (APWPlayerCharacter* H = Hero()) { if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(Pitch, Yaw, 0.f)); } } };
		auto Say = [this](const TCHAR* What)
		{
			if (const APWPlayerCharacter* H = Hero())
			{
				Note(FString::Printf(TEXT("FEEL %s: speed %.0f (down %.0f), lean %s, shake %.2f, view %.0f, hard landings %d, cracks %d"), What, H->GetVelocity().Size(), -H->GetVelocity().Z,
					*H->GetLean().ToCompactString(), H->GetCameraShake(), H->GetViewWidth(), H->GetNumHardLandings(), PWFeel::GetNumCracks()));
			}
			Shot(FString::Printf(TEXT("F_%s"), What));
		};
		Add(TEXT("Feel probe: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			H->AddDamageResistance(0.99f, 600.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			UPWCombatLibrary::bAlwaysHit = true;
			Drive = FVector::ZeroVector;
			TeleportHero(FeelHome);
			static FTimerHandle DriveTimer;
			GetWorld()->GetTimerManager().SetTimer(DriveTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { if (APWPlayerCharacter* Now = Hero()) { if (!Drive.IsZero()) { Now->AddMovementInput(Drive, 1.f); } } }), 0.004f, true);
		});
		// The dust and impact effects to choose from, four at a time.
		#define PWIB TEXT("/Game/InfinityBladeEffects/Effects/")
		static const TCHAR* const Puffs[] = {
			PWIB TEXT("FX_Combat_Base/Notifies/P_FootSteps_Run.P_FootSteps_Run"), PWIB TEXT("FX_Ambient/Fog/P_SmokePuff.P_SmokePuff"), PWIB TEXT("FX_Ambient/Fog/P_Dust_Heavy.P_Dust_Heavy"), PWIB TEXT("FX_Cines/cinema03/P_CIN_Dust_drag_01.P_CIN_Dust_drag_01"),
			PWIB TEXT("FX_Combat_Base/Impact/P_Impact_Enemy_Strong.P_Impact_Enemy_Strong"), PWIB TEXT("FX_Combat_Base/Impact/P_Impact_Player_Strong.P_Impact_Player_Strong"), PWIB TEXT("FX_Combat_Base/Impact/P_ImpactSpark.P_ImpactSpark"), PWIB TEXT("FX_Mobile/Impacts/P_Impact_Enemy_Medium.P_Impact_Enemy_Medium"),
			PWIB TEXT("FX_Cines/Ausar/P_CIN_Ausar_Player_Impact.P_CIN_Ausar_Player_Impact"), PWIB TEXT("FX_Mobile/Impacts/P_Impact_Enemy_Base.P_Impact_Enemy_Base"), PWIB TEXT("FX_Mobile/combat/P_SpearSplit_Impact.P_SpearSplit_Impact"), TEXT("/Game/ParagonGrux/FX/Particles/Abilities/Primary/FX/P_Grux_Melee_ShockwaveImpact.P_Grux_Melee_ShockwaveImpact") };
		#undef PWIB
		for (int32 Batch = 0; Batch < 3; ++Batch)
		{
			Add(TEXT("Feel probe: effects"), 1.5f, [this, Batch, LookFrom]()
			{
				LookFrom(180.f, -12.f);
				for (int32 i = 0; i < 4; ++i)
				{
					const FVector Where = FeelHome + FVector(-450.f, (1.5f - i) * 260.f, Batch == 0 ? 2.f : 60.f);
					FVector Ground = Where, Up;
					PWFeel::FindGround(this, Where, Ground, Up);
					APWPowerVisual::SpawnEffectAsset(this, Puffs[Batch * 4 + i], Batch == 0 ? Ground : Where);
				}
			});
			Add(TEXT("Feel probe: effects early"), 0.15f, [this, Batch]() { Shot(FString::Printf(TEXT("F_fx%d_a"), Batch + 1)); });
			Add(TEXT("Feel probe: effects later"), 0.4f, [this, Batch]() { Shot(FString::Printf(TEXT("F_fx%d_b"), Batch + 1)); });
		}
		Add(TEXT("Feel probe: a jump off a roof"), 4.f, [this, LookFrom]() { LookFrom(205.f, -14.f); if (APWPlayerCharacter* H = Hero()) { H->GetCharacterMovement()->StopMovementImmediately(); H->SetActorLocation(FeelHome + FVector(0.f, 0.f, 1600.f), false, nullptr, ETeleportType::TeleportPhysics); } });
		for (int32 k = 0; k < 14; ++k)
		{
			Add(TEXT("Feel probe: falling"), k == 0 ? 1.0f : 0.12f, [this, k, Say]() { Say(*FString::Printf(TEXT("land_%02d"), k + 1)); });
		}
		// Running, sprinting, Super Speed, with a turn each.
		static const TCHAR* const Gaits[] = { TEXT("run"), TEXT("sprint"), TEXT("speed") };
		for (int32 g = 0; g < 3; ++g)
		{
			Add(TEXT("Feel probe: go"), 1.5f, [this, g, LookFrom]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				RefillHero();
				TeleportHero(FeelHome + FVector(0.f, -250.f, 0.f));
				H->SetSprinting(g == 1);
				if (g == 2) { H->SetTravelSpeed(2000.f); }
				LookFrom(180.f, -10.f);
				Drive = FVector(-1.f, 0.f, 0.f);
			});
			Add(TEXT("Feel probe: straight"), 1.6f, [g, Say]() { Say(*FString::Printf(TEXT("%s_behind"), Gaits[g])); });
			Add(TEXT("Feel probe: from the side"), 0.05f, [LookFrom]() { LookFrom(115.f, -6.f); });
			Add(TEXT("Feel probe: side picture"), 0.5f, [g, Say]() { Say(*FString::Printf(TEXT("%s_side"), Gaits[g])); });
			Add(TEXT("Feel probe: turn"), 0.05f, [LookFrom]() { LookFrom(180.f, -10.f); Drive = FVector(-0.4f, 1.f, 0.f).GetSafeNormal(); });
			Add(TEXT("Feel probe: turning picture"), 0.14f, [g, Say]() { Say(*FString::Printf(TEXT("%s_turn"), Gaits[g])); });
			Add(TEXT("Feel probe: stop"), 0.1f, [this]() { Drive = FVector::ZeroVector; if (APWPlayerCharacter* H = Hero()) { H->SetSprinting(false); H->SetTravelSpeed(0.f); } });
		}
		// Flight.
		Add(TEXT("Feel probe: take off"), 1.5f, [this, LookFrom]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			RefillHero();
			if (!H->IsFlying()) { H->TryActivatePower(H->GetTravelPower()); }
			H->SetActorLocation(FeelHome + FVector(0.f, 0.f, 1200.f), false, nullptr, ETeleportType::TeleportPhysics);
			LookFrom(250.f, -2.f);
		});
		Add(TEXT("Feel probe: hover"), 1.5f, [Say]() { Say(TEXT("fly_hover")); });
		Add(TEXT("Feel probe: fly"), 0.1f, []() { Drive = FVector(-1.f, 0.f, 0.f); });
		Add(TEXT("Feel probe: flying side"), 1.6f, [Say]() { Say(TEXT("fly_side")); });
		Add(TEXT("Feel probe: view from behind"), 0.05f, [LookFrom]() { LookFrom(180.f, -8.f); });
		Add(TEXT("Feel probe: flying behind"), 0.8f, [Say]() { Say(TEXT("fly_behind")); });
		Add(TEXT("Feel probe: bank"), 0.05f, []() { Drive = FVector(0.f, 1.f, 0.f); });
		Add(TEXT("Feel probe: banking"), 0.13f, [Say]() { Say(TEXT("fly_bank_a")); });
		Add(TEXT("Feel probe: banking on"), 0.1f, [Say]() { Say(TEXT("fly_bank_b")); });
		Add(TEXT("Feel probe: land again"), 0.1f, [this]() { Drive = FVector::ZeroVector; if (APWPlayerCharacter* H = Hero()) { if (H->IsFlying()) { H->TryActivatePower(H->GetTravelPower()); } TeleportHero(FeelHome); } });
		// Finishing blows: one of each kind of villain.
		struct FFall { EPWEnemyRank Rank; EPWFaction Faction; const TCHAR* Name; };
		static const FFall Falls[] = { { EPWEnemyRank::MeleeMinion, EPWFaction::Scrap, TEXT("scrap_melee") }, { EPWEnemyRank::RangedMinion, EPWFaction::Scrap, TEXT("scrap_ranged") }, { EPWEnemyRank::Lieutenant, EPWFaction::Scrap, TEXT("scrap_lt") },
			{ EPWEnemyRank::MeleeMinion, EPWFaction::Gilt, TEXT("gilt_melee") }, { EPWEnemyRank::RangedMinion, EPWFaction::Gilt, TEXT("gilt_ranged") }, { EPWEnemyRank::Lieutenant, EPWFaction::Gilt, TEXT("gilt_lt") }, { EPWEnemyRank::Siege, EPWFaction::Gilt, TEXT("gilt_siege") },
			{ EPWEnemyRank::MeleeMinion, EPWFaction::Hollow, TEXT("hollow_melee") }, { EPWEnemyRank::Lieutenant, EPWFaction::Hollow, TEXT("hollow_lt") }, { EPWEnemyRank::Boss, EPWFaction::Scrap, TEXT("boss") }, { EPWEnemyRank::Boss, EPWFaction::Gilt, TEXT("gilt_boss") } };
		for (const FFall& Fall : Falls)
		{
			Add(TEXT("Feel probe: a villain"), 2.0f, [this, Fall, LookFrom]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				TeleportHero(FeelHome);
				H->SetActorRotation(FRotator(0.f, 180.f, 0.f));
				LookFrom(205.f, -10.f);
				const FTransform At(FRotator::ZeroRotator, FeelHome + FVector(-320.f, 0.f, 60.f));
				APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
				if (!V) { return; }
				V->SetupEnemy(Fall.Rank, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), Fall.Faction);
				V->FinishSpawning(At);
				V->Stun(30.f);
				Dummy = V;
			});
			Add(TEXT("Feel probe: a heavy hit"), 1.2f, [this]() { if (Dummy.IsValid()) { Dummy->SetMaxVitals(5000.f, 100.f, true); UPWCombatLibrary::ApplyDamage(Hero(), Dummy.Get(), 60.f); } });
			Add(TEXT("Feel probe: hit picture"), 0.06f, [this, Fall, Say]() { Note(FString::Printf(TEXT("FEEL %s: weight %.2f, paused %d"), Fall.Name, Dummy.IsValid() ? Dummy->GetLastHitWeight() : 0.f, Dummy.IsValid() && Dummy->IsHitPaused())); Say(*FString::Printf(TEXT("%s_1hit"), Fall.Name)); });
			Add(TEXT("Feel probe: the last blow"), 0.6f, [this]() { if (Dummy.IsValid()) { Dummy->SetMaxVitals(40.f, 100.f, true); UPWCombatLibrary::ApplyDamage(Hero(), Dummy.Get(), 60.f); } });
			Add(TEXT("Feel probe: thrown"), 0.3f, [Fall, Say]() { Say(*FString::Printf(TEXT("%s_2thrown"), Fall.Name)); });
			Add(TEXT("Feel probe: down"), 1.3f, [this, Fall, Say]()
			{
				if (Dummy.IsValid()) { Note(FString::Printf(TEXT("FEEL %s: dead %d thrown %d (could %d), body is %.0f from where it stood, %.0f below"), Fall.Name, Dummy->IsDead(), Dummy->IsBodyThrown(), Dummy->CanThrowBody(), FVector::Dist2D(Dummy->GetMesh()->Bounds.Origin, Dummy->GetActorLocation()), Dummy->GetActorLocation().Z - Dummy->GetMesh()->Bounds.Origin.Z)); }
				Say(*FString::Printf(TEXT("%s_3down"), Fall.Name));
			});
			Add(TEXT("Feel probe: clear away"), 0.2f, []() { if (Dummy.IsValid()) { Dummy->Destroy(); } });
		}
		Add(TEXT("Done"), 1.5f, [this]() { Drive = FVector::ZeroVector; });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWLightProbe")))
	{
		// A gallery, not a test: what lights the level, then the same views of the city for a person to compare.
		Add(TEXT("Light probe: what the level has"), 20.f, [this]()
		{
			if (GM()) { GM()->CancelEvents(); }
			if (const APWCityLook* Look = APWCityLook::Get(this)) { for (const FString& Line : Look->DescribeLevel()) { Note(TEXT("LIGHT ") + Line); } }
			APWPlayerCharacter* H = Hero();
			if (!H) { return; }
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			H->AddDamageResistance(0.99f, 600.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
		});
		static FVector Home;
		static float HomeYaw = 0.f;
		const int32 NumLooks = FMath::Max(1, GetDefault<UPWAssetSettings>()->CityLooks.Num());
		for (int32 i = 0; i < NumLooks; ++i)
		{
			Add(TEXT("Light probe: switch look"), 1.f, [this, i]()
			{
				APWPlayerCharacter* H = Hero();
				APWCityLook* Look = APWCityLook::Get(this);
				if (!H || !Look) { return; }
				if (i == 0) { Home = H->GetActorLocation(); HomeYaw = H->GetControlRotation().Yaw; }
				Look->SetLook(i);
				if (H->IsFlying()) { H->TryActivatePower(H->GetTravelPower()); }
				TeleportHero(Home);
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-8.f, HomeYaw, 0.f)); }
				Note(FString::Printf(TEXT("LIGHT look %d %s: sun height %.0f, sun brightness %.2f, grade %d"), i + 1, *Look->GetLookName(i), Look->GetSunHeight(), Look->GetSunBrightness(), Look->IsGradeOn()));
			});
			Add(TEXT("Light probe: street"), 3.f, [this, i]()
			{
				extern ENGINE_API float GAverageFPS;
				Note(FString::Printf(TEXT("LIGHT look %d: %.0f frames a second, camera yaw %.0f"), i + 1, GAverageFPS, HomeYaw));
				Shot(FString::Printf(TEXT("L%d_a_street"), i + 1));
			});
			Add(TEXT("Light probe: turn round"), 0.5f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				if (H && H->GetController()) { H->GetController()->SetControlRotation(FRotator(-4.f, HomeYaw + 180.f, 0.f)); }
			});
			Add(TEXT("Light probe: other way"), 1.5f, [this, i]() { Shot(FString::Printf(TEXT("L%d_b_other_way"), i + 1)); });
			Add(TEXT("Light probe: power"), 0.5f, [this, Burst]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				RefillHero();
				H->GetController()->SetControlRotation(FRotator(-8.f, HomeYaw, 0.f));
				H->TryActivatePower(Burst);
			});
			Add(TEXT("Light probe: power picture"), 0.45f, [this, i]() { Shot(FString::Printf(TEXT("L%d_c_power"), i + 1)); });
			Add(TEXT("Light probe: go up"), 0.8f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				if (!H->IsFlying()) { H->TryActivatePower(H->GetTravelPower()); }
				H->SetActorLocation(Home + FVector(0.f, 0.f, 6000.f), false, nullptr, ETeleportType::TeleportPhysics);
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-22.f, HomeYaw, 0.f)); }
			});
			Add(TEXT("Light probe: from above"), 2.f, [this, i]() { Shot(FString::Printf(TEXT("L%d_d_above"), i + 1)); });
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWHeroLooksProbe")))
	{
		// A gallery, not a test: the hero turned to the camera and put through every plain animation in the hero pack,
		// two pictures each. The report says how long each one is and whether it takes over the whole body.
		static const TCHAR* const Names[] = { TEXT("Ability_E"), TEXT("Ability_E_Land"), TEXT("Ability_Q"), TEXT("Ability_R_Alt"), TEXT("Ability_R_Alt_Loop"), TEXT("Bound"), TEXT("Cast"), TEXT("Cast_MSA"), TEXT("Death"), TEXT("Death_Fwd_Proto"), TEXT("HitReact_Bwd"), TEXT("HitReact_Fwd"), TEXT("HitReact_Left"), TEXT("HitReact_Right"), TEXT("KnockBack"), TEXT("KnockBack_BWD"), TEXT("LevelStart"), TEXT("Primary_Attack_A_Fast"), TEXT("Primary_Attack_A_Medium"), TEXT("Primary_Attack_A_Slow"), TEXT("Primary_Attack_B_Fast"), TEXT("Primary_Attack_B_Slow"), TEXT("Primary_Attack_C_Fast"), TEXT("Primary_Attack_C_Slow"), TEXT("Primary_Attack_D_Fast"), TEXT("Primary_Attack_D_Slow"), TEXT("Recall"), TEXT("Respawn"), TEXT("RMB_Intro"), TEXT("RMB_Loop"), TEXT("RMB_Pull"), TEXT("RMB_Throw"), TEXT("R_Ability_Intro"), TEXT("R_Ability_Loop"), TEXT("Stun_Loop"), TEXT("Stun_Start"), TEXT("VictoryPose_1"), TEXT("Jump_Land"), TEXT("JumpPad") };
		Add(TEXT("Hero looks: set up"), 20.f, [this]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM()) { return; }
			GM()->CancelEvents();
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
			RefillHero();
			H->AddDamageResistance(0.99f, 600.f);
			APWEnemyCharacter* Probe = SpawnKeyTarget(); // finds a clear direction and turns the camera to it
			if (Probe) { Probe->Destroy(); }
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
		});
		for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
		{
			Add(TEXT("Hero looks: play"), 1.6f, [this, i]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				const FString Name = Names[i];
				UAnimSequence* S = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Animations/%s.%s"), *Name, *Name));
				if (!S) { Note(FString::Printf(TEXT("LOOKS HERO %02d %s: MISSING"), i + 1, *Name)); return; }
				H->SetActorRotation(FRotator(0.f, H->GetControlRotation().Yaw + 150.f, 0.f));
				const bool bPlayed = H->PlayHeroSequence(S, 0.1f, 0.2f, 1, 0.f, EPWHeroAnim::Cast) != nullptr;
				Note(FString::Printf(TEXT("LOOKS HERO %02d %s: length=%.2f additive=%d fullbody=%d rootmotion=%d played=%d"), i + 1, *Name, S->GetPlayLength(), S->IsValidAdditive(), APWPlayerCharacter::HasFullBodyCurve(S), S->HasRootMotion(), bPlayed));
			});
			Add(TEXT("Hero looks: first picture"), 0.35f, [this, i]() { Shot(FString::Printf(TEXT("h%02d_a_%s"), i + 1, Names[i])); });
			Add(TEXT("Hero looks: second picture"), 0.55f, [this, i]() { Shot(FString::Printf(TEXT("h%02d_b_%s"), i + 1, Names[i])); });
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWLooksProbe")))
	{
		// A gallery, not a test: every villain type lined up in front of the camera and put through its animations
		// (idle, attack, flinch, held, knocked back, defeated), then the asset packs' effects four at a time.
		// The pictures are for a person to look at; the report says what each villain has to play.
		static TArray<TWeakObjectPtr<APWEnemyCharacter>> Row;
		static FVector Origin, Fwd, Right;
		struct FKind { EPWEnemyRank Rank; EPWFaction Faction; };
		static const FKind Kinds[] = {
			{ EPWEnemyRank::MeleeMinion, EPWFaction::Scrap }, { EPWEnemyRank::RangedMinion, EPWFaction::Scrap }, { EPWEnemyRank::Lieutenant, EPWFaction::Scrap }, { EPWEnemyRank::Siege, EPWFaction::Scrap },
			{ EPWEnemyRank::MeleeMinion, EPWFaction::Gilt }, { EPWEnemyRank::RangedMinion, EPWFaction::Gilt }, { EPWEnemyRank::Lieutenant, EPWFaction::Gilt }, { EPWEnemyRank::Siege, EPWFaction::Gilt },
			{ EPWEnemyRank::MeleeMinion, EPWFaction::Hollow }, { EPWEnemyRank::RangedMinion, EPWFaction::Hollow }, { EPWEnemyRank::Lieutenant, EPWFaction::Hollow }, { EPWEnemyRank::Monster, EPWFaction::Scrap },
		};
		auto Slot = [](int32 i) { return Origin + Fwd * 650.f + Right * (-390.f + 260.f * i); };
		for (int32 Group = 0; Group < 3; ++Group)
		{
			Add(TEXT("Looks: line up"), Group == 0 ? 20.f : 2.5f, [this, Group, Slot]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H || !GM()) { return; }
				GM()->CancelEvents();
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
				RefillHero();
				H->AddDamageResistance(0.99f, 600.f);
				if (Group == 0)
				{
					APWEnemyCharacter* Probe = SpawnKeyTarget(); // finds a clear direction and turns the camera to it
					if (Probe) { Probe->Destroy(); }
					Origin = H->GetActorLocation();
					Fwd = FRotator(0.f, H->GetControlRotation().Yaw, 0.f).Vector();
					Right = FRotator(0.f, H->GetControlRotation().Yaw + 90.f, 0.f).Vector();
				}
				if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
				Row.Reset();
				for (int32 i = 0; i < 4; ++i)
				{
					const FKind& Kind = Kinds[Group * 4 + i];
					const FTransform At(FRotator(0.f, (-Fwd).Rotation().Yaw + 35.f, 0.f), Slot(i) + FVector(0.f, 0.f, Kind.Rank == EPWEnemyRank::Monster ? 160.f : 40.f));
					APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
					if (!V) { continue; }
					V->SetupEnemy(Kind.Rank, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), Kind.Faction);
					V->FinishSpawning(At);
					if (AController* C = V->GetController()) { C->UnPossess(); C->Destroy(); } // a model on a stand: it does nothing by itself
					Row.Add(V);
					Note(FString::Printf(TEXT("LOOKS %d.%d %s: simple=%d attacks=%d hits=%d deaths=%d stun=%d knock=%d"), Group + 1, i + 1, *V->GetCharacterName().ToString(),
						V->IsUsingSimpleAnim(), V->GetNumSimpleAttacks(), V->GetNumSimpleHits(), V->GetNumSimpleDeaths(), V->HasSimpleStun(), V->HasSimpleKnock()));
				}
			});
			Add(TEXT("Looks: idle"), 1.2f, [this, Group]() { Shot(FString::Printf(TEXT("a%d_1_idle"), Group + 1)); });
			Add(TEXT("Looks: something to do"), 0.3f, [this]() { for (auto& V : Row) { if (V.IsValid()) { Note(FString::Printf(TEXT("LOOKS emote: %s has %d, played=%d"), *V->GetCharacterName().ToString(), V->GetNumSimpleEmotes(), V->PlayIdleEmote())); } } });
			Add(TEXT("Looks: emote picture"), 1.6f, [this, Group]() { Shot(FString::Printf(TEXT("a%d_1b_emote"), Group + 1)); for (auto& V : Row) { if (V.IsValid()) { V->StopIdleEmote(); } } });
			Add(TEXT("Looks: attack"), 0.4f, [this]() { for (auto& V : Row) { if (V.IsValid()) { V->PlayMontageByKey(V->GetRank() == EPWEnemyRank::Monster ? TEXT("BossSlam") : TEXT("MinionMelee")); } } });
			Add(TEXT("Looks: attack picture"), 0.45f, [this, Group]()
			{
				for (auto& V : Row) { const UPWSimpleAnimInstance* A = V.IsValid() ? V->GetSimpleAnim() : nullptr; Note(FString::Printf(TEXT("LOOKS attack: %s tracks=%d layer=%s"), A ? *GetNameSafe(A->GetCurrentSequence()) : TEXT("-"), A ? A->GetNumTracks() : 0, A ? *GetNameSafe(A->GetOverlay()) : TEXT("-"))); }
				Shot(FString::Printf(TEXT("a%d_2_attack"), Group + 1));
			});
			Add(TEXT("Looks: flinch"), 1.6f, [this]() { for (auto& V : Row) { if (V.IsValid()) { V->OnDamaged(5.f, Hero()); } } });
			Add(TEXT("Looks: flinch picture"), 0.2f, [this, Group]()
			{
				for (auto& V : Row) { const UPWSimpleAnimInstance* A = V.IsValid() ? V->GetSimpleAnim() : nullptr; Note(FString::Printf(TEXT("LOOKS flinch: %s layer=%s"), A ? *GetNameSafe(A->GetCurrentSequence()) : TEXT("-"), A ? *GetNameSafe(A->GetOverlay()) : TEXT("-"))); }
				Shot(FString::Printf(TEXT("a%d_3_flinch"), Group + 1));
			});
			Add(TEXT("Looks: held"), 1.2f, [this]() { for (auto& V : Row) { if (V.IsValid()) { V->Stun(1.6f); } } });
			Add(TEXT("Looks: held picture"), 0.8f, [this, Group]()
			{
				for (auto& V : Row) { const UPWSimpleAnimInstance* A = V.IsValid() ? V->GetSimpleAnim() : nullptr; Note(FString::Printf(TEXT("LOOKS held: %s"), A ? *GetNameSafe(A->GetCurrentSequence()) : TEXT("-"))); }
				Shot(FString::Printf(TEXT("a%d_4_held"), Group + 1));
			});
			Add(TEXT("Looks: knocked back"), 1.6f, [this]()
			{
				for (auto& V : Row) { const UPWSimpleAnimInstance* A = V.IsValid() ? V->GetSimpleAnim() : nullptr; Note(FString::Printf(TEXT("LOOKS after hold: %s action=%d"), A ? *GetNameSafe(A->GetCurrentSequence()) : TEXT("-"), A ? A->IsActionPlaying() : 0)); }
				for (auto& V : Row) { if (V.IsValid()) { V->OnKnockedBack(700.f, 400.f); } }
			});
			Add(TEXT("Looks: knocked back picture"), 0.4f, [this, Group]() { Shot(FString::Printf(TEXT("a%d_5_knock"), Group + 1)); });
			Add(TEXT("Looks: defeated"), 2.0f, [this]() { for (auto& V : Row) { if (V.IsValid()) { V->HandleDeath(Hero()); } } });
			Add(TEXT("Looks: defeated picture"), 1.8f, [this, Group]() { Shot(FString::Printf(TEXT("a%d_6_defeated"), Group + 1)); });
		}

		struct FFx { const TCHAR* Name; const TCHAR* Path; };
		#define PWM TEXT("/Game/ParagonMinions/FX/Particles/")
		#define PWG TEXT("/Game/ParagonGrux/FX/Particles/")
		#define PWP TEXT("/Game/ParagonPhase/FX/Particles/")
		static const FFx Effects[] = {
			{ TEXT("MinionMuzzle"), PWM TEXT("Minions/Shared/P_MinionMuzzle.P_MinionMuzzle") }, { TEXT("SiegeMuzzle"), PWM TEXT("Minions/Shared/P_Minion_Seige_Muzzle.P_Minion_Seige_Muzzle") },
			{ TEXT("MinionMeleeImpact"), PWM TEXT("Minions/Shared/P_Minion_Melee_Impact.P_Minion_Melee_Impact") }, { TEXT("ImpactDefault(now)"), PWM TEXT("Minions/Minion_melee/FX/Impacts/P_Minion_Impact_Default.P_Minion_Impact_Default") },

			{ TEXT("BiteImpact"), PWM TEXT("Buffs/Buff_Black/Abilities/MeleeAttack/FX/P_BiteAttack_Impact.P_BiteAttack_Impact") }, { TEXT("SpitMuzzle"), PWM TEXT("Buffs/Buff_Black/Abilities/RangedAttack/FX/P_SpitAttack_MuzzleFlash.P_SpitAttack_MuzzleFlash") },
			{ TEXT("SpitImpactBlack"), PWM TEXT("Buffs/Buff_Black/Abilities/RangedAttack/FX/P_Spit_Attack_Impact.P_Spit_Attack_Impact") }, { TEXT("SpitImpactBlue"), PWM TEXT("Buffs/Buff_Blue/FX/P_Spit_Attack_Impact.P_Spit_Attack_Impact") },

			{ TEXT("RedMeleeImpact"), PWM TEXT("Buffs/Buff_Red/FX/P_Buff_Red_Melee_Impact.P_Buff_Red_Melee_Impact") }, { TEXT("GreenMeleeImpact"), PWM TEXT("Buffs/Buff_Green/FX/P_Buff_Green_Melee_Impact.P_Buff_Green_Melee_Impact") },
			{ TEXT("BlackMeleeImpact"), PWM TEXT("Buffs/Buff_Black_V2/FX/P_Buff_Black_Melee_Impact.P_Buff_Black_Melee_Impact") }, { TEXT("RedBigSmash(now)"), PWM TEXT("Buffs/Buff_Red/FX/P_Buff_Red_BigSmash_Impact.P_Buff_Red_BigSmash_Impact") },

			{ TEXT("MeleeChunks"), PWM TEXT("Minions/Minion_melee/FX/Death/P_MeleeMinion_Chunks_Ranged.P_MeleeMinion_Chunks_Ranged") }, { TEXT("RangedChunks"), PWM TEXT("Minions/Minion_melee/FX/Death/P_RangedMinion_Chunks3.P_RangedMinion_Chunks3") },
			{ TEXT("SuperChunks"), PWM TEXT("Minions/Minion_Super/FX/Death/P_SuperMinion_Chunks.P_SuperMinion_Chunks") }, { TEXT("SiegeChunks"), PWM TEXT("Minions/Minion_Siege/FX/Death/P_SiegeMinion_Chunks.P_SiegeMinion_Chunks") },

			{ TEXT("DeathDefault"), PWM TEXT("SharedGameplay/States/Death/FX/P_Death_Default.P_Death_Default") }, { TEXT("DeathBuff"), PWM TEXT("SharedGameplay/States/Death/FX/P_Death_Buff.P_Death_Buff") },
			{ TEXT("BugDeath"), PWM TEXT("Buffs/Buff_Blue/FX/P_Buff_Bug_Death.P_Buff_Bug_Death") }, { TEXT("JungleChunks"), PWM TEXT("Buffs/Buff_White/FX/P_JungleMinion_DeathChunks.P_JungleMinion_DeathChunks") },

			{ TEXT("StunnedLoop"), PWM TEXT("SharedGameplay/States/Stun/P_StunnedLoop.P_StunnedLoop") }, { TEXT("StunnedActivation"), PWM TEXT("SharedGameplay/States/Stun/P_StunnedActivation.P_StunnedActivation") },
			{ TEXT("LevelUp"), PWM TEXT("SharedGameplay/States/LevelUp/P_LevelUp.P_LevelUp") }, { TEXT("ShieldActivated"), PWM TEXT("SharedGameplay/States/Shield/P_Shield_Activated.P_Shield_Activated") },

			{ TEXT("HealthRegen"), PWM TEXT("PlayerBuffs/P_DroppedBuff_HealthRegen.P_DroppedBuff_HealthRegen") }, { TEXT("ManaGain"), PWM TEXT("SharedGameplay/States/Mana/P_ManaGain.P_ManaGain") },
			{ TEXT("SpeedBuff"), PWM TEXT("SharedGameplay/States/Speed/P_Shared_SpeedBuff.P_Shared_SpeedBuff") }, { TEXT("Weakness"), PWM TEXT("SharedGameplay/States/Weakness/P_Weakness.P_Weakness") },

			{ TEXT("Poison"), PWM TEXT("SharedGameplay/States/Poison/P_Poison.P_Poison") }, { TEXT("SlowHeroes"), PWM TEXT("SharedGameplay/States/Slow/P_Slow_Heroes.P_Slow_Heroes") },
			{ TEXT("MinionSpawn"), PWM TEXT("Minions/Shared/P_MinionSpawn.P_MinionSpawn") }, { TEXT("DeathDirBlast"), PWM TEXT("SharedGameplay/States/Death/FX/P_Death_Dir_Blast.P_Death_Dir_Blast") },

			{ TEXT("GruxRoar"), PWG TEXT("Abilities/Ultimate/FX/Rework/P_GruxUlt_Roar.P_GruxUlt_Roar") }, { TEXT("GruxShockwaveImpact"), PWG TEXT("Abilities/Primary/FX/P_Grux_Melee_ShockwaveImpact.P_Grux_Melee_ShockwaveImpact") },
			{ TEXT("GruxKnockup"), PWG TEXT("Abilities/HardKnocks/FX/P_Grux_Knockup.P_Grux_Knockup") }, { TEXT("StampedeCast"), PWG TEXT("Abilities/Stampede/FX/P_Stampede_Cast.P_Stampede_Cast") },

			{ TEXT("PhaseUlt"), PWP TEXT("Abilities/Ultimate/FX/P_PhaseUlt.P_PhaseUlt") }, { TEXT("PhaseUltEnd"), PWP TEXT("Abilities/Ultimate/FX/P_PhaseUltEnd.P_PhaseUltEnd") },
			{ TEXT("FlashImpact"), PWP TEXT("Abilities/Flash/FX/P_FlashImpact.P_FlashImpact") }, { TEXT("PhaseFlash(now)"), PWP TEXT("Abilities/Flash/FX/P_PhaseFlash.P_PhaseFlash") },

			{ TEXT("LinkCast"), PWP TEXT("Abilities/Link/FX/P_PhaseLinkCast.P_PhaseLinkCast") }, { TEXT("HandFlash"), PWP TEXT("P_Phase_HandFlash.P_Phase_HandFlash") },
			{ TEXT("LinkSelf"), PWP TEXT("Abilities/Link/FX/P_PhaseLinkSelf.P_PhaseLinkSelf") }, { TEXT("UltAura"), PWP TEXT("Abilities/Beam/FX/P_PhaseUltAura.P_PhaseUltAura") },

			{ TEXT("PH_Shockwave"), PWM TEXT("Minions/Prime_Helix/Abilities/SpecialAttack2/FX/P_PH_Shockwave.P_PH_Shockwave") }, { TEXT("PrimeGroundFist"), PWM TEXT("Minions/Prime_Helix/Abilities/SpecialAttack3/FX/P_Prime_Ground_Fist_Impact.P_Prime_Ground_Fist_Impact") },
			{ TEXT("DragonFireballImpact"), PWM TEXT("Minions/Dragon/FX/P_Dragon_FireBall_CharacterImpact.P_Dragon_FireBall_CharacterImpact") }, { TEXT("DragonMuzzle"), PWM TEXT("Minions/Dragon/FX/P_Dragon_Fireball_MuzzleFlash.P_Dragon_Fireball_MuzzleFlash") },

			{ TEXT("PhaseBeam(->right)"), PWP TEXT("Abilities/Beam/FX/P_PhaseBeam.P_PhaseBeam") }, { TEXT("BeamEnd"), PWP TEXT("Abilities/Beam/FX/P_BeamEnd.P_BeamEnd") },
			{ TEXT("PrimaryCastL"), PWP TEXT("Abilities/Primary/FX/P_PhasePrimaryCastL.P_PhasePrimaryCastL") }, { TEXT("BuffReceived"), PWM TEXT("PlayerBuffs/P_CarriedBuff_Received.P_CarriedBuff_Received") },
		};
		#undef PWM
		#undef PWG
		#undef PWP
		const int32 NumBatches = UE_ARRAY_COUNT(Effects) / 4;
		for (int32 Batch = 0; Batch < NumBatches; ++Batch)
		{
			Add(TEXT("Looks: effects"), Batch == 0 ? 3.f : 1.6f, [this, Batch, Slot]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H) { return; }
				if (Batch == 0) { for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } } }
				if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
				FString Names;
				for (int32 i = 0; i < 4; ++i)
				{
					const FFx& Fx = Effects[Batch * 4 + i];
					UParticleSystemComponent* Made = APWPowerVisual::SpawnEffectAsset(H, Fx.Path, Slot(i), FRotator::ZeroRotator);
					if (Made && FCString::Strstr(Fx.Name, TEXT("PhaseBeam")))
					{
						for (int32 Emitter = 0; Emitter < 8; ++Emitter)
						{
							Made->SetBeamSourcePoint(Emitter, Slot(i) + FVector(0.f, 0.f, 60.f), 0);
							Made->SetBeamTargetPoint(Emitter, Slot(i) + Right * 240.f + FVector(0.f, 0.f, 60.f), 0);
						}
					}
					Names += FString::Printf(TEXT("%s%s  "), Fx.Name, Made ? TEXT("") : TEXT(" (MISSING)"));
				}
				Note(FString::Printf(TEXT("LOOKS effects %02d, left to right: %s"), Batch + 1, *Names));
			});
			Add(TEXT("Looks: effects picture"), 0.3f, [this, Batch]() { Shot(FString::Printf(TEXT("f%02d_a"), Batch + 1)); });
			Add(TEXT("Looks: effects picture later"), 0.7f, [this, Batch]() { Shot(FString::Printf(TEXT("f%02d_b"), Batch + 1)); });
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWCityProbe")))
	{
		// Another short run: a level 10 hero, nearly impossible to hurt, fights every street gang in the city in turn
		// with the three starting powers. A gang that is not beaten in 45 seconds is a stalled fight: the report says
		// which villains were left and what they were doing. (Add -PWLiveBehaviours for all three factions.)
		for (int32 Round = 0; Round < 9; ++Round) // three times round the city: with -PWLiveBehaviours the factions change each time
		{
			Add(TEXT("City probe: fight"), Round == 0 ? 20.f : 3.f, [this, Round]()
			{
				APWPlayerCharacter* H = Hero();
				APWPlayerState* PS = HeroState();
				ProbeGang = 0;
				if (!H || !PS || !GM()) { return; }
				GM()->CancelEvents();
				int32 Guard = 0;
				while (PS->GetHeroLevel() < 10 && Guard++ < 40) { PS->AddXP(PS->GetXPForNextLevel()); }
				while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
				TArray<APWEnemySpawnGroup*> Groups;
				for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { if (!It->IsMissionTarget()) { Groups.Add(*It); } }
				Groups.Sort([](const APWEnemySpawnGroup& A, const APWEnemySpawnGroup& B) { return A.GetName() < B.GetName(); });
				if (Groups.Num() == 0) { StreetGroup = nullptr; return; }
				APWEnemySpawnGroup* Group = Groups[Round % Groups.Num()];
				StreetGroup = Group;
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
				Group->SpawnGroup();
				const TArray<APWEnemyCharacter*> Gang = AliveMembers(Group);
				ProbeGang = Gang.Num();
				FString Names;
				for (const APWEnemyCharacter* E : Gang) { Names += E->GetCharacterName().ToString() + TEXT(", "); }
				Note(FString::Printf(TEXT("fight %d, gang %d of %d (%s) at %s: %d villains: %s"), Round + 1, Round % Groups.Num() + 1, Groups.Num(), *Group->GetName(), *Group->GetActorLocation().ToCompactString(), ProbeGang, *Names));
				if (ProbeGang == 0) { return; }
				RefillHero();
				H->BreakFree(60.f);
				H->AddDamageResistance(0.95f, 60.f);
				const FVector Centre = Group->GetCentreSpot(88.f);
				if (!PlaceProbeHero(Centre, 1100.f)) { Note(TEXT("no open street in view of the gang: hero placed blind")); TeleportHero(Centre + (H->GetActorLocation() - Centre).GetSafeNormal2D() * 1100.f); }
				UPWCombatLibrary::bAlwaysHit = false;
				UPWCombatLibrary::bResonance = true;
				ProbeOutcome = 0;
				ProbeStart = GetWorld()->GetTimeSeconds();
				GetWorld()->GetTimerManager().SetTimer(ProbeTimer, this, &UPWSelfTestSubsystem::ProbeTick, 0.25f, true);
			});
			Add(TEXT("City probe: result"), 45.f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				APWEnemySpawnGroup* Group = StreetGroup.Get();
				GetWorld()->GetTimerManager().ClearTimer(ProbeTimer);
				if (!H || !Group || ProbeGang == 0) { return; }
				if (ProbeOutcome == 1) { Note(FString::Printf(TEXT("PROBE: cleared in %.0f s"), ProbeEnd - ProbeStart)); }
				else
				{
					Note(FString::Printf(TEXT("PROBE: STALLED - %d of %d villains left after 45 s (hero at %s, %.0f%% health)"), AliveMembers(Group).Num(), ProbeGang, *H->GetActorLocation().ToCompactString(), 100.f * H->GetHealth() / FMath::Max(1.f, H->GetMaxHealth())));
					NoteSurvivors(Group);
				}
				for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
				AimTarget = nullptr;
				RefillHero();
			});
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("PWNewPlayerProbe")))
	{
		// A different, short run: a bot plays a brand-new hero through its first fights (two street gangs, then the
		// first mission's boss gang) with the three starting powers and real dice. Nothing is checked; the report
		// gets one BALANCE line per fight.
		for (int32 Round = 0; Round < 3; ++Round)
		{
			Add(TEXT("New player: fight"), Round == 0 ? 20.f : 6.f, [this, Round]()
			{
				APWPlayerCharacter* H = Hero();
				if (!H || !GM()) { return; }
				GM()->CancelEvents();
				APWEnemySpawnGroup* Group = nullptr;
				if (Round == 2)
				{
					Group = FindGroup(true);
				}
				else
				{
					// The street gang nearest the contact: the one a new player meets first.
					FVector Home = H->GetActorLocation();
					{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { Home = Contact->GetActorLocation(); } }
					for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
					{
						if (!It->IsMissionTarget() && (!Group || FVector::DistSquared(It->GetActorLocation(), Home) < FVector::DistSquared(Group->GetActorLocation(), Home))) { Group = *It; }
					}
				}
				StreetGroup = Group;
				if (!Group) { Note(TEXT("no gang found")); ProbeGang = 0; return; }
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId() && It->GetSpawnGroup() != Group) { It->Destroy(); } }
				if (AliveMembers(Group).Num() == 0) { Group->SpawnGroup(); }
				const TArray<APWEnemyCharacter*> Gang = AliveMembers(Group);
				ProbeGang = Gang.Num();
				Note(FString::Printf(TEXT("%s: level %d hero (%.0f health) against %d villains"), Round == 2 ? TEXT("first mission's boss gang") : TEXT("street gang by the contact"), H->GetCharacterLevel(), H->GetMaxHealth(), ProbeGang));
				for (APWEnemyCharacter* E : Gang) { Note(Describe(E)); }
				if (ProbeGang == 0) { return; }
				RefillHero();
				H->ClearDamageResistance();
				H->BreakFree(0.f);
				H->ClearResonance();
				const FVector Centre = Group->GetCentreSpot(88.f);
				if (!PlaceProbeHero(Centre, 1100.f)) { Note(TEXT("no open street in view of the gang: hero placed blind")); TeleportHero(Centre + (H->GetActorLocation() - Centre).GetSafeNormal2D() * 1100.f); }
				UPWCombatLibrary::bAlwaysHit = false;
				UPWCombatLibrary::bResonance = true;
				ProbeOutcome = 0;
				ProbeStart = GetWorld()->GetTimeSeconds();
				GetWorld()->GetTimerManager().SetTimer(ProbeTimer, this, &UPWSelfTestSubsystem::ProbeTick, 0.25f, true);
			});
			Add(TEXT("New player: result"), 60.f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				APWEnemySpawnGroup* Group = StreetGroup.Get();
				GetWorld()->GetTimerManager().ClearTimer(ProbeTimer);
				if (!H || !Group || ProbeGang == 0) { return; }
				const int32 Left = AliveMembers(Group).Num();
				if (ProbeOutcome == 1) { Note(FString::Printf(TEXT("BALANCE: won in %.0f s with %.0f%% health left (hero now level %d)"), ProbeEnd - ProbeStart, ProbeHealthLeft * 100.f, H->GetCharacterLevel())); }
				else if (ProbeOutcome == 2) { Note(FString::Printf(TEXT("BALANCE: beaten after %.0f s (gang of %d, %d still standing)"), ProbeEnd - ProbeStart, ProbeGang, ProbeLeft)); }
				else { Note(FString::Printf(TEXT("BALANCE: still fighting after 60 s: %d of %d villains left, hero at %.0f%% health"), Left, ProbeGang, 100.f * H->GetHealth() / FMath::Max(1.f, H->GetMaxHealth()))); }
				NoteSurvivors(Group);
				for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
				AimTarget = nullptr;
				RefillHero();
			});
		}
		Add(TEXT("Done"), 1.5f, [this]() {});
		return;
	}

	Add(TEXT("Spawn state"), 20.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		Check(H != nullptr, TEXT("hero pawn exists"));
		Check(GM() != nullptr, TEXT("game mode is PWGameMode"));
		Check(HeroState() != nullptr, TEXT("player state is PWPlayerState"));
		if (!H) { return; }
		Note(Describe(H));
		Check(!H->IsUsingPlaceholder(), TEXT("hero uses a skeletal mesh (not placeholder)"));
		Check(H->GetMesh()->GetAnimInstance() != nullptr, TEXT("hero has an anim instance"));
		Check(H->GetCharacterMovement()->MovementMode == MOVE_Walking, TEXT("hero is standing on the ground (walking mode)"));
		Check(HeroState() && HeroState()->GetPowers().Num() == 3, TEXT("hero starts with 3 powers"));
		int32 Groups = 0, Enemies = 0, Contacts = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { ++Groups; }
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { ++Enemies; }
		for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { ++Contacts; }
		Note(FString::Printf(TEXT("level has %d spawn groups, %d enemies, %d contacts"), Groups, Enemies, Contacts));
		Check(Groups > 0 && Enemies > 0, TEXT("street enemies spawned at level start"));
		const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		const bool bHasNav = Nav && Nav->GetDefaultNavDataInstance() != nullptr;
		Check(bHasNav, TEXT("level has a navmesh at runtime"));
		if (bHasNav && H)
		{
			FNavLocation Out;
			Check(Nav->ProjectPointToNavigation(H->GetActorLocation(), Out, FVector(200.f, 200.f, 400.f)), TEXT("navmesh covers the hero's spawn point"));
		}
		Shot(TEXT("01_spawn_back"));
	});

	Add(TEXT("Look at hero from the front"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
		if (H && PC)
		{
			PC->SetControlRotation(FRotator(-10.f, H->GetActorRotation().Yaw + 180.f, 0.f));
		}
	});
	Add(TEXT("Front screenshot"), 1.0f, [this]() { Shot(TEXT("02_spawn_front")); });

	Add(TEXT("Help overlay"), 0.3f, [this]()
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
		if (APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr) { HUD->ToggleHelp(); }
	});
	Add(TEXT("Help overlay screenshot"), 0.4f, [this]()
	{
		Shot(TEXT("02b_help"));
	});
	Add(TEXT("Help overlay off"), 0.4f, [this]()
	{
		APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
		if (APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr) { HUD->ToggleHelp(); }
	});
	Add(TEXT("Flight on"), 0.7f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
		if (!H || !PC) { return; }
		PC->SetControlRotation(FRotator(-15.f, H->GetActorRotation().Yaw, 0.f));
		SavedA = H->GetActorLocation().Z;
		SavedB = H->GetEndurance();
		Check(H->TryActivatePower(H->GetTravelPower()), TEXT("Flight activates"));
	});
	Add(TEXT("Flight ascend"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->IsFlying(), TEXT("movement mode is Flying"));
		H->GetCharacterMovement()->Velocity = FVector(0.f, 0.f, 900.f);
	});
	Add(TEXT("Flight check + off"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetActorLocation().Z > SavedA + 80.f, FString::Printf(TEXT("hero rose while flying (%.0f -> %.0f)"), SavedA, H->GetActorLocation().Z));
		Check(H->GetEndurance() < SavedB, FString::Printf(TEXT("flight drains endurance (%.1f -> %.1f)"), SavedB, H->GetEndurance()));
		Shot(TEXT("03_flight"));
		H->TryActivatePower(H->GetTravelPower());
	});
	Add(TEXT("Landed"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(!H->IsFlying(), TEXT("flight toggles off"));
		Check(H->GetCharacterMovement()->MovementMode == MOVE_Walking, TEXT("hero landed back on the ground"));
	});

	Add(TEXT("Teleport into a street group"), 0.3f, [this]()
	{
		StreetGroup = FindGroup(false);
		Check(StreetGroup.IsValid(), TEXT("found a street spawn group with living enemies"));
		if (!StreetGroup.IsValid()) { return; }
		TArray<APWEnemyCharacter*> Alive = AliveMembers(StreetGroup.Get());
		Note(FString::Printf(TEXT("group has %d living members"), Alive.Num()));
		for (APWEnemyCharacter* E : Alive) { Note(Describe(E)); }
		Victim = Alive.Num() > 0 ? Alive.Last() : nullptr; // ranged minions are spawned last
		RefillHero();
		TeleportHero(StreetGroup->GetActorLocation());
		AimTarget = Victim;
		float GroupHP = 0.f;
		for (APWEnemyCharacter* E : Alive) { GroupHP += E->GetHealth(); }
		SavedA = GroupHP;
	});

	Add(TEXT("Mind Bolt"), 1.0f, [this, Bolt]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Note(Describe(H));
		const float Before = H->GetEndurance();
		Note(FString::Printf(TEXT("aim=%s muzzle=%s victim=%s"), *H->GetAimPoint().ToCompactString(), *H->GetMuzzleLocation().ToCompactString(), Victim.IsValid() ? *Victim->GetActorLocation().ToCompactString() : TEXT("-")));
		Check(H->TryActivatePower(Bolt), TEXT("Mind Bolt activates"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Bolt), TEXT("Psychic FX: Bolt draws without collision"));
		Check(FMath::IsNearlyEqual(Before - H->GetEndurance(), 5.f, 0.6f), FString::Printf(TEXT("Mind Bolt costs 5 endurance (spent %.1f)"), Before - H->GetEndurance()));
		Check(H->GetCooldownRemaining(Bolt) > 0.f, TEXT("Mind Bolt goes on cooldown"));
		Check(!H->TryActivatePower(Bolt), TEXT("Mind Bolt cannot fire again while recharging"));
		Shot(TEXT("04_mind_bolt"));
	});

	Add(TEXT("Bolt hit + Psionic Lance"), 1.2f, [this, Lance]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		{
			float Now = 0.f;
			for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { Now += E->GetHealth(); }
			Check(Now < SavedA, FString::Printf(TEXT("Mind Bolt damaged the enemy under the crosshair (group HP %.0f -> %.0f)"), SavedA, Now));
		}
		if (Victim.IsValid())
		{
			const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Victim->GetController());
			Check(AI && AI->GetState() == EPWAIState::Combat, TEXT("target's AI entered combat"));
		}
		int32 InCombat = 0;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get()))
		{
			const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
			InCombat += (AI && AI->GetState() == EPWAIState::Combat) ? 1 : 0;
		}
		Check(InCombat >= 2, FString::Printf(TEXT("group aggro: %d members in combat"), InCombat));
		float GroupHP = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { GroupHP += E->GetHealth(); }
		SavedA = GroupHP;
		SavedInt = AliveMembers(StreetGroup.Get()).Num();
		Check(H->TryActivatePower(Lance), TEXT("Psionic Lance activates"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Lance), TEXT("Psychic FX: Lance draws without collision"));
		Shot(TEXT("05_psionic_lance"));
	});

	Add(TEXT("Lance hit + Kinetic Burst"), 0.4f, [this, Lance, Burst]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		{
			float GroupHP = 0.f;
			for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { GroupHP += E->GetHealth(); }
			Check(GroupHP < SavedA || AliveMembers(StreetGroup.Get()).Num() < SavedInt, FString::Printf(TEXT("Psionic Lance damaged the enemy under the crosshair (group HP %.0f -> %.0f)"), SavedA, GroupHP));
		}
		Check(H->GetCooldownRemaining(Lance) > 10.f, TEXT("Psionic Lance has its long cooldown"));
		float Total = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { Total += E->GetHealth(); }
		SavedB = Total;
		Check(H->TryActivatePower(Burst), TEXT("Kinetic Burst activates"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Burst), TEXT("Psychic FX: Burst draws without collision"));
		float After = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { After += E->GetHealth(); }
		Check(After < Total, FString::Printf(TEXT("Kinetic Burst damaged nearby enemies (group HP %.0f -> %.0f)"), Total, After));
	});
	Add(TEXT("Burst screenshot"), 0.15f, [this]() { Shot(TEXT("06_kinetic_burst")); });

	Add(TEXT("Enemies fight back"), 4.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetHealth() < H->GetMaxHealth(), FString::Printf(TEXT("enemies damaged the hero (HP %.0f/%.0f)"), H->GetHealth(), H->GetMaxHealth()));
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { Note(Describe(E)); }
		Shot(TEXT("07_enemies_attacking"));
	});

	Add(TEXT("Targeting and to-hit"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TArray<APWEnemyCharacter*> Alive = AliveMembers(StreetGroup.Get());
		if (!H || Alive.Num() == 0) { Note(TEXT("no living enemies left - skipped")); return; }
		H->SetCurrentTarget(nullptr);
		H->CycleTarget();
		Check(H->GetCurrentTarget() != nullptr, TEXT("Tab selects an enemy"));
		APWEnemyCharacter* Pick = Alive.Last();
		H->SetCurrentTarget(Pick);
		Check(H->GetPowerTarget() == Pick, TEXT("powers go to the selected target"));
		Check(H->GetAimPoint().Equals(Pick->GetActorLocation(), 1.f), TEXT("aim point follows the selected target, not the camera"));

		// Dice: about 85% of a hero's attacks land on an even-level enemy.
		Check(FMath::IsNearlyEqual(UPWCombatLibrary::GetHitChance(H, Pick), 0.85f - 0.05f * (Pick->GetCharacterLevel() - H->GetCharacterLevel()), 0.01f), TEXT("hero hit chance is 85% adjusted for level"));
		Check(FMath::IsNearlyEqual(UPWCombatLibrary::GetHitChance(Pick, H), 0.70f - 0.05f * (H->GetCharacterLevel() - Pick->GetCharacterLevel()), 0.01f), TEXT("villain hit chance is 70% adjusted for level"));
		UPWCombatLibrary::bAlwaysHit = false;
		int32 Hits = 0;
		const int32 Rolls = 400;
		for (int32 i = 0; i < Rolls; ++i)
		{
			Hits += UPWCombatLibrary::ApplyDamage(H, Pick, 0.0001f) ? 1 : 0;
		}
		UPWCombatLibrary::bAlwaysHit = true;
		const float Expected = UPWCombatLibrary::GetHitChance(H, Pick);
		Check(FMath::Abs(static_cast<float>(Hits) / Rolls - Expected) < 0.08f, FString::Printf(TEXT("%d of %d attacks hit (expected about %d%%)"), Hits, Rolls, FMath::RoundToInt(Expected * 100.f)));
		Shot(TEXT("07a_target_window"));
		H->SetCurrentTarget(nullptr);
	});

	Add(TEXT("Extra powers: Psi Barrier"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TArray<APWEnemyCharacter*> Alive = AliveMembers(StreetGroup.Get());
		if (!H || Alive.Num() == 0) { Note(TEXT("no living enemies left - skipped")); return; }
		RefillHero();
		H->GrantAbility(UPWAbility_PsiBarrier::StaticClass());
		H->GrantAbility(UPWAbility_MindLock::StaticClass());
		H->GrantAbility(UPWAbility_MindStorm::StaticClass());
		Victim = Alive[0];
		AimTarget = Victim;
		Check(H->TryActivatePower(UPWAbility_PsiBarrier::StaticClass()), TEXT("Psi Barrier activates"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Barrier), TEXT("Psychic FX: Barrier draws without collision"));
		Check(FMath::IsNearlyEqual(H->GetDamageResistance(), 0.5f, 0.01f), TEXT("Psi Barrier gives 50% damage resistance"));
		const float Before = H->GetHealth();
		UPWCombatLibrary::ApplyDamage(Alive[0], H, 20.f);
		Check(FMath::IsNearlyEqual(Before - H->GetHealth(), 10.f, 1.5f), FString::Printf(TEXT("a 20 damage hit only costs about 10 health behind the barrier (lost %.1f)"), Before - H->GetHealth()));
	});
	Add(TEXT("Extra powers: Mind Lock"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || AliveMembers(StreetGroup.Get()).Num() == 0) { return; }
		Check(H->TryActivatePower(UPWAbility_MindLock::StaticClass()), TEXT("Mind Lock activates on the enemy under the crosshair"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Lock), TEXT("Psychic FX: Lock draws without collision"));
		Victim = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get()))
		{
			if (E->IsStunned()) { Victim = E; }
		}
		Check(Victim.IsValid(), TEXT("Mind Lock holds an enemy"));
		if (Victim.IsValid())
		{
			Check(!Victim->TryActivatePower(Victim->GetPrimaryAttack()), TEXT("a held enemy cannot attack"));
			SavedLoc = Victim->GetActorLocation();
		}
	});
	Add(TEXT("Extra powers: held enemy + Mind Storm"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		if (Victim.IsValid() && !Victim->IsDead())
		{
			Check(Victim->IsStunned(), TEXT("enemy is still held after 1.5 seconds"));
			Check(FVector::Dist2D(Victim->GetActorLocation(), SavedLoc) < 30.f, FString::Printf(TEXT("held enemy stayed put (moved %.0f)"), FVector::Dist2D(Victim->GetActorLocation(), SavedLoc)));
		}
		Shot(TEXT("07b_mind_lock"));
		float Before = 0.f;
		const int32 CountBefore = AliveMembers(StreetGroup.Get()).Num();
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { Before += E->GetHealth(); }
		if (CountBefore == 0) { return; }
		Check(H->TryActivatePower(UPWAbility_MindStorm::StaticClass()), TEXT("Mind Storm activates"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Storm), TEXT("Psychic FX: Storm draws without collision"));
		float After = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { After += E->GetHealth(); }
		Check(After < Before || AliveMembers(StreetGroup.Get()).Num() < CountBefore, FString::Printf(TEXT("Mind Storm damaged enemies at the crosshair (group HP %.0f -> %.0f)"), Before, After));
	});
	Add(TEXT("Mind Storm screenshot"), 0.15f, [this]() { Shot(TEXT("07c_mind_storm")); });

	Add(TEXT("Defeat the group -> XP and level-up"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const int32 LevelBefore = PS->GetHeroLevel();
		const int32 XPBefore = PS->GetXP();
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get()))
		{
			UPWCombatLibrary::ApplyDamage(H, E, 100000.f);
		}
		Check(AliveMembers(StreetGroup.Get()).Num() == 0, TEXT("all group members die from lethal damage"));
		Check(PS->GetHeroLevel() > LevelBefore || PS->GetXP() > XPBefore, FString::Printf(TEXT("XP awarded (L%d %dxp -> L%d %dxp)"), LevelBefore, XPBefore, PS->GetHeroLevel(), PS->GetXP()));
		Check(PS->GetHeroLevel() >= 2, TEXT("hero reached level 2"));
		Check(PS->GetPendingChoices().Num() > 0, FString::Printf(TEXT("level-up offers a power choice (%d options)"), PS->GetPendingChoices().Num()));
		Check(H->GetMaxHealth() > 200.f, FString::Printf(TEXT("max health grew with level (%.0f)"), H->GetMaxHealth()));
		AimTarget = nullptr;
	});
	Add(TEXT("Level-up panel screenshot"), 1.0f, [this]() { Shot(TEXT("08_levelup_choice")); });
	Add(TEXT("Choose new power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetPendingChoices().Num() == 0) { return; }
		const TSubclassOf<UPWGameplayAbility> Chosen = PS->GetPendingChoices()[0];
		Check(PS->ChoosePower(0), TEXT("ChoosePower succeeds"));
		Check(PS->GetPowers().Num() == 4 && PS->GetPowers().Last() == Chosen, TEXT("chosen power added to hotbar slot 4"));
		Check(H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(Chosen) != nullptr, FString::Printf(TEXT("%s granted to the hero"), *GetNameSafe(Chosen)));
	});

	Add(TEXT("Go to contact"), 0.5f, [this]()
	{
		TActorIterator<APWContactNPC> It(GetWorld());
		Check(static_cast<bool>(It), TEXT("level has a contact NPC"));
		if (!It) { return; }
		RefillHero();
		TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 180.f);
		AimTarget = *It;
	});
	Add(TEXT("Accept mission"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		Check(GM()->GetMissionState() == EPWMissionState::NotStarted, TEXT("mission not started before talking"));
		Check(GM()->FindContactInRange(H) != nullptr, TEXT("contact is in interact range"));
		Shot(TEXT("09_contact_prompt"));
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Active, TEXT("talking to the contact starts the mission"));
		Note(FString::Printf(TEXT("objective: %s"), *GM()->GetMissionObjectiveText()));
	});
	Add(TEXT("Mission accepted screenshot"), 0.5f, [this]() { Shot(TEXT("10_mission_accepted")); });

	Add(TEXT("Go to boss group"), 0.5f, [this]()
	{
		BossGroup = FindGroup(true);
		Check(BossGroup.IsValid(), TEXT("level has a mission-target spawn group"));
		if (!BossGroup.IsValid()) { return; }
		Check(BossGroup->HasSpawned(), TEXT("mission group spawned when the mission was accepted"));
		APWEnemyCharacter* Boss = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			Note(Describe(E));
			if (E->GetRank() == EPWEnemyRank::Boss) { Boss = E; }
		}
		Check(Boss != nullptr, TEXT("mission group contains a boss"));
		Victim = Boss;
		RefillHero();
		// Freeze the group for a moment so the boss can be photographed standing still.
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (AController* C = E->GetController()) { C->SetActorTickEnabled(false); C->StopMovement(); }
			E->GetCharacterMovement()->StopMovementImmediately();
		}
		const FVector Anchor = Boss ? Boss->GetActorLocation() + Boss->GetActorForwardVector() * 450.f : BossGroup->GetActorLocation();
		TeleportHero(Anchor);
		AimTarget = Boss;
	});
	Add(TEXT("Boss portrait"), 1.5f, [this]()
	{
		if (Victim.IsValid()) { Note(Describe(Victim.Get())); }
		Shot(TEXT("11_boss"));
	});
	Add(TEXT("Boss: unfreeze + Mind Bolt"), 0.3f, [this, Bolt]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		float Total = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (AController* C = E->GetController()) { C->SetActorTickEnabled(true); }
			Total += E->GetHealth();
		}
		SavedA = Total;
		Check(H->TryActivatePower(Bolt), TEXT("Mind Bolt fires at the boss"));
	});
	Add(TEXT("Boss fight"), 4.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		float Total = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get())) { Total += E->GetHealth(); }
		Check(Total < SavedA, FString::Printf(TEXT("Mind Bolt damaged the boss group (HP %.0f -> %.0f)"), SavedA, Total));
		if (Victim.IsValid())
		{
			Note(Describe(Victim.Get()));
			const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Victim->GetController());
			Check(AI && AI->GetState() == EPWAIState::Combat, TEXT("boss AI is in combat"));
		}
		Check(H->GetHealth() < H->GetMaxHealth(), FString::Printf(TEXT("boss group damaged the hero (HP %.0f/%.0f)"), H->GetHealth(), H->GetMaxHealth()));
		Shot(TEXT("12_boss_fight"));
	});
	Add(TEXT("Defeat boss"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		RefillHero();
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			UPWCombatLibrary::ApplyDamage(H, E, 1000000.f);
		}
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact, TEXT("defeating the boss advances the mission to 'return to contact'"));
		Note(FString::Printf(TEXT("objective: %s"), *GM()->GetMissionObjectiveText()));
		AimTarget = nullptr;
	});
	Add(TEXT("Boss death screenshot"), 1.5f, [this]() { Shot(TEXT("13_boss_defeated")); });
	Add(TEXT("Return to contact"), 0.5f, [this]()
	{
		TActorIterator<APWContactNPC> It(GetWorld());
		if (!It) { return; }
		TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 180.f);
		AimTarget = *It;
	});
	Add(TEXT("Complete mission"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		const int32 LevelBefore = PS->GetHeroLevel();
		const int32 XPBefore = PS->GetXP();
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete, TEXT("returning to the contact completes the mission"));
		Check(PS->GetHeroLevel() > LevelBefore || PS->GetXP() > XPBefore, FString::Printf(TEXT("mission XP reward granted (L%d %dxp -> L%d %dxp)"), LevelBefore, XPBefore, PS->GetHeroLevel(), PS->GetXP()));
		AimTarget = nullptr;
	});
	Add(TEXT("Mission complete screenshot"), 0.5f, [this]() { Shot(TEXT("14_mission_complete")); });

	Add(TEXT("Second mission: street sweep"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> It(GetWorld());
		if (!H || !GM() || !PS || !It) { return; }
		Check(PS->GetMissionsCompleted() == 1, TEXT("first mission recorded as completed"));
		TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 180.f);
	});
	Add(TEXT("Accept sweep"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Active, TEXT("talking again starts another mission"));
		Check(GM()->GetMissionType() == EPWMissionType::Sweep && GM()->GetSweepTarget() > 0, FString::Printf(TEXT("second mission is a street sweep (%s)"), *GM()->GetMissionObjectiveText()));
		Shot(TEXT("14b_sweep_mission"));
	});
	Add(TEXT("Complete sweep"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		int32 Killed = 0;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It && GM()->GetMissionState() == EPWMissionState::Active; ++It)
		{
			if (!It->IsDead())
			{
				UPWCombatLibrary::ApplyDamage(H, *It, 1000000.f);
				++Killed;
			}
		}
		Note(FString::Printf(TEXT("defeated %d villains, counter %d / %d"), Killed, GM()->GetSweepCount(), GM()->GetSweepTarget()));
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact, TEXT("defeating enough villains finishes the sweep"));
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete, TEXT("sweep handed in at the contact"));
	});
	Add(TEXT("Third mission: boss hunt"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
		GM()->TryInteract(H);
		Check(GM()->GetMissionType() == EPWMissionType::BossHunt, FString::Printf(TEXT("third mission is a boss hunt (%s)"), *GM()->GetMissionObjectiveText()));
		BossGroup = GM()->GetMissionGroup();
		Check(BossGroup.IsValid(), TEXT("boss hunt has a target group"));
		APWEnemyCharacter* Boss = BossGroup.IsValid() ? BossGroup->GetBoss() : nullptr;
		Check(Boss != nullptr, TEXT("a named boss spawned for the hunt"));
		if (!Boss) { return; }
		Note(Describe(Boss));
		Check(Boss->GetCharacterLevel() == PS->GetHeroLevel(), FString::Printf(TEXT("hunt boss matches the hero's level (%d)"), Boss->GetCharacterLevel()));
		bool bLieutenant = false;
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (E->GetRank() == EPWEnemyRank::Lieutenant) { bLieutenant = true; Note(Describe(E)); }
		}
		const int32 Guards = AliveMembers(BossGroup.Get()).Num() - 1;
		if (PS->GetHeroLevel() <= 4 && PS->GetNotoriety() == 0)
		{
			const bool bSmallCrew = !bLieutenant && Guards <= 2;
			Check(bSmallCrew, FString::Printf(TEXT("a new hero's boss keeps a small crew (%d guards, no lieutenant)"), Guards));
		}
		else if (PS->GetHeroLevel() <= 9 && PS->GetNotoriety() == 0)
		{
			Check(Guards <= 4, FString::Printf(TEXT("up to level 9 a boss keeps a short crew (%d guards)"), Guards));
		}
		else
		{
			Check(bLieutenant, TEXT("higher-level groups include a lieutenant"));
		}
		Check(GM()->GetObjectiveActor() == Boss, TEXT("mission marker points at the boss"));
		Check(BossGroup->GetFaction() == EPWFaction::Gilt && Boss->GetFaction() == EPWFaction::Gilt, TEXT("this hunt is against the second faction (Gilt Circle)"));
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (E->GetRank() == EPWEnemyRank::MeleeMinion) { Note(Describe(E)); break; }
		}
		// Freeze them for a portrait.
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (AController* C = E->GetController()) { C->SetActorTickEnabled(false); C->StopMovement(); }
		}
		RefillHero();
		TeleportHero(Boss->GetActorLocation() + Boss->GetActorForwardVector() * 500.f);
		H->SetCurrentTarget(Boss);
		AimTarget = Boss;
		Victim = Boss;
	});
	Add(TEXT("Boss hunt screenshot"), 1.5f, [this]() { Shot(TEXT("14c_boss_hunt")); });
	Add(TEXT("Finish boss hunt"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> It(GetWorld());
		if (!H || !GM() || !PS || !It) { return; }
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get()))
		{
			if (AController* C = E->GetController()) { C->SetActorTickEnabled(true); }
		}
		if (APWEnemyCharacter* Boss = Cast<APWEnemyCharacter>(Victim.Get()))
		{
			const int32 Crew = AliveMembers(BossGroup.Get()).Num();
			Boss->GetAbilitySystemComponent()->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), Boss->GetMaxHealth() * 0.4f);
			UPWCombatLibrary::ApplyDamage(H, Boss, 5.f);
			Check(AliveMembers(BossGroup.Get()).Num() == Crew + 3, FString::Printf(TEXT("a boss below half health calls three reinforcements (%d -> %d)"), Crew, AliveMembers(BossGroup.Get()).Num()));
			UPWCombatLibrary::ApplyDamage(H, Boss, 5.f);
			Check(AliveMembers(BossGroup.Get()).Num() == Crew + 3, TEXT("reinforcements are called only once"));
		}
		const int32 InspBefore = PS->GetInspirations().Num();
		if (Victim.IsValid()) { UPWCombatLibrary::ApplyDamage(H, Victim.Get(), 1000000.f); }
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact, TEXT("defeating the hunt boss finishes the objective"));
		Check(PS->GetInspirations().Num() > InspBefore || InspBefore == APWPlayerState::MaxInspirations, FString::Printf(TEXT("bosses drop an inspiration (tray %d -> %d)"), InspBefore, PS->GetInspirations().Num()));
		AimTarget = nullptr;
		TeleportHero(It->GetActorLocation() + It->GetActorForwardVector() * 180.f);
	});
	Add(TEXT("Hand in boss hunt + inspirations"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetMissionsCompleted() == 3, FString::Printf(TEXT("three missions completed (%d)"), PS->GetMissionsCompleted()));

		// Inspirations: fill the tray with one of each and use them.
		PS->ClearInspirations();
		PS->AddInspiration(EPWInspiration::SecondWind);
		PS->AddInspiration(EPWInspiration::ClearMind);
		PS->AddInspiration(EPWInspiration::Surge);
		PS->AddInspiration(EPWInspiration::Surge);
		Check(!PS->AddInspiration(EPWInspiration::Surge), TEXT("tray holds at most four inspirations"));
		H->GetAbilitySystemComponent()->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), H->GetMaxHealth() * 0.5f);
		H->AddEndurance(-H->GetMaxEndurance() * 0.5f);
		const float HP = H->GetHealth();
		const float End = H->GetEndurance();
		Shot(TEXT("14d_inspirations"));
		Check(PS->UseInspiration(0) && H->GetHealth() > HP + 10.f, FString::Printf(TEXT("Second Wind heals (%.0f -> %.0f)"), HP, H->GetHealth()));
		Check(PS->UseInspiration(0) && H->GetEndurance() > End + 10.f, FString::Printf(TEXT("Clear Mind restores endurance (%.0f -> %.0f)"), End, H->GetEndurance()));
		Check(PS->UseInspiration(0) && FMath::IsNearlyEqual(H->GetDamageMultiplier(), 1.25f, 0.01f), TEXT("Surge gives +25% damage"));
		Check(PS->GetInspirations().Num() == 1, TEXT("used inspirations leave the tray"));

		// Sprint toggle.
		const float Walk = H->GetCharacterMovement()->MaxWalkSpeed;
		H->SetSprinting(true);
		SavedA = Walk;
	});
	Add(TEXT("Sprint check"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetCharacterMovement()->MaxWalkSpeed > SavedA + 100.f, FString::Printf(TEXT("sprint raises run speed (%.0f -> %.0f)"), SavedA, H->GetCharacterMovement()->MaxWalkSpeed));
		H->SetSprinting(false);
	});

	Add(TEXT("Influence, badges, power queue"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetInfluence() > 0, FString::Printf(TEXT("defeats and missions pay influence (%d)"), PS->GetInfluence()));
		Check(PS->HasBadge(2), TEXT("defeating a boss earns the Kingbreaker badge"));
		Check(PS->HasBadge(3), TEXT("three missions earn the Trusted Ally badge"));
		Note(FString::Printf(TEXT("defeats %d, badges %d/%d"), PS->GetDefeats(), PS->GetBadgeCount(), APWPlayerState::NumBadges));

		RefillHero();
		H->SetCurrentTarget(nullptr);
		const TSubclassOf<UPWGameplayAbility> Bolt = PS->GetPowers()[0];
		H->UsePowerSlot(0);
		Check(H->GetCooldownRemaining(Bolt) > 0.f, TEXT("first press fires the power"));
		H->UsePowerSlot(0);
		Check(H->GetQueuedPower() == Bolt, TEXT("pressing a recharging power queues it"));
		H->UsePowerSlot(0);
		Check(H->GetQueuedPower() == nullptr, TEXT("pressing it again cancels the queue"));
		H->UsePowerSlot(0);
		Shot(TEXT("14e_queued_power"));
	});
	Add(TEXT("Queued power fires, then rest"), 1.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->GetQueuedPower() == nullptr && H->GetCooldownRemaining(PS->GetPowers()[0]) > 0.f, TEXT("queued power fired by itself once recharged"));

		H->GetAbilitySystemComponent()->SetNumericAttributeBase(UPWAttributeSet::GetHealthAttribute(), H->GetMaxHealth() * 0.4f);
		H->AddEndurance(-H->GetMaxEndurance() * 0.6f);
		SavedA = H->GetHealth();
		SavedB = H->GetEndurance();
		H->SetResting(true);
		Check(H->IsResting(), TEXT("R starts resting"));
	});
	Add(TEXT("Rest recovers"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		if (H->IsResting())
		{
			Check(H->GetHealth() > SavedA + 5.f && H->GetEndurance() > SavedB + 5.f,
				FString::Printf(TEXT("resting recovers health %.0f -> %.0f and endurance %.0f -> %.0f"), SavedA, H->GetHealth(), SavedB, H->GetEndurance()));
			Shot(TEXT("14f_resting"));
		}
		else
		{
			Note(TEXT("rest was interrupted by an attack before it could be measured"));
		}
		H->SetResting(true);
		H->OnDamaged(5.f, nullptr);
		Check(!H->IsResting(), TEXT("being hit ends rest"));
	});

	Add(TEXT("Enhancements"), 2.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetPowers().Num() < 2) { return; }
		while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
		const TSubclassOf<UPWGameplayAbility> Lance = PS->GetPowers()[1];
		const UPWGameplayAbility* CDO = Lance->GetDefaultObject<UPWGameplayAbility>();
		PS->AddInfluence(5000);
		const int32 Before = PS->GetInfluence();

		H->SetEnhanceScreenOpen(true);
		H->UsePowerSlot(1);
		Check(H->GetEnhanceSelection() == 1 && H->GetCooldownRemaining(Lance) <= 0.f, TEXT("number keys pick a power on the enhancement screen instead of firing it"));
		H->UseChoiceKey(0);
		H->UseChoiceKey(1);
		H->UseChoiceKey(2);
		Check(PS->GetEnhancements(Lance).Num() == 3, TEXT("three enhancements slotted"));
		Check(PS->GetInfluence() == Before - 1400, FString::Printf(TEXT("slots cost 200 + 400 + 800 influence (%d -> %d)"), Before, PS->GetInfluence()));
		H->UseChoiceKey(0);
		Check(PS->GetEnhancements(Lance).Num() == 3 && PS->GetInfluence() == Before - 1400, TEXT("a full power takes no more enhancements"));
		Check(FMath::IsNearlyEqual(H->GetPowerDamageScale(Lance), 1.2f, 0.001f) && FMath::IsNearlyEqual(H->GetPowerCostScale(Lance), 0.8f, 0.001f) && FMath::IsNearlyEqual(H->GetPowerRechargeScale(Lance), 0.8f, 0.001f),
			TEXT("damage x1.2, cost x0.8, recharge x0.8"));
		{
			PS->ClearInspirations();
			const int32 Inf = PS->GetInfluence();
			PS->AddInfluence(FMath::Max(0, 1000 - Inf));
			const int32 Start = PS->GetInfluence();
			H->UseInspirationKey(0);
			H->UseInspirationKey(3);
			Check(PS->GetInspirations().Num() == 2 && PS->GetInspirations()[0] == EPWInspiration::SecondWind && PS->GetInspirations()[1] == EPWInspiration::BreakFree,
				TEXT("Z and B buy a Second Wind and a Break Free on the enhancement screen"));
			Check(PS->GetInfluence() == Start - 450, FString::Printf(TEXT("they cost 150 + 300 influence (%d -> %d)"), Start, PS->GetInfluence()));
			{
				// The fifth and sixth items (the G and J keys there) are the two defensive ones.
				const int32 ShopStart = PS->GetInfluence();
				PS->AddInfluence(600);
				H->OnShopKeyForTest(4);
				H->OnShopKeyForTest(5);
				const bool bDefensive = PS->GetInspirations().Num() == 4 && PS->GetInspirations()[2] == EPWInspiration::LuckyBreak && PS->GetInspirations()[3] == EPWInspiration::IronHide
					&& PS->GetInfluence() == ShopStart && !H->IsAutoAttacking();
				Check(bDefensive, FString::Printf(TEXT("G and J buy a Lucky Break and an Iron Hide there, 300 each (tray %d)"), PS->GetInspirations().Num()));
			}
			const int32 Full = PS->GetInfluence();
			H->UseInspirationKey(2);
			Check(PS->GetInspirations().Num() == 4 && PS->GetInfluence() == Full, TEXT("a full tray buys nothing and charges nothing"));
		}
		Shot(TEXT("14g_enhancements"));
		SavedA = CDO->EnduranceCost;
		SavedB = CDO->CooldownDuration;
	});
	Add(TEXT("Enhanced power in use"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetPowers().Num() < 2) { return; }
		H->SetEnhanceScreenOpen(false);
		RefillHero();
		const TSubclassOf<UPWGameplayAbility> Lance = PS->GetPowers()[1];
		const float End = H->GetEndurance();
		const int32 LevelBefore = PS->GetHeroLevel();
		H->UsePowerSlot(1);
		if (PS->GetHeroLevel() != LevelBefore)
		{
			// (The shot dropped a passing villain and the hero levelled up, which refills endurance: nothing to measure.)
			Note(TEXT("the hero levelled up on this shot: its endurance cost is not checked this run"));
		}
		else
		{
			Check(FMath::IsNearlyEqual(End - H->GetEndurance(), SavedA * 0.8f, 1.0f), FString::Printf(TEXT("enhanced power costs less endurance (%.1f, was %.0f)"), End - H->GetEndurance(), SavedA));
		}
		Check(FMath::IsNearlyEqual(H->GetCooldownRemaining(Lance), SavedB * 0.8f, 0.3f), FString::Printf(TEXT("enhanced power recharges faster (%.1fs, was %.0fs)"), H->GetCooldownRemaining(Lance), SavedB));
	});

	Add(TEXT("Travel powers: Super Jump"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		RefillHero();
		SavedA = H->GetCharacterMovement()->JumpZVelocity;
		H->CycleTravelPower();
		Check(H->GetTravelPower() == UPWAbility_SuperJump::StaticClass() && PS->GetTravelChoice() == 1, TEXT("T switches the travel power to Super Jump"));
		Check(H->TryActivatePower(H->GetTravelPower()) && H->GetCharacterMovement()->JumpZVelocity > SavedA + 500.f,
			FString::Printf(TEXT("Super Jump raises jump velocity (%.0f -> %.0f)"), SavedA, H->GetCharacterMovement()->JumpZVelocity));
		SavedLoc = H->GetActorLocation();
		H->Jump();
	});
	Add(TEXT("Travel powers: Super Speed"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetActorLocation().Z > SavedLoc.Z + 400.f, FString::Printf(TEXT("a super jump carries the hero high (%.0f cm up after 1 s)"), H->GetActorLocation().Z - SavedLoc.Z));
		Shot(TEXT("14h_super_jump"));
		H->CycleTravelPower();
		Check(FMath::IsNearlyEqual(H->GetCharacterMovement()->JumpZVelocity, SavedA, 1.f), TEXT("switching away restores the normal jump"));
		Check(H->GetTravelPower() == UPWAbility_SuperSpeed::StaticClass(), TEXT("next is Super Speed"));
		H->TryActivatePower(H->GetTravelPower());
	});
	Add(TEXT("Travel powers: back to Flight, hero held"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		// A stray Gilt bolt may have slowed the hero: compare against the unslowed speed.
		Check(H->GetCharacterMovement()->MaxWalkSpeed / H->GetSlowFactor() > 1500.f, FString::Printf(TEXT("Super Speed raises run speed (%.0f, slow x%.1f)"), H->GetCharacterMovement()->MaxWalkSpeed, H->GetSlowFactor()));
		H->CycleTravelPower();
		const bool bPort = H->GetTravelPower() == UPWAbility_Teleport::StaticClass() && PS->GetTravelChoice() == 3;
		Check(bPort, TEXT("next is Teleport"));
		{
			// Look along the clearest of four directions, a little upwards, and jump.
			const FVector Before = H->GetActorLocation();
			float BestClear = 0.f; float BestYaw = H->GetActorRotation().Yaw;
			for (int32 Quarter = 0; Quarter < 4; ++Quarter)
			{
				const float Yaw = H->GetActorRotation().Yaw + 90.f * Quarter;
				const FVector To = Before + FRotator(20.f, Yaw, 0.f).Vector() * 6000.f;
				FHitResult Wall;
				const float Clear = GetWorld()->LineTraceSingleByChannel(Wall, Before, To, ECC_Visibility, FCollisionQueryParams(NAME_None, false, H)) ? Wall.Distance : 6000.f;
				if (Clear > BestClear) { BestClear = Clear; BestYaw = Yaw; }
			}
			if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(20.f, BestYaw, 0.f)); }
			RefillHero();
			const float EnduranceBefore = H->GetEndurance();
			const bool bUsed = H->TryActivatePower(H->GetTravelPower());
			const float Moved = FVector::Dist(H->GetActorLocation(), Before);
			if (BestClear > 1500.f)
			{
				Check(bUsed && Moved > 800.f && Moved < 6200.f, FString::Printf(TEXT("Teleport jumps the hero to where the camera points (%.0f m of a clear %.0f m)"), Moved / 100.f, BestClear / 100.f));
			}
			else
			{
				Note(FString::Printf(TEXT("no clear direction for a long teleport here (best %.0f m): moved %.0f m"), BestClear / 100.f, Moved / 100.f));
			}
			const bool bCost = bUsed && H->GetEndurance() < EnduranceBefore && !H->IsPowerActive(H->GetTravelPower());
			Check(bCost, TEXT("each teleport costs endurance, and it is not a toggle"));
			TeleportHero(Before);
		}
		H->CycleTravelPower();
		Check(H->GetTravelPower() == UPWAbility_Flight::StaticClass() && PS->GetTravelChoice() == 0, TEXT("cycling returns to Flight"));

		H->Stun(0.3f);
		Check(H->IsStunned() && !H->TryActivatePower(PS->GetPowers()[0]), TEXT("a held hero cannot use powers"));

		PS->ClearInspirations();
		PS->AddInspiration(EPWInspiration::BreakFree);
		PS->AddInspiration(EPWInspiration::Awaken);
		Check(PS->UseInspiration(0) && !H->IsStunned(), TEXT("Break Free ends the hold"));
		H->Stun(2.f);
		Check(!H->IsStunned(), TEXT("Break Free blocks new holds for a while"));
		Check(!PS->UseInspiration(0) && PS->GetInspirations().Num() == 1, TEXT("Awaken cannot be used by hand"));
		Shot(TEXT("14i_radar"));
	});
	Add(TEXT("Speed restored"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetCharacterMovement()->MaxWalkSpeed < 1000.f && !H->IsStunned(), TEXT("run speed is back to normal and the hold wore off"));
		SavedA = H->GetCharacterMovement()->MaxWalkSpeed;
		H->AddSlow(0.4f, 3.f);
		Check(H->GetSlowRemaining() <= 0.f, TEXT("Break Free protection also stops slows"));
		H->BreakFree(0.f); // end the protection
		H->AddSlow(0.4f, 3.f);
		Check(FMath::IsNearlyEqual(H->GetSlowFactor(), 0.6f, 0.01f), TEXT("a slow cuts speed to 60%"));
		Check(GetDefault<UPWAbility_GiltBolt>()->GetSlowDuration() > 0.f, TEXT("the Gilt Seer's bolt carries a slow"));
	});
	Add(TEXT("Slowed"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(FMath::IsNearlyEqual(H->GetCharacterMovement()->MaxWalkSpeed, SavedA * 0.6f, 5.f), FString::Printf(TEXT("slowed hero runs at %.0f instead of %.0f"), H->GetCharacterMovement()->MaxWalkSpeed, SavedA));
		H->BreakFree(0.f);
	});

	Add(TEXT("Notoriety and hero info"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		PS->SetNotoriety(3);
		// A fresh hunt group shows what the setting does.
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		if (!Group) { Note(TEXT("no street group - skipped")); PS->SetNotoriety(0); return; }
		Group->BeginMission(PS->GetHeroLevel(), FText::FromString(TEXT("Test Boss")));
		const TArray<APWEnemyCharacter*> Crew = AliveMembers(Group);
		APWEnemyCharacter* Boss = Group->GetBoss();
		Check(Boss && Boss->GetCharacterLevel() == PS->GetHeroLevel() + 2, FString::Printf(TEXT("Relentless: villains spawn two levels above the hero (%d vs %d)"), Boss ? Boss->GetCharacterLevel() : 0, PS->GetHeroLevel()));
		SavedInt = Crew.Num();
		PS->SetNotoriety(0);
		Group->BeginMission(PS->GetHeroLevel(), FText::FromString(TEXT("Test Boss")));
		// Up to level 9 the ordinary boss crew is a short one, so the gap is wider than the two extra brawlers.
		Check(SavedInt >= AliveMembers(Group).Num() + 2, FString::Printf(TEXT("Relentless: at least two more villains per group (%d vs %d)"), SavedInt, AliveMembers(Group).Num()));
		Group->Retire();
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		H->SetInfoScreenOpen(true);
		Shot(TEXT("14j_hero_info"));
	});
	Add(TEXT("Close hero info"), 0.5f, [this]() { if (Hero()) { Hero()->SetInfoScreenOpen(false); } });

	Add(TEXT("Hero defeat"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
		PS->ClearInspirations(); // an Awaken would change how this defeat plays out
		SavedInt = PS->GetPowers().Num();
		APWEnemyCharacter* Killer = nullptr;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead()) { Killer = *It; break; }
		}
		if (!Killer)
		{
			Note(TEXT("no living enemy left to test hero defeat - skipped"));
			return;
		}
		UPWCombatLibrary::ApplyDamage(Killer, H, 1000000.f);
		Check(H->IsDead(), TEXT("hero dies from lethal damage"));
		Victim = nullptr;
	});
	Add(TEXT("Defeat screenshot"), 1.5f, [this]() { Shot(TEXT("15_hero_defeated")); });
	Add(TEXT("Respawn"), 5.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		Check(H && !H->IsDead(), TEXT("hero respawned alive"));
		if (!H || !PS) { return; }
		Note(Describe(H));
		Check(PS->GetPowers().Num() == SavedInt, FString::Printf(TEXT("powers kept through respawn (%d)"), PS->GetPowers().Num()));
		bool bAllGranted = true;
		for (const TSubclassOf<UPWGameplayAbility>& P : PS->GetPowers())
		{
			bAllGranted &= H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(P) != nullptr;
		}
		Check(bAllGranted, TEXT("all powers re-granted on the new pawn"));
		Check(H->GetCharacterLevel() == PS->GetHeroLevel(), TEXT("level kept through respawn"));
		Check(PS->GetHeroLevel() < 3 || PS->GetXPDebt() > 0, FString::Printf(TEXT("defeat adds XP debt (%d)"), PS->GetXPDebt()));
		Check(FMath::IsNearlyEqual(H->GetHealth(), H->GetMaxHealth(), 5.f), TEXT("respawned at full health"));
		Shot(TEXT("16_respawned"));
	});
	Add(TEXT("Awaken: defeat with the inspiration"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWEnemyCharacter* Killer = nullptr;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead()) { Killer = *It; break; }
		}
		Victim = nullptr;
		if (!H || !PS || !Killer) { Note(TEXT("no living enemy - skipped")); return; }
		PS->ClearInspirations();
		PS->AddInspiration(EPWInspiration::Awaken);
		SavedInt = PS->GetXPDebt();
		TeleportHero(H->GetActorLocation() + H->GetActorForwardVector() * 1500.f);
		SavedLoc = H->GetActorLocation();
		Check(H->GetDamageResistance() >= 0.99f, TEXT("hero is protected for a few seconds after respawning"));
		H->AddDamageResistance(0.f, 0.f); // end the protection so the scripted defeat lands
		UPWCombatLibrary::ApplyDamage(Killer, H, 1000000.f);
		Check(H->IsDead() && PS->GetInspirations().Num() == 0, TEXT("defeat uses up the Awaken"));
		Victim = Killer; // marks that the next step should check
	});
	Add(TEXT("Awaken: back up in place"), 3.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!Victim.IsValid() || !PS) { return; }
		Check(H && !H->IsDead(), TEXT("hero is back on their feet"));
		if (!H) { return; }
		Check(FVector::Dist2D(H->GetActorLocation(), SavedLoc) < 400.f, FString::Printf(TEXT("got up where they fell (%.0f cm away)"), FVector::Dist2D(H->GetActorLocation(), SavedLoc)));
		Check(H->GetHealth() < H->GetMaxHealth() * 0.8f, FString::Printf(TEXT("revived at reduced health (%.0f / %.0f)"), H->GetHealth(), H->GetMaxHealth()));
		Check(PS->GetXPDebt() == SavedInt, TEXT("no XP debt for an Awaken revive"));
		Victim = nullptr;
	});
	Add(TEXT("AI: a villain breaks and runs"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		Victim = nullptr;
		if (!H) { return; }
		// A fresh group on open ground, so the runner is certainly free to move.
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		if (!Group) { Note(TEXT("no street group - skipped")); return; }
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		Group->SpawnGroup();
		APWEnemyCharacter* Runner = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			// The hero is about to be dropped in the middle of the gang, which is where its mortar stands.
			if (E->GetRank() == EPWEnemyRank::Siege) { E->Destroy(); }
			else if (!Runner && E->GetRank() == EPWEnemyRank::MeleeMinion) { Runner = E; }
		}
		APWEnemyAIController* AI = Runner ? Cast<APWEnemyAIController>(Runner->GetController()) : nullptr;
		if (!AI) { Note(TEXT("no melee minion spawned - skipped")); return; }
		RefillHero();
		H->AddDamageResistance(1.f, 6.f);
		FVector Out = Runner->GetActorLocation() - Group->GetActorLocation();
		Out.Z = 0.f;
		TeleportHero(Group->GetActorLocation() + FVector(0.f, 0.f, 120.f));
		AI->Aggro(H);
		AI->StartFleeing(3.f);
		Check(AI->IsFleeing(), TEXT("villain starts fleeing"));
		SavedA = FVector::Dist2D(Runner->GetActorLocation(), H->GetActorLocation());
		Victim = Runner;
	});
	Add(TEXT("AI: runner gained distance"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		const float Dist = FVector::Dist2D(Victim->GetActorLocation(), H->GetActorLocation());
		if (const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Cast<APawn>(Victim.Get())->GetController()))
		{
			const APWEnemyCharacter* E = Cast<APWEnemyCharacter>(Victim.Get());
			Note(FString::Printf(TEXT("runner: aiTick=%d state=%d fleeing=%d stunned=%d moveMode=%d speed=%.0f vel=%.0f"), AI->IsActorTickEnabled() ? 1 : 0, static_cast<int32>(AI->GetState()), AI->IsFleeing() ? 1 : 0,
				E->IsStunned() ? 1 : 0, static_cast<int32>(E->GetCharacterMovement()->MovementMode), E->GetCharacterMovement()->MaxWalkSpeed, E->GetVelocity().Size()));
			Note(Describe(Victim.Get()));
		}
		Check(Dist > SavedA + 80.f, FString::Printf(TEXT("fleeing villain ran away from the hero (%.0f -> %.0f cm)"), SavedA, Dist));

		// The three newest pool powers, on the group standing around the hero.
		APWPlayerState* PS = HeroState();
		APWCharacterBase* Prey = Cast<APWCharacterBase>(Victim.Get());
		if (!PS || !Prey) { return; }
		H->GrantAbility(UPWAbility_DrainPsyche::StaticClass());
		H->GrantAbility(UPWAbility_DreadWave::StaticClass());
		H->GrantAbility(UPWAbility_Focus::StaticClass());
		RefillHero();
		TeleportHero(Prey->GetActorLocation() + FVector(0.f, 0.f, 250.f));
		Check(H->TryActivatePower(UPWAbility_DreadWave::StaticClass()) && Prey->IsStunned(), TEXT("Dread Wave holds the villains around the hero"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Dread), TEXT("Psychic FX: Dread draws without collision"));
		H->AddEndurance(-60.f);
		const float End = H->GetEndurance();
		const float PreyHP = Prey->GetHealth();
		H->SetCurrentTarget(Prey);
		Check(H->TryActivatePower(UPWAbility_DrainPsyche::StaticClass()) && H->GetEndurance() > End + 10.f && Prey->GetHealth() < PreyHP,
			FString::Printf(TEXT("Drain Psyche hurts the target and restores endurance (%.0f -> %.0f)"), End, H->GetEndurance()));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Drain), TEXT("Psychic FX: Drain draws without collision"));
		Check(H->TryActivatePower(UPWAbility_Focus::StaticClass()) && H->GetDamageMultiplier() >= 1.39f, FString::Printf(TEXT("Focus boosts damage (x%.2f)"), H->GetDamageMultiplier()));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Focus), TEXT("Psychic FX: Focus draws without collision"));
		Shot(TEXT("17_new_powers"));

		// Levels beyond a full hotbar pay out free enhancements.
		const int32 Free = PS->GetFreeEnhancements();
		PS->AddFreeEnhancements(1);
		const int32 Inf = PS->GetInfluence();
		Check(PS->BuyEnhancement(PS->GetPowers()[0], EPWEnhancement::Damage) && PS->GetInfluence() == Inf && PS->GetFreeEnhancements() == Free,
			TEXT("a free enhancement is used before influence"));

		// Street event on the group that is standing here.
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		BossGroup = nullptr;
		if (GM() && GM()->HasEvent())
		{
			Note(FString::Printf(TEXT("a random event was running (%s): ended it for the scripted one"), *GM()->GetEventText()));
			GM()->CancelEvents();
		}
		if (Group && GM())
		{
			Check(GM()->StartStreetEvent(Group, 60.f) && GM()->GetEventGroup() == Group && GM()->GetEventTimeRemaining() > 50.f, FString::Printf(TEXT("street event starts (%s)"), *GM()->GetEventText()));
			SavedInt = PS->GetInfluence();
			BossGroup = Group;
		}
	});
	Add(TEXT("Street event: screenshot, then clear the group"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !BossGroup.IsValid()) { return; }
		Shot(TEXT("18_street_event"));
		for (APWEnemyCharacter* E : AliveMembers(BossGroup.Get())) { UPWCombatLibrary::ApplyDamage(H, E, 1000000.f); }
	});
	Add(TEXT("Street event: reward"), 1.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || !GM() || !BossGroup.IsValid()) { return; }
		Check(GM()->GetEventGroup() == nullptr && GM()->GetEventsCompleted() == 1, TEXT("clearing the group completes the event"));
		Check(PS->GetInfluence() > SavedInt + 100, FString::Printf(TEXT("event pays a bonus on top of the defeats (%d -> %d influence)"), SavedInt, PS->GetInfluence()));
	});
	Add(TEXT("Giant monster event"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !PS || !GM() || !Group) { return; }
		if (GM()->HasEvent()) { Note(TEXT("a random event was running: ended it for the scripted one")); GM()->CancelEvents(); }
		Check(GM()->StartMonsterEvent(Group, 120.f) && GM()->IsMonsterEvent(), FString::Printf(TEXT("giant monster event starts (%s)"), *GM()->GetEventText()));
		APWEnemyCharacter* Monster = GM()->GetEventMonster();
		Check(Monster != nullptr, TEXT("a giant monster spawned"));
		if (!Monster) { return; }
		Note(Describe(Monster));
		Check(Monster->GetRank() == EPWEnemyRank::Monster && Monster->GetCharacterLevel() == PS->GetHeroLevel() + 1, TEXT("it is one level above the hero"));
		Check(!Monster->IsUsingPlaceholder(), TEXT("the monster has a real model"));
		Check(Monster->GetMaxHealth() > 2000.f, FString::Printf(TEXT("it is far tougher than a boss (%.0f health)"), Monster->GetMaxHealth()));
		if (AController* C = Monster->GetController()) { C->SetActorTickEnabled(false); }
		RefillHero();
		H->AddDamageResistance(1.f, 6.f);
		TeleportHero(Monster->GetActorLocation() + Monster->GetActorForwardVector() * 750.f);
		H->SetCurrentTarget(Monster);
		AimTarget = Monster;
		Victim = Monster;
		Monster->Bark(true);
		SavedInt = PS->GetInfluence();
	});
	Add(TEXT("Giant monster screenshot, then defeat it"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Shot(TEXT("19_giant_monster"));
		UPWCombatLibrary::ApplyDamage(H, Victim.Get(), 100000000.f);
		AimTarget = nullptr;
	});
	Add(TEXT("Giant monster reward"), 1.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || !GM() || !Victim.IsValid()) { return; }
		Check(GM()->GetEventGroup() == nullptr && !GM()->IsMonsterEvent(), TEXT("defeating the monster ends the event"));
		Check(PS->GetInfluence() > SavedInt + 800, FString::Printf(TEXT("monster event pays a big reward (%d -> %d influence)"), SavedInt, PS->GetInfluence()));
		Victim = nullptr;
	});
	Add(TEXT("Auto-attack"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !PS || !Group) { return; }
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		Group->SpawnGroup();
		const TArray<APWEnemyCharacter*> Crew = AliveMembers(Group);
		if (Crew.Num() == 0) { Note(TEXT("nothing spawned - skipped")); return; }
		RefillHero();
		H->AddDamageResistance(1.f, 8.f);
		H->SetCurrentTarget(Crew[0]);
		AimTarget = Crew[0];
		UPWCombatLibrary::bAlwaysHit = true;
		H->SetAutoAttack(true);
		Victim = Crew[0];
		SavedA = Crew[0]->GetHealth();
	});
	Add(TEXT("Auto-attack result"), 3.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWCharacterBase* Prey = Cast<APWCharacterBase>(Victim.Get());
		if (!H) { return; }
		Shot(TEXT("20_auto_attack"));
		Check(!Prey || Prey->IsDead() || Prey->GetHealth() < SavedA - 20.f, FString::Printf(TEXT("auto-attack keeps hitting the target with no key presses (%.0f -> %.0f)"), SavedA, Prey ? Prey->GetHealth() : 0.f));
		H->SetAutoAttack(false);
		AimTarget = nullptr;
		Victim = nullptr;

		// Next: the echo, next to the same group. (Its own step, so the last auto-attack bolt has finished,
		// and free of any hold a Templar may have landed, which would block the cast.)
		H->GrantAbility(UPWAbility_PsionicEcho::StaticClass());
		RefillHero();
		H->AddDamageResistance(1.f, 9.f);
		H->BreakFree(9.f);
	});
	Add(TEXT("Psionic Echo cast"), 0.7f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		RefillHero();
		const bool bCast = H->TryActivatePower(UPWAbility_PsionicEcho::StaticClass());
		Check(bCast, FString::Printf(TEXT("Psionic Echo can be cast (held=%d, endurance %.0f, recharge left %.1f)"), H->IsStunned() ? 1 : 0, H->GetEndurance(), H->GetCooldownRemaining(UPWAbility_PsionicEcho::StaticClass())));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Echo), TEXT("Psychic FX: Echo draws without collision"));
	});
	Add(TEXT("Psionic Echo fights"), 4.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		APWAllyCharacter* Echo = nullptr;
		for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It) { Echo = *It; }
		Check(Echo != nullptr && Echo->GetAllyOwner() == H, TEXT("an echo of the hero is in the world"));
		if (!Echo) { return; }
		Note(Describe(Echo));
		Check(Echo->GetTeamId() == H->GetTeamId() && !Echo->IsPlayerHero(), TEXT("the echo is on the hero's team"));
		Check(!Echo->IsUsingPlaceholder(), TEXT("the echo uses the hero's model"));
		Check(Echo->GetAttacksMade() > 0, FString::Printf(TEXT("the echo attacks villains by itself (%d attacks in 4 s)"), Echo->GetAttacksMade()));
		Check(Echo->GetTimeRemaining() > 20.f && Echo->GetTimeRemaining() < 30.f, FString::Printf(TEXT("the echo is on a timer (%.0f s left)"), Echo->GetTimeRemaining()));
		Shot(TEXT("21_psionic_echo"));
		Victim = nullptr;
	});
	Add(TEXT("Scrap Enforcer enrages"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		APWEnemyCharacter* Enforcer = nullptr;
		if (APWEnemySpawnGroup* Group = StreetGroup.Get())
		{
			// A fresh gang, so there is certainly an unhurt Enforcer in it.
			for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
			Group->SpawnGroup();
			for (APWEnemyCharacter* E : AliveMembers(Group))
			{
				if (!Enforcer && E->GetRank() == EPWEnemyRank::Lieutenant && E->GetFaction() == EPWFaction::Scrap) { Enforcer = E; }
			}
		}
		if (!Enforcer) { Note(TEXT("no healthy Scrap Enforcer around - skipped")); return; }
		Check(!Enforcer->IsEnraged() && FMath::IsNearlyEqual(Enforcer->GetDamageMultiplier(), 1.f, 0.01f), TEXT("a healthy Enforcer is calm"));
		UPWCombatLibrary::ApplyDamage(H, Enforcer, Enforcer->GetMaxHealth() * 0.4f);
		if (!Enforcer->IsDead() && Enforcer->GetHealth() > Enforcer->GetMaxHealth() * 0.4f) { UPWCombatLibrary::ApplyDamage(H, Enforcer, Enforcer->GetHealth() - Enforcer->GetMaxHealth() * 0.3f); }
		if (Enforcer->IsDead()) { Note(TEXT("Enforcer died from the test damage - skipped")); return; }
		H->SetCurrentTarget(Enforcer);
		AimTarget = Enforcer;
		Victim = Enforcer;
		Check(Enforcer->IsEnraged() && Enforcer->GetDamageMultiplier() > 1.4f, FString::Printf(TEXT("a badly hurt Scrap Enforcer enrages (damage x%.2f at %.0f / %.0f health)"), Enforcer->GetDamageMultiplier(), Enforcer->GetHealth(), Enforcer->GetMaxHealth()));
		RefillHero();
		H->AddDamageResistance(1.f, 6.f);
		Enforcer->Stun(3.f);
	});
	Add(TEXT("Target window shows status"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(Victim->IsStunned() && Victim->IsEnraged() && H->GetCurrentTarget() == Victim.Get(), TEXT("the selected Enforcer is held and enraged (shown as tags under the target window)"));
		Shot(TEXT("24_target_status"));
	});
	Add(TEXT("Enforcer defeated"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (H && Victim.IsValid()) { UPWCombatLibrary::ApplyDamage(H, Victim.Get(), 100000000.f); }
		AimTarget = nullptr;
		Victim = nullptr;
	});
	Add(TEXT("Mindfire Aura on"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !Group) { return; }
		for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It) { It->Expire(); }
		const TArray<APWEnemyCharacter*> Crew = AliveMembers(Group);
		if (Crew.Num() == 0) { Note(TEXT("no villains left in the street gang - skipped")); return; }
		H->SetCurrentTarget(nullptr);
		H->GrantAbility(UPWAbility_MindfireAura::StaticClass());
		RefillHero();
		H->AddDamageResistance(1.f, 8.f);
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(Crew[0]->GetActorLocation() + FVector(160.f, 0.f, 30.f), false, nullptr, ETeleportType::TeleportPhysics);
		Victim = Crew[0];
		SavedA = Crew[0]->GetHealth();
		SavedB = H->GetEndurance();
		Check(H->TryActivatePower(UPWAbility_MindfireAura::StaticClass()) && H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()), TEXT("Mindfire Aura toggles on and stays on"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Aura), TEXT("Psychic FX: Aura draws without collision"));
	});
	Add(TEXT("Mindfire Aura burns"), 2.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()), TEXT("the aura is still on after 2.6 seconds"));
		Check(Victim->IsDead() || Victim->GetHealth() < SavedA - 10.f, FString::Printf(TEXT("the aura burns a villain standing next to the hero (%.0f -> %.0f)"), SavedA, Victim->GetHealth()));
		Check(H->GetEndurance() < SavedB - 8.f, FString::Printf(TEXT("the aura drains endurance while on (%.0f -> %.0f)"), SavedB, H->GetEndurance()));
		Shot(TEXT("25_mindfire_aura"));
	});
	Add(TEXT("Mindfire Aura off"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { Victim = nullptr; return; }
		// A passing villain (soak mode) can hold the hero or knock the aura off between steps.
		const bool bHeld = H->IsStunned();
		if (bHeld) { H->BreakFree(5.f); }
		if (!H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()))
		{
			Note(TEXT("the aura was already knocked off before the second press"));
		}
		else
		{
			H->TryActivatePower(UPWAbility_MindfireAura::StaticClass());
			Check(!H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()), FString::Printf(TEXT("pressing the power again switches the aura off%s"), bHeld ? TEXT(" (hero had been held)") : TEXT("")));
		}
		Victim = nullptr;
	});
	Add(TEXT("Artillery sets up"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !Group) { return; }
		// (With live behaviours on, the gang that turns up may be Hollow creatures, who bring no artillery: ask again.)
		for (int32 Try = 0; Try < 10; ++Try)
		{
			for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
			Group->SpawnGroup();
			const TArray<APWEnemyCharacter*> Fresh = AliveMembers(Group);
			if (Fresh.Num() > 0 && Fresh[0]->GetFaction() != EPWFaction::Hollow) { break; }
		}
		APWEnemyCharacter* Mortar = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			if (!Mortar && E->GetRank() == EPWEnemyRank::Siege) { Mortar = E; } else { E->Destroy(); }
		}
		Check(Mortar != nullptr, TEXT("a street gang at level 5+ brings an artillery villain"));
		if (!Mortar) { return; }
		Check(Mortar->IsRanged() && Mortar->GetAttackRange() >= 1500.f, FString::Printf(TEXT("%s is a long-range attacker (%.0f cm)"), *Mortar->GetCharacterName().ToString(), Mortar->GetAttackRange()));
		Describe(Mortar);
		RefillHero();
		H->SetCurrentTarget(Mortar);
		AimTarget = Mortar;
		H->GetCharacterMovement()->StopMovementImmediately();
		Victim = Mortar;
		SavedA = UPWAbility_MortarShell::GetShellsFired();
		SavedB = UPWAbility_MortarShell::GetShellsLanded();
		if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Mortar->GetController())) { AI->Aggro(H); }
	});
	Add(TEXT("Artillery shell in the air"), 1.2f, [this]()
	{
		if (!Victim.IsValid()) { return; }
		if (UPWAbility_MortarShell::GetShellsFired() <= SavedA) { Victim->TryActivatePower(Cast<APWEnemyCharacter>(Victim.Get())->GetPrimaryAttack()); }
		Check(UPWAbility_MortarShell::GetShellsFired() > SavedA, TEXT("the mortar fires a shell at the hero"));
		Check(UPWAbility_MortarShell::GetShellsLanded() <= SavedB + 0.5f || UPWAbility_MortarShell::GetShellsFired() > SavedA + 1.5f, TEXT("the shell takes a moment to land (warning ring first)"));
	});
	Add(TEXT("Artillery warning ring"), 0.5f, [this]()
	{
		if (Victim.IsValid()) { Shot(TEXT("26_mortar_warning")); }
	});
	Add(TEXT("Artillery shell lands"), 2.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(UPWAbility_MortarShell::GetShellsLanded() > SavedB, TEXT("the shell lands"));
		Check(UPWAbility_MortarShell::GetLastShellHits() >= 1, FString::Printf(TEXT("a hero who stands still in the ring is caught by it (%d hit, hero health %.0f / %.0f)"), UPWAbility_MortarShell::GetLastShellHits(), H->GetHealth(), H->GetMaxHealth()));
		UPWCombatLibrary::ApplyDamage(H, Victim.Get(), 100000000.f);
		AimTarget = nullptr;
		Victim = nullptr;
		if (APWEnemySpawnGroup* Group = StreetGroup.Get()) { Group->SpawnGroup(); }
	});
	Add(TEXT("Turncoat"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !Group) { return; }
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		Group->SpawnGroup();
		APWEnemyCharacter* Enforcer = nullptr;
		SavedA = 0.f;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			if (!Enforcer && E->GetRank() == EPWEnemyRank::Lieutenant) { Enforcer = E; } else { SavedA += E->GetHealth(); }
		}
		if (!Enforcer) { Note(TEXT("no lieutenant in the gang - skipped")); return; }
		H->GrantAbility(UPWAbility_Turncoat::StaticClass());
		RefillHero();
		H->AddDamageResistance(1.f, 10.f);
		H->SetCurrentTarget(Enforcer);
		AimTarget = Enforcer;
		Check(UPWCombatLibrary::AreHostile(H, Enforcer), TEXT("before: the Enforcer is the hero's enemy"));
		// The shell from the step before can leave the hero held or out of reach: say so, and put that right first.
		const bool bWasHeld = H->IsStunned();
		const float Dist = FVector::Dist(H->GetActorLocation(), Enforcer->GetActorLocation());
		if (bWasHeld) { H->BreakFree(5.f); }
		if (Dist > 1200.f) { TeleportHero(Enforcer->GetActorLocation() + (H->GetActorLocation() - Enforcer->GetActorLocation()).GetSafeNormal2D() * 600.f); }
		const bool bUsed = H->TryActivatePower(UPWAbility_Turncoat::StaticClass());
		Check(bUsed, FString::Printf(TEXT("Turncoat can be used on a lieutenant (it was %.0f m away%s, recharge %.1f s, endurance %.0f)"), Dist / 100.f, bWasHeld ? TEXT(", hero held") : TEXT(""),
			H->GetCooldownRemaining(UPWAbility_Turncoat::StaticClass()), H->GetEndurance()));
		Check(Enforcer->IsConfused() && !UPWCombatLibrary::AreHostile(H, Enforcer), FString::Printf(TEXT("the Enforcer is confused and no longer the hero's enemy (%.0f s)"), Enforcer->GetConfuseRemaining()));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Turn), TEXT("Psychic FX: Turn draws without collision"));
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Enforcer->GetController());
		const APWEnemyCharacter* Prey = AI ? Cast<APWEnemyCharacter>(AI->GetCombatTarget()) : nullptr;
		Check(Prey && Prey != Enforcer && !Prey->IsConfused(), FString::Printf(TEXT("it picks one of its own gang as a target (%s)"), Prey ? *Prey->GetCharacterName().ToString() : TEXT("nobody")));
		Victim = Enforcer;
	});
	Add(TEXT("Turncoat fights its gang"), 5.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		APWEnemyCharacter* Enforcer = Cast<APWEnemyCharacter>(Victim.Get());
		if (!H || !Group || !Enforcer) { return; }
		float Now = 0.f;
		int32 Avengers = 0;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			if (E == Enforcer) { continue; }
			Now += E->GetHealth();
			const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
			Avengers += (AI && AI->GetCombatTarget() == Enforcer) ? 1 : 0;
		}
		// (Its swings can miss, so being on top of its prey counts as much as having drawn blood.)
		const APWEnemyAIController* TurnAI = Cast<APWEnemyAIController>(Enforcer->GetController());
		const APWEnemyCharacter* Prey = TurnAI ? Cast<APWEnemyCharacter>(TurnAI->GetCombatTarget()) : nullptr;
		const float PreyDist = Prey ? FVector::Dist2D(Prey->GetActorLocation(), Enforcer->GetActorLocation()) : -1.f;
		// (...and so does being on its way to one: a stray hit from a gang-mate can make it switch to a target across the street.)
		const bool bOnItsWay = Prey && Prey != Enforcer && !Prey->IsConfused() && Enforcer->GetVelocity().Size2D() > 100.f;
		if (bOnItsWay && !(Now < SavedA - 5.f) && PreyDist >= Enforcer->GetAttackRange() + 200.f)
		{
			Note(FString::Printf(TEXT("the turncoat is still on its way to its target: %s"), *Describe(Enforcer)));
		}
		Check(Now < SavedA - 5.f || bOnItsWay || (Prey && Prey != Enforcer && PreyDist < Enforcer->GetAttackRange() + 200.f),
			FString::Printf(TEXT("the turncoat fights its own gang (their health %.0f -> %.0f; it is %.0f cm from its target %s)"), SavedA, Now, PreyDist, Prey ? *Prey->GetCharacterName().ToString() : TEXT("nobody")));
		Note(FString::Printf(TEXT("%d gang members have turned on the turncoat; its health is %.0f / %.0f"), Avengers, Enforcer->GetHealth(), Enforcer->GetMaxHealth()));
		Shot(TEXT("28_turncoat"));
	});
	Add(TEXT("Turncoat wears off"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* Enforcer = Cast<APWEnemyCharacter>(Victim.Get());
		if (!H || !Enforcer || Enforcer->IsDead()) { Note(TEXT("the turncoat did not survive its gang - skipped")); Victim = nullptr; return; }
		Enforcer->EndConfuse();
		Check(!Enforcer->IsConfused() && UPWCombatLibrary::AreHostile(H, Enforcer), TEXT("when it wears off the Enforcer is the hero's enemy again"));
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Enforcer->GetController());
		Check(AI && AI->GetCombatTarget() == H, TEXT("and it comes for the hero"));
	});
	Add(TEXT("Turncoat: gang forgets the grudge"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		APWEnemyCharacter* Enforcer = Cast<APWEnemyCharacter>(Victim.Get());
		AimTarget = nullptr;
		Victim = nullptr;
		if (!H || !Group || !Enforcer) { return; }
		int32 StillAngry = 0;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
			StillAngry += (E != Enforcer && AI && AI->GetCombatTarget() == Enforcer) ? 1 : 0;
		}
		Check(StillAngry == 0, FString::Printf(TEXT("nobody keeps attacking the former turncoat (%d still on it)"), StillAngry));
		Check(UPWAbility_Turncoat::StaticClass()->GetDefaultObject<UPWAbility_Turncoat>()->GetConfuseSeconds() >= 10.f, TEXT("Turncoat lasts at least 10 seconds"));
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		Group->SpawnGroup();
	});
	Add(TEXT("Hush"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		Victim = nullptr;
		if (!H || !Group) { return; }
		const TArray<APWEnemyCharacter*> Gang = AliveMembers(Group);
		if (Gang.Num() < 2) { Note(TEXT("fewer than two villains in the gang - skipped")); return; }
		// Aim at whoever stands nearest the middle of the gang so the others are in reach of the lullaby.
		APWEnemyCharacter* Centre = Gang[0];
		for (APWEnemyCharacter* E : Gang)
		{
			if (FVector::DistSquared(E->GetActorLocation(), Group->GetActorLocation()) < FVector::DistSquared(Centre->GetActorLocation(), Group->GetActorLocation())) { Centre = E; }
		}
		H->GrantAbility(UPWAbility_Hush::StaticClass());
		RefillHero();
		H->AddDamageResistance(1.f, 8.f);
		H->BreakFree(8.f);
		H->SetCurrentTarget(Centre);
		AimTarget = Centre;
		Check(H->TryActivatePower(UPWAbility_Hush::StaticClass()), TEXT("Hush can be used on a villain"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Hush), TEXT("Hush draws the cast wave as well as the sleep marker"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Dream), TEXT("Psychic FX: Dream draws without collision"));
		int32 Asleep = 0;
		for (APWEnemyCharacter* E : Gang) { Asleep += E->IsAsleep() ? 1 : 0; }
		Check(Centre->IsAsleep() && Asleep >= 2, FString::Printf(TEXT("the target and its neighbours fall asleep (%d of %d)"), Asleep, Gang.Num()));
		Victim = Centre;
		SavedA = Asleep;
	});
	Add(TEXT("Hush: sleepers stay put"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		APWEnemyCharacter* Centre = Cast<APWEnemyCharacter>(Victim.Get());
		if (!H || !Group || !Centre) { return; }
		Shot(TEXT("31_hush"));
		int32 Asleep = 0;
		APWEnemyCharacter* Other = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(Group))
		{
			Asleep += E->IsAsleep() ? 1 : 0;
			if (E != Centre && E->IsAsleep()) { Other = E; }
		}
		// Any hit wakes a sleeper, so a passer-by (soak mode) may rouse one; the target and a neighbour must sleep on.
		if (Asleep < FMath::RoundToInt(SavedA)) { Note(FString::Printf(TEXT("%d of %d sleepers were woken by something else"), FMath::RoundToInt(SavedA) - Asleep, FMath::RoundToInt(SavedA))); }
		Check(Centre->IsAsleep() && Asleep >= 2 && Centre->GetVelocity().Size() < 5.f, FString::Printf(TEXT("they are still asleep and motionless a moment later (%d)"), Asleep));
		UPWCombatLibrary::ApplyDamage(H, Centre, 3.f);
		Check(!Centre->IsAsleep() && !Centre->IsStunned(), TEXT("a hit wakes the sleeper"));
		Check(!Other || Other->IsAsleep(), TEXT("its neighbours sleep on"));
		if (Other)
		{
			Other->Stun(2.f);
			UPWCombatLibrary::ApplyDamage(H, Other, 3.f);
			Check(!Other->IsAsleep() && Other->IsStunned(), TEXT("a hold on a sleeper replaces the sleep and is not broken by a hit"));
		}
		AimTarget = nullptr;
		Victim = nullptr;
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		Group->SpawnGroup();
	});
	Add(TEXT("Navigation coverage"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (!H || !Nav || !Nav->GetDefaultNavDataInstance()) { Note(TEXT("no navmesh")); return; }
		// From a known open spot: the step before can leave the hero on a pocket of pavement (a planter, a car roof)
		// that no walking route reaches, and then this check and the ambush after it fail for no fault of the navmesh.
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { Note(FString::Printf(TEXT("hero was at %s; moved in front of the contact for the route checks"), *H->GetActorLocation().ToCompactString())); TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		const FBox Bounds = Nav->GetDefaultNavDataInstance()->GetBounds();
		Note(FString::Printf(TEXT("navmesh bounds min=%s max=%s"), *Bounds.Min.ToCompactString(), *Bounds.Max.ToCompactString()));
		Note(FString::Printf(TEXT("navmesh build in progress=%d, remaining tasks=%d"), Nav->IsNavigationBuildInProgress() ? 1 : 0, Nav->GetNumRemainingBuildTasks()));
		const ARecastNavMesh* Recast = Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance());
		const float AgentRadius = Recast ? Recast->AgentRadius : 0.f;
		Check(AgentRadius >= 60.f, FString::Printf(TEXT("navmesh paths leave room for wide-bodied villains (agent radius %.0f cm)"), AgentRadius));
		FNavLocation Out;
		const bool bHeroOn = Nav->ProjectPointToNavigation(H->GetActorLocation(), Out, FVector(150.f, 150.f, 300.f));
		int32 On = 0, Total = 0;
		for (int32 X = -10; X <= 10; ++X)
		{
			for (int32 Y = -10; Y <= 10; ++Y)
			{
				++Total;
				On += Nav->ProjectPointToNavigation(H->GetActorLocation() + FVector(X * 400.f, Y * 400.f, 0.f), Out, FVector(150.f, 150.f, 300.f)) ? 1 : 0;
			}
		}
		Note(FString::Printf(TEXT("hero at %s on navmesh=%d; %d of %d grid points (80 m square) are on the navmesh"), *H->GetActorLocation().ToCompactString(), bHeroOn ? 1 : 0, On, Total));
		Check(bHeroOn && On > Total / 2, TEXT("the navmesh covers the streets around the hero"));
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (Contact)
		{
			Note(FString::Printf(TEXT("contact at %s on navmesh=%d"), *Contact->GetActorLocation().ToCompactString(),
				Nav->ProjectPointToNavigation(Contact->GetActorLocation(), Out, FVector(150.f, 150.f, 300.f)) ? 1 : 0));
		}
		int32 Reachable = 0, GroupCount = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
		{
			++GroupCount;
			FNavLocation From;
			const bool bOn = Nav->ProjectPointToNavigation(It->GetActorLocation(), From, FVector(200.f, 200.f, 400.f));
			// To the walkable ground under the hero, as the villains' own movement does: the hero may be up on a car or a planter.
			FNavLocation HeroGround;
			const FVector Goal = Nav->ProjectPointToNavigation(H->GetActorLocation(), HeroGround, FVector(150.f, 150.f, 300.f)) ? HeroGround.Location : H->GetActorLocation();
			const UNavigationPath* Path = bOn ? UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), From.Location, Goal) : nullptr;
			const bool bPath = Path && Path->IsValid() && !Path->IsPartial();
			Reachable += bPath ? 1 : 0;
			Note(FString::Printf(TEXT("group at %s: on navmesh=%d, path to hero=%d partial=%d (%.0f cm, straight %.0f)"), *It->GetActorLocation().ToCompactString(), bOn ? 1 : 0, bPath ? 1 : 0,
				(Path && Path->IsPartial()) ? 1 : 0, bPath ? Path->GetPathLength() : 0.f, FVector::Dist(It->GetActorLocation(), H->GetActorLocation())));
		}
		Check(GroupCount == 0 || Reachable * 2 >= GroupCount, FString::Printf(TEXT("villains can find a walking route to the hero (%d of %d gangs)"), Reachable, GroupCount));
	});
	Add(TEXT("Ambush"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It) { It->Expire(); }
		RefillHero();
		H->AddDamageResistance(1.f, 8.f);
		H->SetCurrentTarget(nullptr);
		APWHUD* HUD = Cast<APWHUD>(GetWorld()->GetFirstPlayerController()->GetHUD());
		// In soak mode a random ambush may already be on its way: send that crew home so this one can be tested.
		{
			const TArray<TWeakObjectPtr<APWEnemyCharacter>> Earlier = GM()->GetAmbushers();
			int32 Removed = 0;
			for (const TWeakObjectPtr<APWEnemyCharacter>& A : Earlier) { if (A.IsValid() && !A->IsDead()) { A->Destroy(); ++Removed; } }
			if (Removed > 0) { Note(FString::Printf(TEXT("cleared %d ambushers from an earlier random ambush"), Removed)); }
		}
		Check(GM()->StartAmbush(EPWFaction::Gilt), TEXT("an ambush can be sprung on the hero"));
		const TArray<TWeakObjectPtr<APWEnemyCharacter>>& Crew = GM()->GetAmbushers();
		Check(Crew.Num() == 4, FString::Printf(TEXT("four ambushers arrive (%d)"), Crew.Num()));
		if (Crew.Num() == 0 || !Crew[0].IsValid()) { return; }
		Note(Describe(Crew[0].Get()));
		const float Dist = FVector::Dist(Crew[0]->GetActorLocation(), H->GetActorLocation());
		GAmbushStarts.Reset();
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers()) { GAmbushStarts.Add(A.IsValid() ? A->GetActorLocation() : FVector::ZeroVector); }
		Check(Dist > 700.f && Dist < 2300.f, FString::Printf(TEXT("they appear a short run away, not on top of the hero (%.0f cm)"), Dist));
		Check(Crew[0]->GetFaction() == EPWFaction::Gilt && Crew[0]->GetCharacterLevel() >= PS->GetHeroLevel(), TEXT("they are the right gang at the hero's level"));
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Crew[0]->GetController());
		Check(AI && AI->GetState() == EPWAIState::Combat, TEXT("they come straight for the hero"));
		Check(HUD && HUD->GetSpeechCount() > 0, TEXT("the leader shouts a battle cry"));
		Check(!GM()->StartAmbush(EPWFaction::Scrap), TEXT("only one ambush at a time"));
		SavedA = Dist;
		Victim = Crew[0];
		AimTarget = Crew[0].Get();
		// Wound the leader: the crew's Seer should patch it up.
		UPWCombatLibrary::ApplyDamage(H, Crew[0].Get(), Crew[0]->GetMaxHealth() * 0.55f);
		SavedB = Crew[0]->GetHealth();
		Check(SavedB > 0.f && SavedB < Crew[0]->GetMaxHealth() * 0.6f, FString::Printf(TEXT("leader wounded for the healing test (%.0f / %.0f)"), SavedB, Crew[0]->GetMaxHealth()));
	});
	Add(TEXT("Ambush closes in"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || !Victim.IsValid()) { return; }
		const float Dist = FVector::Dist(Victim->GetActorLocation(), H->GetActorLocation());
		// With real pathfinding the route may lead around a fence first, so "running" counts as much as "nearer".
		Check(Dist < SavedA - 500.f || Dist < 500.f || Victim->GetVelocity().Size() > 150.f,
			FString::Printf(TEXT("the ambush leader is coming for the hero (%.0f -> %.0f cm, moving at %.0f)"), SavedA, Dist, Victim->GetVelocity().Size()));
		Check(Victim->GetHealth() > SavedB + 1.f, FString::Printf(TEXT("the Gilt Seer mends its wounded leader (%.0f -> %.0f)"), SavedB, Victim->GetHealth()));
		int32 Moving = 0;
		for (int32 i = 0; i < GM()->GetAmbushers().Num(); ++i)
		{
			// Gunners stop and shoot once they have a line on the hero. The rest must have covered ground since
			// they appeared (their speed at this one instant says little: they slow down for corners and each other).
			const TWeakObjectPtr<APWEnemyCharacter>& A = GM()->GetAmbushers()[i];
			const float Covered = (A.IsValid() && GAmbushStarts.IsValidIndex(i)) ? FVector::Dist2D(A->GetActorLocation(), GAmbushStarts[i]) : 0.f;
			// (One that is following a path but momentarily boxed in by the others is still on its way.)
			const APWEnemyAIController* MoveAI = A.IsValid() ? Cast<APWEnemyAIController>(A->GetController()) : nullptr;
			// So is one working its way round an obstacle (hopping or sidestepping), or in the air from a hop.
			const bool bOnPath = MoveAI && (MoveAI->GetMoveStatus() == EPathFollowingStatus::Moving || MoveAI->GetSidesteps() > 0 || A->GetCharacterMovement()->IsFalling());
			Moving += (A.IsValid() && (A->IsRanged() || bOnPath || Covered > 250.f || A->GetVelocity().Size() > 100.f || FVector::Dist(A->GetActorLocation(), H->GetActorLocation()) < 900.f)) ? 1 : 0;
		}
		int32 Pathing = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			const APWEnemyAIController* AI = A.IsValid() ? Cast<APWEnemyAIController>(A->GetController()) : nullptr;
			Pathing += (AI && AI->GetMoveStatus() == EPathFollowingStatus::Moving) ? 1 : 0;
		}
		Note(FString::Printf(TEXT("%d of %d ambushers are following a navmesh path"), Pathing, GM()->GetAmbushers().Num()));
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			const APWEnemyAIController* AI = A.IsValid() ? Cast<APWEnemyAIController>(A->GetController()) : nullptr;
			if (Moving != GM()->GetAmbushers().Num() && AI)
			{
				Note(FString::Printf(TEXT("%s: state=%d fleeing=%d moveStatus=%d speed=%.0f vel=%.0f stunned=%d dist=%.0f mode=%d hp=%.0f/%.0f"), *A->GetCharacterName().ToString(),
					static_cast<int32>(AI->GetState()), AI->IsFleeing() ? 1 : 0, static_cast<int32>(AI->GetMoveStatus()), A->GetCharacterMovement()->MaxWalkSpeed, A->GetVelocity().Size(), A->IsStunned() ? 1 : 0,
					FVector::Dist(A->GetActorLocation(), H->GetActorLocation()), static_cast<int32>(A->GetCharacterMovement()->MovementMode.GetValue()), A->GetHealth(), A->GetMaxHealth()));
			}
		}
		Check(Moving == GM()->GetAmbushers().Num(), FString::Printf(TEXT("every ambusher is on the move or already in the fight (%d of %d)"), Moving, GM()->GetAmbushers().Num()));
		AimTarget = Victim.Get();
		Victim->Bark(true);
		Shot(TEXT("23_ambush"));
	});
	Add(TEXT("Ambush defeated"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			if (A.IsValid() && !A->IsDead()) { UPWCombatLibrary::ApplyDamage(H, A.Get(), 100000000.f); }
		}
		AimTarget = nullptr;
		Victim = nullptr;
	});
	Add(TEXT("Street gangs catch up with the hero"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		int32 Behind = 0, Raised = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
		{
			int32 Lowest = MAX_int32;
			// Gangs that are fighting or hurt are deliberately left alone, so they do not count as "left behind".
			bool bBusy = *It == GM()->GetMissionGroup() || *It == GM()->GetEventGroup();
			for (APWEnemyCharacter* E : AliveMembers(*It))
			{
				Lowest = FMath::Min(Lowest, E->GetCharacterLevel());
				const APWEnemyAIController* AI = Cast<APWEnemyAIController>(E->GetController());
				bBusy |= !AI || AI->GetState() != EPWAIState::Idle || E->GetHealth() < E->GetMaxHealth() || E->GetRank() == EPWEnemyRank::Boss || E->GetRank() == EPWEnemyRank::Monster;
			}
			if (Lowest >= PS->GetHeroLevel() || bBusy) { continue; }
			++Behind;
			if (It->CatchUpToHero(true))
			{
				++Raised;
				Lowest = MAX_int32;
				for (APWEnemyCharacter* E : AliveMembers(*It)) { Lowest = FMath::Min(Lowest, E->GetCharacterLevel()); }
				Check(Lowest >= PS->GetHeroLevel() && Lowest != MAX_int32, FString::Printf(TEXT("an idle gang was replaced at level %d (hero is %d)"), Lowest, PS->GetHeroLevel()));
			}
		}
		Note(FString::Printf(TEXT("%d gangs were below the hero's level, %d caught up"), Behind, Raised));
		Check(Behind == 0 || Raised > 0, TEXT("gangs left behind by level-ups catch up"));
		Check(APWPowerVisual::GetVoicesPlayed() > 5, FString::Printf(TEXT("hero and boss voice sounds are triggered (%d so far; not audible in this silent run)"), APWPowerVisual::GetVoicesPlayed()));
		Check(APWPowerVisual::GetEffectsPlayed() > 20, FString::Printf(TEXT("powers play the asset packs' particle effects (%d so far)"), APWPowerVisual::GetEffectsPlayed()));
	});
	Add(TEXT("Fourth mission: recover the crates"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); }
		H->SetAutoAttack(false);
		H->SetCurrentTarget(nullptr);
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!Contact) { Note(TEXT("no contact - skipped")); return; }
		RefillHero();
		H->AddDamageResistance(1.f, 4.f);
		H->SetActorLocation(Contact->GetActorLocation() + Contact->GetHomeForward() * 150.f, false, nullptr, ETeleportType::TeleportPhysics);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetMissionsCompleted() == 3, TEXT("three missions done before this one"));
		GM()->TryInteract(H);
		Check(GM()->GetMissionType() == EPWMissionType::Recover && GM()->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("fourth mission is a recover mission (%s)"), *GM()->GetMissionObjectiveText()));
		Check(GM()->GetRecoverTarget() >= 1 && GM()->GetMissionObjects().Num() == GM()->GetRecoverTarget(), FString::Printf(TEXT("%d crates are hidden in the city"), GM()->GetRecoverTarget()));
		APWMissionObject* Crate = GM()->GetMissionObjects().Num() > 0 ? GM()->GetMissionObjects()[0].Get() : nullptr;
		if (!Crate) { return; }
		Check(GM()->GetObjectiveActor() != nullptr && GM()->GetObjectiveActor()->IsA<APWMissionObject>(), TEXT("the objective marker points at a crate"));
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(Crate->GetActorLocation() + FVector(120.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
		GM()->TryInteract(H);
		Check(Crate->IsBeingSearched(), TEXT("E next to a crate starts searching it"));
		H->AddDamageResistance(0.f, 0.f);
		AActor* Attacker = nullptr;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It && !Attacker; ++It) { if (!It->IsDead()) { Attacker = *It; } }
		SavedA = H->GetHealth();
		UPWCombatLibrary::ApplyDamage(Attacker, H, 5.f);
		Note(FString::Printf(TEXT("hero health %.0f -> %.0f"), SavedA, H->GetHealth()));
	});
	Add(TEXT("Search interrupted by damage"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || GM()->GetMissionType() != EPWMissionType::Recover) { return; }
		APWMissionObject* Crate = GM()->FindObjectInRange(H);
		Check(Crate && !Crate->IsBeingSearched() && GM()->GetRecoverCount() == 0, TEXT("being hit interrupts the search"));
		Check(Crate && Crate->HasModel(), TEXT("a crate to search is a hard case, our own model"));
		RefillHero();
		H->AddDamageResistance(1.f, 12.f);
		GM()->TryInteract(H);
		Shot(TEXT("22_recover_mission"));
	});
	for (int32 Round = 1; Round <= 3; ++Round)
	{
		static const TCHAR* const CrateSteps[] = { TEXT("Crate 1 searched"), TEXT("Crate 2 searched"), TEXT("Crate 3 searched") };
		Add(CrateSteps[Round - 1], 2.2f, [this, Round]()
		{
			APWPlayerCharacter* H = Hero();
			if (!H || !GM() || GM()->GetMissionType() != EPWMissionType::Recover) { return; }
			const int32 Expected = FMath::Min(Round, GM()->GetRecoverTarget());
			Check(GM()->GetRecoverCount() == Expected, FString::Printf(TEXT("crates recovered: %d / %d"), GM()->GetRecoverCount(), GM()->GetRecoverTarget()));
			if (APWMissionObject* Next = Cast<APWMissionObject>(GM()->GetObjectiveActor()))
			{
				H->GetCharacterMovement()->StopMovementImmediately();
				H->SetActorLocation(Next->GetActorLocation() + FVector(120.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
				RefillHero();
				H->AddDamageResistance(1.f, 12.f);
				GM()->TryInteract(H);
				if (Round == 1) { Shot(TEXT("22b_recover_mission")); }
			}
		});
	}
	Add(TEXT("Recover mission handed in"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS || GM()->GetMissionType() != EPWMissionType::Recover) { return; }
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact && GM()->GetMissionObjects().Num() == 0, TEXT("all crates found: return to the contact"));
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!Contact) { return; }
		H->SetActorLocation(Contact->GetActorLocation() + Contact->GetHomeForward() * 150.f, false, nullptr, ETeleportType::TeleportPhysics);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetMissionsCompleted() == 4, FString::Printf(TEXT("four missions completed (%d)"), PS->GetMissionsCompleted()));
		Check(PS->GetTempPower() == EPWTempPower::ShieldCore && PS->GetTempCharges() == 3, FString::Printf(TEXT("the recover mission pays a temporary power: %s x%d"), *APWPlayerState::GetTempPowerName(PS->GetTempPower()), PS->GetTempCharges()));
	});
	Add(TEXT("Temporary power on the HUD"), 0.4f, [this]()
	{
		// Step back from the contact so the camera has room, and look at them.
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !Contact) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(Contact->GetActorLocation() + Contact->GetHomeForward() * 450.f + FVector(0.f, 0.f, 40.f), false, nullptr, ETeleportType::TeleportPhysics);
		H->GetController()->SetControlRotation((Contact->GetActorLocation() - H->GetActorLocation()).Rotation());
		AimTarget = nullptr;
	});
	Add(TEXT("Temporary power: picture"), 0.7f, [this]()
	{
		if (HeroState() && HeroState()->GetTempPower() != EPWTempPower::None) { Shot(TEXT("30_temp_power")); }
	});
	Add(TEXT("Temporary power: Shield Core"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetTempPower() != EPWTempPower::ShieldCore) { return; }
		// Take a knock first so the healing has something to heal.
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && H->GetHealth() > H->GetMaxHealth() * 0.7f) { UPWCombatLibrary::ApplyDamage(*It, H, 40.f); }
		}
		const float Before = H->GetHealth();
		Check(PS->UseTempPower(), TEXT("Q uses the temporary power"));
		Check((Before > H->GetMaxHealth() * 0.8f || H->GetHealth() > Before + H->GetMaxHealth() * 0.2f) && H->GetDamageResistance() >= 0.59f, FString::Printf(TEXT("Shield Core heals and shields the hero (health %.0f -> %.0f, resistance %.0f%%)"), Before, H->GetHealth(), H->GetDamageResistance() * 100.f));
		Check(PS->GetTempCharges() == 2, TEXT("one charge is spent"));
		PS->GrantTempPower(EPWTempPower::ShieldCore, 10);
		Check(PS->GetTempCharges() == APWPlayerState::MaxTempCharges, TEXT("charges of the same power add up, to a limit of five"));
		// A different reward replaces it. Try the blast on whoever is nearest.
		PS->GrantTempPower(EPWTempPower::BlastCharge, 2);
		Check(PS->GetTempPower() == EPWTempPower::BlastCharge && PS->GetTempCharges() == 2, TEXT("a different temporary power replaces the one carried"));
		APWEnemyCharacter* Nearest = nullptr;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
		{
			if (!It->IsDead() && !It->IsConfused() && (!Nearest || FVector::DistSquared(It->GetActorLocation(), H->GetActorLocation()) < FVector::DistSquared(Nearest->GetActorLocation(), H->GetActorLocation()))) { Nearest = *It; }
		}
		if (!Nearest || FVector::Dist(Nearest->GetActorLocation(), H->GetActorLocation()) > 2400.f) { Note(TEXT("no villain within reach of the contact for the blast - used on the spot")); Nearest = nullptr; }
		H->SetCurrentTarget(Nearest);
		const float VictimBefore = Nearest ? Nearest->GetHealth() : 0.f;
		Check(PS->UseTempPower() && PS->GetTempCharges() == 1, TEXT("Blast Charge can be used"));
		if (Nearest) { Check(Nearest->IsDead() || Nearest->GetHealth() < VictimBefore - 20.f, FString::Printf(TEXT("the blast hurts the targeted villain (%.0f -> %.0f)"), VictimBefore, Nearest->GetHealth())); }
		Check(PS->UseTempPower() && PS->GetTempPower() == EPWTempPower::None, TEXT("when the last charge is spent the power is gone"));
		Check(!PS->UseTempPower(), TEXT("and Q then does nothing"));
		H->SetCurrentTarget(nullptr);
		RefillHero();
	});

	Add(TEXT("Defuse mission"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || GM()->GetMissionState() != EPWMissionState::Complete) { return; }
		// (Back to the contact's side: a shell or a shove may have moved the hero since the hand-in.)
		if (TActorIterator<APWContactNPC> Contact(GetWorld()); Contact)
		{
			H->GetCharacterMovement()->StopMovementImmediately();
			H->SetActorLocation(Contact->GetActorLocation() + Contact->GetHomeForward() * 150.f, false, nullptr, ETeleportType::TeleportPhysics);
		}
		GM()->TryInteract(H);
		Check(GM()->GetMissionType() == EPWMissionType::Defuse && GM()->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("fifth mission is a bomb scare (%s)"), *GM()->GetMissionObjectiveText()));
		if (GM()->GetMissionType() != EPWMissionType::Defuse) { return; }
		int32 Bombs = 0;
		for (const TWeakObjectPtr<APWMissionObject>& O : GM()->GetMissionObjects()) { Bombs += (O.IsValid() && O->IsBomb()) ? 1 : 0; }
		Check(Bombs >= 1 && Bombs == GM()->GetRecoverTarget(), FString::Printf(TEXT("%d ticking bombs are planted in the city"), Bombs));
		Check(GM()->GetMissionTimeLeft() > 60.f, FString::Printf(TEXT("the clock is running (%.0f seconds left)"), GM()->GetMissionTimeLeft()));
		Check(GM()->GetObjectiveActor() != nullptr, TEXT("the marker points at a bomb"));
		// Stand next to the first bomb and start on it, shielded so a guard's hit cannot interrupt.
		if (APWMissionObject* Bomb = Cast<APWMissionObject>(GM()->GetObjectiveActor()))
		{
			// The guards are a separate matter (a hit or a mortar shell interrupts): send them home for this check.
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
			{
				if (!It->IsDead() && FVector::Dist2D(It->GetActorLocation(), Bomb->GetActorLocation()) < 3500.f) { It->Destroy(); }
			}
			RefillHero();
			H->AddDamageResistance(1.f, 8.f);
			H->GetCharacterMovement()->StopMovementImmediately();
			H->SetActorLocation(Bomb->GetActorLocation() + FVector(150.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
			SavedA = GM()->GetRecoverTarget();
			if (SavedA >= 2.f)
			{
				GM()->TryInteract(H);
				Check(Bomb->IsBeingSearched(), TEXT("E next to a bomb starts defusing it"));
			}
			else
			{
				Note(TEXT("only one bomb in this map: skipping the defuse step so the failure can be tested"));
			}
		}
	});
	Add(TEXT("Defusing"), 1.2f, [this]()
	{
		if (GM() && GM()->GetMissionType() == EPWMissionType::Defuse)
		{
			int32 Devices = 0, Bombs = 0;
			for (const TWeakObjectPtr<APWMissionObject>& Bomb : GM()->GetMissionObjects()) { if (Bomb.IsValid()) { ++Bombs; Devices += (Bomb->IsBomb() && Bomb->HasModel()) ? 1 : 0; } }
			Check(Devices == Bombs, FString::Printf(TEXT("a bomb is a device in a cage, our own model (%d of %d)"), Devices, Bombs));
			Shot(TEXT("27_defuse_bomb"));
		}
	});
	Add(TEXT("Bomb defused"), 2.2f, [this]()
	{
		if (!GM() || GM()->GetMissionType() != EPWMissionType::Defuse || SavedA < 2.f) { return; }
		Check(GM()->GetRecoverCount() == 1 && GM()->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("one bomb defused, the rest still ticking (%s)"), *GM()->GetMissionObjectiveText()));
	});
	Add(TEXT("Step back from the bomb"), 0.5f, [this]()
	{
		// A look at the device itself, from where the hero is not standing in it.
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || GM()->GetMissionType() != EPWMissionType::Defuse) { return; }
		for (const TWeakObjectPtr<APWMissionObject>& Bomb : GM()->GetMissionObjects())
		{
			if (Bomb.IsValid())
			{
				TeleportHero(Bomb->GetActorLocation() + FVector(-190.f, 150.f, 50.f));
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-22.f, 0.f, 0.f)); }
				break;
			}
		}
	});
	Add(TEXT("The bomb, seen"), 0.3f, [this]()
	{
		if (GM() && GM()->GetMissionType() == EPWMissionType::Defuse) { Shot(TEXT("27b_bomb_device")); }
	});
	Add(TEXT("Clock runs out"), 0.3f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!GM() || !PS || GM()->GetMissionType() != EPWMissionType::Defuse || GM()->GetMissionState() != EPWMissionState::Active) { return; }
		const int32 DoneBefore = PS->GetMissionsCompleted();
		GM()->ExpireMissionTimer();
		Check(GM()->HasMissionFailed() && GM()->GetMissionState() == EPWMissionState::NotStarted, FString::Printf(TEXT("when the clock runs out the mission fails (%s)"), *GM()->GetMissionObjectiveText()));
		Check(GM()->GetMissionObjects().Num() == 0 && GM()->GetMissionTimeLeft() <= 0.f, TEXT("the bombs are gone and the clock has stopped"));
		Check(PS->GetMissionsCompleted() == DoneBefore, TEXT("a failed mission pays nothing and does not count as completed"));
	});
	Add(TEXT("After a failure"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !GM() || !Contact || !GM()->HasMissionFailed()) { return; }
		H->SetActorLocation(Contact->GetActorLocation() + Contact->GetHomeForward() * 150.f, false, nullptr, ETeleportType::TeleportPhysics);
		GM()->TryInteract(H);
		Check(!GM()->HasMissionFailed() && GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionType() == EPWMissionType::Sweep,
			FString::Printf(TEXT("the contact has a different job after a failure (%s)"), *GM()->GetMissionObjectiveText()));
	});

	Add(TEXT("AI: unsticks so far"), 0.1f, [this]()
	{
		Note(FString::Printf(TEXT("%d hops or sidesteps by snagged villains during this run (see 'AI unstick' in the log for where)"), APWEnemyAIController::GetTotalUnsticks()));
	});
	Add(TEXT("Exploration: places to find"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		Victim = nullptr;
		if (!H || !GM() || !PS) { return; }
		const TArray<TWeakObjectPtr<APWExplorationMarker>>& Places = GM()->GetExplorationMarkers();
		int32 Roofs = 0;
		APWExplorationMarker* Pick = nullptr;
		for (const TWeakObjectPtr<APWExplorationMarker>& P : Places)
		{
			if (!P.IsValid()) { continue; }
			Roofs += P->IsRooftop() ? 1 : 0;
			Note(FString::Printf(TEXT("place %d '%s' %s at %s, %.0f m from the hero, %.0f m above them"), P->GetPlaceIndex(), *P->GetPlaceName(), P->IsRooftop() ? TEXT("(rooftop)") : TEXT("(street)"),
				*P->GetFootLocation().ToCompactString(), FVector::Dist2D(P->GetFootLocation(), H->GetActorLocation()) / 100.f, (P->GetFootLocation().Z - H->GetActorLocation().Z) / 100.f));
			if (!Pick || (P->IsRooftop() && !Pick->IsRooftop())) { Pick = P.Get(); }
		}
		// (The hero has been all over town by now and may have walked through one already.)
		Check(Places.Num() + PS->GetPlaceCount() == APWPlayerState::NumPlaces && Places.Num() >= 3, FString::Printf(TEXT("%d hidden places are waiting in the city (%d on rooftops), %d already found on the way"), Places.Num(), Roofs, PS->GetPlaceCount()));
		GPlacesBefore = PS->GetPlaceCount();
		if (!Pick) { return; }
		SavedA = PS->GetInfluence();
		SavedB = Pick->GetPlaceIndex();
		// Land a few metres short of it first, to get a look at the pillar.
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(Pick->GetFootLocation() + FVector(0.f, 480.f, 130.f), false, nullptr, ETeleportType::TeleportPhysics);
		H->GetController()->SetControlRotation((Pick->GetActorLocation() - H->GetActorLocation()).Rotation());
		AimTarget = nullptr;
	});
	Add(TEXT("Exploration: the pillar"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !GM() || !PS) { return; }
		Shot(TEXT("29_exploration_place"));
		for (const TWeakObjectPtr<APWExplorationMarker>& P : GM()->GetExplorationMarkers())
		{
			if (P.IsValid() && P->GetPlaceIndex() == FMath::RoundToInt(SavedB))
			{
				Check(!PS->HasPlace(P->GetPlaceIndex()), TEXT("standing a few metres away does not count as finding it"));
				H->GetCharacterMovement()->StopMovementImmediately();
				H->SetActorLocation(P->GetFootLocation() + FVector(0.f, 120.f, 130.f), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	});
	Add(TEXT("Exploration: place found"), 0.6f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!GM() || !PS) { return; }
		const int32 Index = FMath::RoundToInt(SavedB);
		Check(PS->HasPlace(Index) && PS->GetPlaceCount() == GPlacesBefore + 1, TEXT("walking up to the pillar discovers the place"));
		Check(GM()->GetExplorationMarkers().Num() == APWPlayerState::NumPlaces - PS->GetPlaceCount(), TEXT("the pillar is gone once found"));
		Check(PS->GetInfluence() >= SavedA + 250.f, FString::Printf(TEXT("finding a place pays influence (%.0f -> %d)"), SavedA, PS->GetInfluence()));
		Check(PS->HasBadge(10) && !PS->HasBadge(11), TEXT("the first place earns the Sightseer badge (Urban Explorer needs all five)"));
		Check(!PS->DiscoverPlace(Index), TEXT("a place cannot be found twice"));
		Check(PS->HasBadge(8) == (PS->GetVillainsTurned() >= 10) && PS->GetVillainsTurned() >= 1, FString::Printf(TEXT("turned villains are counted towards Puppet Master (%d so far)"), PS->GetVillainsTurned()));
	});

	Add(TEXT("Power trays"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Note(FString::Printf(TEXT("the hero knows %d powers at this point"), PS->GetPowers().Num()));
		if (PS->GetPowers().Num() <= APWPlayerCharacter::TraySize)
		{
			Check(H->GetTrayCount() == 1, TEXT("nine powers or fewer fit one tray"));
			H->SwapTray();
			Check(H->GetActiveTray() == 0, TEXT("with one tray, swapping changes nothing"));
		}
		// Learn the newest pool powers on top, enough to spill into a second tray.
		for (const TSubclassOf<UPWGameplayAbility> Extra : { TSubclassOf<UPWGameplayAbility>(UPWAbility_Turncoat::StaticClass()), TSubclassOf<UPWGameplayAbility>(UPWAbility_Hush::StaticClass()),
			TSubclassOf<UPWGameplayAbility>(UPWAbility_MindfireAura::StaticClass()), TSubclassOf<UPWGameplayAbility>(UPWAbility_PsionicEcho::StaticClass()), TSubclassOf<UPWGameplayAbility>(UPWAbility_Focus::StaticClass()) })
		{
			if (PS->GetPowers().Num() < 12) { PS->LearnPower(Extra); }
		}
		Check(PS->GetPowers().Num() > APWPlayerCharacter::TraySize && PS->GetPowers().Num() <= APWPlayerState::MaxPowers, FString::Printf(TEXT("a hero can know more than nine powers (%d now, %d at most)"), PS->GetPowers().Num(), APWPlayerState::MaxPowers));
		Check(!PS->LearnPower(PS->GetPowers()[0]), TEXT("a power cannot be learned twice"));
		Check(H->GetTrayCount() == 2 && H->GetActiveTray() == 0, FString::Printf(TEXT("%d powers need two trays"), PS->GetPowers().Num()));
		H->SwapTray();
		Check(H->GetActiveTray() == 1, TEXT("Y swaps to the second tray"));
		// Key 1 now drives the tenth power: pick it by number on the enhancement screen, which shows the choice.
		const TSubclassOf<UPWGameplayAbility> Tenth = PS->GetPowers()[APWPlayerCharacter::TraySize];
		H->SetEnhanceScreenOpen(true);
		H->PressPowerKey(0);
		Check(H->GetEnhanceSelection() == APWPlayerCharacter::TraySize, FString::Printf(TEXT("key 1 on tray 2 is power 10 (%s)"), *Tenth->GetDefaultObject<UPWGameplayAbility>()->ShortName));
		Shot(TEXT("32_power_trays"));
	});
	Add(TEXT("Power trays: picture"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->SetEnhanceScreenOpen(false);
		Shot(TEXT("33_power_trays_hotbar"));
	});
	Add(TEXT("Power trays: back to the first"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || H->GetTrayCount() < 2) { return; }
		H->SwapTray();
		Check(H->GetActiveTray() == 0, TEXT("Y again returns to the first tray"));
	});
	Add(TEXT("The Hollow"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		Victim = nullptr;
		if (!H || !GM()) { return; }
		RefillHero();
		H->BreakFree(10.f);
		for (const TWeakObjectPtr<APWEnemyCharacter>& Old : GM()->GetAmbushers())
		{
			if (Old.IsValid()) { Old->Destroy(); }
		}
		Check(GM()->StartAmbush(EPWFaction::Hollow) && GM()->GetAmbushers().Num() == 4, TEXT("a pack of Hollow creatures can appear"));
		APWEnemyCharacter* Biter = nullptr; APWEnemyCharacter* Wisp = nullptr; APWEnemyCharacter* Brute = nullptr;
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			if (!A.IsValid()) { continue; }
			Note(Describe(A.Get()));
			if (A->GetRank() == EPWEnemyRank::MeleeMinion) { Biter = A.Get(); }
			if (A->GetRank() == EPWEnemyRank::RangedMinion) { Wisp = A.Get(); }
			if (A->GetRank() == EPWEnemyRank::Lieutenant) { Brute = A.Get(); }
		}
		Check(Biter && Wisp && Brute && Biter->GetFaction() == EPWFaction::Hollow, TEXT("the pack has a biter, a wisp and a brute"));
		if (!Biter || !Wisp || !Brute) { return; }
		Check(Biter->GetCharacterName().ToString() == TEXT("Hollow Biter") && Wisp->GetCharacterName().ToString() == TEXT("Hollow Wisp") && Brute->GetCharacterName().ToString() == TEXT("Hollow Brute"), TEXT("they carry the Hollow names"));

		// The wisp's gaze drinks endurance.
		const float EndBefore = H->GetEndurance();
		Wisp->SetActorLocation(H->GetActorLocation() + H->GetActorForwardVector() * 700.f, false, nullptr, ETeleportType::TeleportPhysics);
		if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Wisp->GetController())) { AI->Aggro(H, false); }
		Wisp->TryActivatePower(Wisp->GetPrimaryAttack());
		Check(H->GetEndurance() < EndBefore - 5.f, FString::Printf(TEXT("a Hollow Wisp drains the hero's endurance (%.0f -> %.0f)"), EndBefore, H->GetEndurance()));

		// Venom: a dose ticks once a second.
		SavedA = APWCharacterBase::GetPoisonTicksDealt();
		H->AddPoison(2.f, 3, Biter);
		// (At least 3: with live behaviours on, the pack may already have landed a real bite.)
		Check(H->IsPoisoned() && H->GetPoisonSecondsLeft() >= 3, FString::Printf(TEXT("a bite leaves the hero poisoned for a few seconds (%d)"), H->GetPoisonSecondsLeft()));
		Victim = Brute;
		// Gather the pack in the open in front of the hero for the picture.
		TeleportHero(Brute->GetActorLocation());
		int32 Slot = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			if (A.IsValid())
			{
				A->SetActorLocation(H->GetActorLocation() + H->GetActorForwardVector() * 520.f + H->GetActorRightVector() * (Slot++ - 1.5f) * 230.f, false, nullptr, ETeleportType::TeleportPhysics);
				A->Stun(4.f);
			}
		}
	});
	Add(TEXT("The Hollow: picture"), 1.2f, [this]()
	{
		if (Victim.IsValid()) { Shot(TEXT("34_hollow")); }
	});
	Add(TEXT("The Hollow: venom and spores"), 2.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* Brute = Cast<APWEnemyCharacter>(Victim.Get());
		Victim = nullptr;
		if (!H || !GM()) { return; }
		// (Not "and wore off": with live behaviours on, the rest of the pack may well have bitten the hero again.)
		Check(APWCharacterBase::GetPoisonTicksDealt() >= SavedA + 3, FString::Printf(TEXT("the venom ticked once a second (%d ticks)"), APWCharacterBase::GetPoisonTicksDealt() - FMath::RoundToInt(SavedA)));
		H->CurePoison(0.f);
		if (Brute && !Brute->IsDead())
		{
			Brute->SetActorLocation(H->GetActorLocation() + H->GetActorRightVector() * 220.f, false, nullptr, ETeleportType::TeleportPhysics);
			UPWCombatLibrary::ApplyDamage(H, Brute, 100000000.f);
			Check(Brute->IsDead() && H->IsPoisoned(), TEXT("a Hollow Brute bursts into spores that poison a hero standing next to it"));
		}
		for (const TWeakObjectPtr<APWEnemyCharacter>& A : GM()->GetAmbushers())
		{
			if (A.IsValid() && !A->IsDead()) { A->Destroy(); }
		}
		RefillHero();
	});
	Add(TEXT("Rescue mission"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !GM() || !Contact) { return; }
		if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted)
		{
			Note(FString::Printf(TEXT("dropping the mission in progress (%s)"), *GM()->GetMissionObjectiveText()));
			GM()->AbandonMission();
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f);
		GM()->bForceRescueNext = true;
		GM()->TryInteract(H);
		APWHostage* Taken = GM()->GetHostage();
		Check(GM()->GetMissionType() == EPWMissionType::Rescue && GM()->GetMissionState() == EPWMissionState::Active && Taken && Taken->IsCaptive(),
			FString::Printf(TEXT("the contact can send the hero to rescue a hostage (%s)"), *GM()->GetMissionObjectiveText()));
		if (!Taken) { return; }
		Check(GM()->GetObjectiveActor() == Taken, TEXT("the marker points at the hostage"));
		Note(FString::Printf(TEXT("%s is held %.0f m from the contact with %d captors"), *Taken->GetHostageName(), FVector::Dist(Taken->GetActorLocation(), Contact->GetActorLocation()) / 100.f, GM()->GetCaptorsLeft()));
		TeleportHero(Taken->GetActorLocation() + FVector(150.f, 0.f, 0.f));
		Check(GM()->GetCaptorsLeft() > 0, FString::Printf(TEXT("the hostage is guarded (%d captors)"), GM()->GetCaptorsLeft()));
		GM()->TryInteract(H);
		Check(Taken->IsCaptive(), TEXT("the hostage cannot be freed while captors stand guard"));
		Shot(TEXT("35_rescue_hostage"));
	});
	Add(TEXT("Rescue mission: free the hostage"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWHostage* Taken = GM() ? GM()->GetHostage() : nullptr;
		if (!H || !Taken || GM()->GetMissionType() != EPWMissionType::Rescue) { return; }
		for (APWEnemyCharacter* Captor : AliveMembers(GM()->GetRescueGroup()))
		{
			UPWCombatLibrary::ApplyDamage(H, Captor, 100000000.f);
		}
		Check(GM()->GetCaptorsLeft() == 0, TEXT("with the gang down there are no captors left"));
		TeleportHero(Taken->GetActorLocation() + FVector(150.f, 0.f, 0.f));
		GM()->TryInteract(H);
		Check(Taken->IsFollowing(), FString::Printf(TEXT("E frees the hostage, who then follows (%s)"), *GM()->GetMissionObjectiveText()));
		Check(GM()->GetObjectiveActor() && GM()->GetObjectiveActor()->IsA<APWContactNPC>(), TEXT("the marker now points home"));
		// Walk off a little way: the hostage should come along on foot.
		TeleportHero(H->GetActorLocation() + FVector(900.f, 0.f, 0.f));
	});
	Add(TEXT("Rescue mission: the walk home"), 2.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWHostage* Taken = GM() ? GM()->GetHostage() : nullptr;
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !Taken || !Contact || !Taken->IsFollowing()) { return; }
		Check(Taken->GetDistanceWalked() > 300.f && FVector::Dist2D(Taken->GetActorLocation(), H->GetActorLocation()) < 500.f,
			FString::Printf(TEXT("the hostage walks after the hero (%.0f cm covered, %.0f cm away)"), Taken->GetDistanceWalked(), FVector::Dist2D(Taken->GetActorLocation(), H->GetActorLocation())));
		Shot(TEXT("36_rescue_following"));
		TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f);
	});
	Add(TEXT("Rescue mission: home safe"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || GM()->GetMissionType() != EPWMissionType::Rescue) { return; }
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact && GM()->GetRescuesDone() >= 1, FString::Printf(TEXT("bringing the hostage to the contact finishes the job (%s)"), *GM()->GetMissionObjectiveText()));
		{
			// With more gangs about, a shell or a shove can move the hero off the contact between steps: this check is
			// about the hand-in, so stand next to the contact again first.
			TActorIterator<APWContactNPC> Home(GetWorld());
			if (Home)
			{
				const float Away = FVector::Dist2D(H->GetActorLocation(), Home->GetActorLocation());
				if (Away > 250.f || H->IsStunned()) { Note(FString::Printf(TEXT("hero was %.0f cm from the contact (held %d): moved back beside the contact"), Away, H->IsStunned() ? 1 : 0)); }
				H->BreakFree(5.f);
				TeleportHero(Home->GetActorLocation() + Home->GetActorForwardVector() * 180.f);
			}
		}
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete, TEXT("the contact pays out for the rescue"));
		RefillHero();
	});
	Add(TEXT("Hollow boss"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		Victim = nullptr;
		if (!H || !PS || !StreetGroup.IsValid()) { return; }
		RefillHero();
		StreetGroup->BeginMission(PS->GetHeroLevel(), FText::FromString(TEXT("The Maw")), EPWFaction::Hollow);
		APWEnemyCharacter* Boss = StreetGroup->GetBoss();
		Check(Boss && Boss->GetFaction() == EPWFaction::Hollow && Boss->GetCharacterName().ToString() == TEXT("The Maw"), TEXT("a boss hunt can be against a Hollow beast"));
		if (!Boss) { return; }
		Note(Describe(Boss));
		Check(Boss->GetPrimaryAttack() == UPWAbility_HollowBossMelee::StaticClass(), TEXT("the beast fights with venomous claws"));
		int32 Creatures = 0;
		for (APWEnemyCharacter* Member : AliveMembers(StreetGroup.Get()))
		{
			Creatures += Member->GetFaction() == EPWFaction::Hollow ? 1 : 0;
			if (Member != Boss) { Member->Destroy(); }
		}
		Check(Creatures >= 2, FString::Printf(TEXT("its pack is Hollow too (%d creatures)"), Creatures));
		// Stand in front of it and take a blow.
		TeleportHero(Boss->GetActorLocation() + Boss->GetActorForwardVector() * 230.f);
		if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(Boss->GetController())) { AI->Aggro(H, false); }
		Boss->FaceTowards(H->GetActorLocation());
		Boss->TryActivatePower(Boss->GetPrimaryAttack());
		Victim = Boss;
	});
	Add(TEXT("Hollow boss: picture"), 0.9f, [this]()
	{
		if (Hero() && LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PW/Energy/SM_Ring.SM_Ring")))
		{
			APWPowerVisual* Wave = APWPowerVisual::SpawnPulse(this, Hero()->GetActorLocation() + FVector(0.f, 0.f, 3000.f), 600.f, FLinearColor::Red, 0.2f);
			Check(Wave && Wave->IsRing(), TEXT("A big area pulse is a shockwave ring, not a ball of colour round the camera"));
		}
		if (Victim.IsValid()) { Shot(TEXT("37_hollow_boss")); }
	});
	Add(TEXT("Camera: a villain where the camera is"), 0.4f, [this]()
	{
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
		if (!Victim.IsValid() || !Camera) { return; }
		if (AController* C = Victim->GetController()) { C->StopMovement(); }
		Victim->GetCharacterMovement()->DisableMovement(); // (it would walk out of the camera before the look)
		Victim->SetActorLocation(Camera->GetCameraLocation(), false, nullptr, ETeleportType::TeleportPhysics);
	});
	Add(TEXT("Camera: still where the camera is"), 0.15f, [this]()
	{
		// (A hero knocked about by the fight carries the camera off with them: put the villain back in it just before the look.)
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
		if (!Victim.IsValid() || !Camera) { return; }
		if (APWPlayerCharacter* H = Hero()) { H->GetCharacterMovement()->StopMovementImmediately(); }
		Victim->SetActorLocation(Camera->GetCameraLocation(), false, nullptr, ETeleportType::TeleportPhysics);
	});
	Add(TEXT("Camera: it is not drawn"), 0.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!Victim.IsValid() || !H) { return; }
		Check(H->GetNumCameraHidden() >= 1 && !Victim->GetMesh()->bRenderInMainPass && H->GetMesh()->bRenderInMainPass,
			FString::Printf(TEXT("A villain the camera is inside of is not drawn, and the hero still is (%d hidden)"), H->GetNumCameraHidden()));
		Shot(TEXT("37b_camera_inside"));
		Victim->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	});
	Add(TEXT("Hollow boss: venom and the cure"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWEnemyCharacter* Boss = Cast<APWEnemyCharacter>(Victim.Get());
		Victim = nullptr;
		if (!H || !PS || !Boss) { return; }
		if (!H->IsPoisoned()) { H->AddPoison(6.f, 6, Boss); Note(TEXT("the blow did not land in time: poisoned the hero directly")); }
		Check(H->IsPoisoned(), TEXT("the beast's claws poison the hero"));
		for (int32 i = 0; i < APWPlayerState::MaxInspirations && PS->GetInspirations().Num() >= APWPlayerState::MaxInspirations; ++i)
		{
			PS->UseInspiration(i);
		}
		const bool bAdded = PS->AddInspiration(EPWInspiration::Purge);
		const int32 Slot = PS->GetInspirations().Find(EPWInspiration::Purge);
		Check(bAdded && Slot != INDEX_NONE && APWPlayerState::GetInspirationName(EPWInspiration::Purge) == TEXT("Purge"), TEXT("a Purge inspiration can be carried"));
		Check(PS->UseInspiration(Slot) && !H->IsPoisoned() && H->IsPoisonImmune(), TEXT("Purge cures the poison"));
		H->AddPoison(6.f, 6, Boss);
		Check(!H->IsPoisoned(), FString::Printf(TEXT("and blocks new doses for a while (%.0fs left)"), H->GetPoisonImmunityLeft()));
		UPWCombatLibrary::ApplyDamage(H, Boss, 100000000.f);
		StreetGroup->Retire();
		RefillHero();
	});
	Add(TEXT("City map"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->SetEnhanceScreenOpen(true);
		H->SetMapOpen(true);
		Check(H->IsMapOpen() && !H->IsEnhanceScreenOpen(), TEXT("M opens the city map and closes other screens"));
	});
	Add(TEXT("City map: picture"), 0.5f, [this]()
	{
		if (Hero() && Hero()->IsMapOpen()) { Shot(TEXT("38_city_map")); }
	});
	Add(TEXT("City map: contents"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
		const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
		if (!H || !HUD) { return; }
		int32 Groups = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Groups += It->HasSpawned() ? 1 : 0; }
		Check(HUD->GetLastMapMarkers() >= Groups + 1 + GM()->GetExplorationMarkers().Num(),
			FString::Printf(TEXT("the map shows the gangs, the contact and the places to find (%d markers for %d gangs)"), HUD->GetLastMapMarkers(), Groups));
		H->SetMapOpen(false);
		Check(!H->IsMapOpen(), TEXT("M again closes it"));
	});
	Add(TEXT("Summon Familiar"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !StreetGroup.IsValid()) { return; }
		RefillHero();
		H->BreakFree(30.f);
		// A fresh gang to fight, and the hero a little way off.
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { E->Destroy(); }
		StreetGroup->SpawnGroup();
		TeleportHero(StreetGroup->GetActorLocation() + FVector(900.f, 0.f, 0.f));
		PS->LearnPower(UPWAbility_SummonFamiliar::StaticClass());
		SavedA = PS->GetXP() + 100000.f * PS->GetHeroLevel();
		Check(H->TryActivatePower(UPWAbility_SummonFamiliar::StaticClass()), TEXT("Summon Familiar can be used"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Familiar), TEXT("Psychic FX: Familiar draws without collision"));
		APWEnemyCharacter* Pet = UPWAbility_SummonFamiliar::FindFamiliar(this);
		Check(Pet && Pet->IsSummoned() && !UPWCombatLibrary::AreHostile(H, Pet) && Pet->GetCharacterName().ToString() == TEXT("Psi Familiar"), TEXT("a Psi Familiar appears on the hero's side"));
		if (!Pet) { return; }
		Note(Describe(Pet));
		Check(Pet->GetCharacterLevel() == H->GetCharacterLevel(), FString::Printf(TEXT("it is the hero's level (%d)"), Pet->GetCharacterLevel()));
		Victim = Pet;
	});
	Add(TEXT("Summon Familiar: picture"), 1.2f, [this]()
	{
		if (Victim.IsValid()) { Shot(TEXT("39_familiar")); }
	});
	Add(TEXT("Summon Familiar: it fights"), 3.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* Pet = Cast<APWEnemyCharacter>(Victim.Get());
		if (!H || !Pet || !StreetGroup.IsValid()) { Victim = nullptr; return; }
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(Pet->GetController());
		int32 Hurt = 0, Left = 0;
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { ++Left; Hurt += E->GetHealth() < E->GetMaxHealth() ? 1 : 0; }
		const APWCharacterBase* Prey = AI ? AI->GetCombatTarget() : nullptr;
		Check((Prey && UPWCombatLibrary::AreHostile(Pet, Prey)) || Hurt > 0, FString::Printf(TEXT("the familiar attacks villains by itself (target: %s, %d of %d villains hurt)"),
			Prey ? *Prey->GetCharacterName().ToString() : TEXT("none"), Hurt, Left));
		// Now leave it far behind.
		for (APWEnemyCharacter* E : AliveMembers(StreetGroup.Get())) { E->Destroy(); }
		TeleportHero(H->GetActorLocation() + FVector(3500.f, 0.f, 0.f));
	});
	Add(TEXT("Summon Familiar: it keeps up"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* Pet = Cast<APWEnemyCharacter>(Victim.Get());
		if (!H || !Pet) { Victim = nullptr; return; }
		Check(FVector::Dist2D(Pet->GetActorLocation(), H->GetActorLocation()) < 900.f, FString::Printf(TEXT("left far behind, the familiar catches up (%.0f cm away)"), FVector::Dist2D(Pet->GetActorLocation(), H->GetActorLocation())));
		// A second summon replaces the first.
		H->TryActivatePower(UPWAbility_SummonFamiliar::StaticClass());
		int32 Count = 0;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { Count += (It->IsSummoned() && !It->IsDead() && !It->IsActorBeingDestroyed()) ? 1 : 0; }
		Check(Count == 1, FString::Printf(TEXT("only one familiar at a time (%d)"), Count));
		if (APWEnemyCharacter* Now = UPWAbility_SummonFamiliar::FindFamiliar(this))
		{
			Now->EndConfuse();
			Check(UPWAbility_SummonFamiliar::FindFamiliar(this) == nullptr || UPWAbility_SummonFamiliar::FindFamiliar(this)->IsActorBeingDestroyed(), TEXT("when its time is up the familiar fades instead of turning on the hero"));
		}
		Victim = nullptr;
		RefillHero();
	});
	Add(TEXT("Badges for the new content"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!PS || !H) { return; }
		Check(PS->GetRescues() >= 1 && PS->HasBadge(12), FString::Printf(TEXT("bringing a hostage home earns the Rescuer badge (%d rescues)"), PS->GetRescues()));
		Check(!PS->HasBadge(13), TEXT("Guardian Angel needs three rescues"));
		Note(FString::Printf(TEXT("Hollow creatures defeated so far: %d; familiar defeats: %d"), PS->GetHollowDefeats(), PS->GetFamiliarDefeats()));
		Check(PS->GetHollowDefeats() >= 1, TEXT("defeated Hollow creatures are counted"));
		for (int32 i = PS->GetHollowDefeats(); i < 25; ++i) { PS->RecordHollowDefeat(); }
		for (int32 i = PS->GetFamiliarDefeats(); i < 10; ++i) { PS->RecordFamiliarDefeat(); }
		Check(PS->HasBadge(14) && PS->HasBadge(15), TEXT("Exterminator and Summoner are earned at 25 Hollow and 10 familiar defeats"));
		Check(APWPlayerState::GetBadgeName(15) == TEXT("Summoner") && !APWPlayerState::GetBadgeRequirement(15).IsEmpty(), TEXT("the new badges have names and requirements"));
		H->SetInfoScreenOpen(true);
	});
	Add(TEXT("Badges: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("40_badges")); }
	});
	Add(TEXT("Badges: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetInfoScreenOpen(false); }
	});
	Add(TEXT("Patrol XP"), 0.4f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		Check(APWPlayerState::PatrolXPForHoursAway(10.0, 1000) == 500 && APWPlayerState::PatrolXPForHoursAway(48.0, 1000) == 1000 && APWPlayerState::PatrolXPForHoursAway(-3.0, 1000) == 0,
			TEXT("time away earns 5% of a level per hour, capped at one level"));
		if (PS->IsMaxLevel()) { Note(TEXT("hero is at the level cap: no XP to boost")); return; }
		PS->AddPatrolXP(100000000);
		Check(PS->GetPatrolXP() == PS->GetXPForNextLevel(), FString::Printf(TEXT("the pool holds at most one level's worth (%d)"), PS->GetPatrolXP()));
		const int32 PoolBefore = PS->GetPatrolXP();
		const int32 LevelBefore = PS->GetHeroLevel();
		const int32 XPBefore = PS->GetXP();
		const bool bDebt = PS->GetXPDebt() > 0;
		PS->AddXP(40);
		const int32 Used = PoolBefore - PS->GetPatrolXP();
		Check(Used == (bDebt ? 10 : 20), FString::Printf(TEXT("earning 40 XP takes a 50%% bonus out of the pool (%d used)"), Used));
		if (!bDebt && PS->GetHeroLevel() == LevelBefore)
		{
			Check(PS->GetXP() == XPBefore + 60, FString::Printf(TEXT("and is worth 60 (%d -> %d)"), XPBefore, PS->GetXP()));
		}
	});
	Add(TEXT("Patrol XP: picture"), 0.5f, [this]()
	{
		if (HeroState() && HeroState()->GetPatrolXP() > 0) { Shot(TEXT("41_patrol_xp")); }
	});
	Add(TEXT("Second contact"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> First(GetWorld());
		APWContactNPC* Rift = GM() ? GM()->GetRiftContact() : nullptr;
		Check(Rift != nullptr && Rift->bRiftContact, TEXT("a second contact has set up elsewhere in the city"));
		if (!H || !PS || !First || !Rift) { return; }
		Note(FString::Printf(TEXT("%s stands %.0f m from %s, %.0f cm higher"), *Rift->GetContactName().ToString(), FVector::Dist(Rift->GetActorLocation(), First->GetActorLocation()) / 100.f, *First->GetContactName().ToString(),
			Rift->GetActorLocation().Z - First->GetActorLocation().Z));
		Check(FMath::Abs(Rift->GetActorLocation().Z - First->GetActorLocation().Z) < 120.f, TEXT("at street level, like the first"));
		Check(*First != Rift && FVector::Dist(Rift->GetActorLocation(), First->GetActorLocation()) > 2500.f, TEXT("well away from the first"));
		if (GM()->GetMissionState() == EPWMissionState::Active || GM()->GetMissionState() == EPWMissionState::ReturnToContact) { GM()->AbandonMission(); }
		RefillHero();
		H->BreakFree(30.f);
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 180.f);
		// Too green: she sends the hero away.
		const int32 RealMin = Rift->MinLevel;
		Rift->MinLevel = PS->GetHeroLevel() + 1;
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() != EPWMissionState::Active, FString::Printf(TEXT("she will not work with a hero below level %d"), Rift->MinLevel));
		Rift->MinLevel = RealMin;
		GM()->TryInteract(H);
		APWEnemyCharacter* Boss = GM()->GetMissionGroup() ? GM()->GetMissionGroup()->GetBoss() : nullptr;
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionType() == EPWMissionType::BossHunt && Boss && Boss->GetFaction() == EPWFaction::Hollow,
			FString::Printf(TEXT("her first job is a Hollow beast hunt (%s)"), *GM()->GetMissionObjectiveText()));
		// Step back for the picture.
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 420.f);
		AimTarget = Rift;
	});
	Add(TEXT("Second contact: picture"), 0.8f, [this]()
	{
		if (GM() && GM()->GetRiftContact()) { Shot(TEXT("42_second_contact")); }
		AimTarget = nullptr;
	});
	Add(TEXT("Second contact: the job"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> First(GetWorld());
		APWContactNPC* Rift = GM() ? GM()->GetRiftContact() : nullptr;
		APWEnemyCharacter* Boss = (GM() && GM()->GetMissionGroup()) ? GM()->GetMissionGroup()->GetBoss() : nullptr;
		if (!H || !First || !Rift || !Boss || GM()->GetMissionType() != EPWMissionType::BossHunt) { return; }
		UPWCombatLibrary::ApplyDamage(H, Boss, 100000000.f);
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact && GM()->GetObjectiveActor() == Rift, TEXT("with the beast down, the marker leads back to her"));
		TeleportHero(First->GetActorLocation() + First->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact, TEXT("the first contact will not sign off someone else's job"));
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && GM()->GetRiftJobsDone() == 1, TEXT("she pays out for her own job"));
		GM()->TryInteract(H);
		Check(GM()->GetMissionType() == EPWMissionType::Rescue && GM()->GetHostage() != nullptr, FString::Printf(TEXT("her next job is a rescue (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->AbandonMission();
		RefillHero();
	});

	// --- Third contact: the Lamplight Watch, with jobs of her own and no story arc. ---
	Add(TEXT("Third contact"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> First(GetWorld());
		APWContactNPC* Rift = GM() ? GM()->GetRiftContact() : nullptr;
		APWContactNPC* Watch = GM() ? GM()->GetWatchContact() : nullptr;
		Check(Watch != nullptr && Watch->bWatchContact && !Watch->bRiftContact, TEXT("a third contact has set up elsewhere in the city"));
		if (!H || !PS || !First || !Watch) { return; }
		Check(*First != Watch && FVector::Dist(Watch->GetActorLocation(), First->GetActorLocation()) > 2500.f && FMath::Abs(Watch->GetActorLocation().Z - First->GetActorLocation().Z) < 120.f,
			TEXT("at street level, well away from the first"));
		Check(!Rift || FVector::Dist(Watch->GetActorLocation(), Rift->GetActorLocation()) > 1500.f,
			FString::Printf(TEXT("and not on the second contact's doorstep (%.0f m apart)"), Rift ? FVector::Dist(Watch->GetActorLocation(), Rift->GetActorLocation()) / 100.f : 0.f));
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		const USkeletalMeshComponent* Body = Watch->GetBodyMesh();
		if (USkeletalMesh* Model = Settings->WatchContact.Mesh.LoadSynchronous())
		{
			int32 Pieces = 0;
			for (const USceneComponent* Child : Body->GetAttachChildren()) { if (Cast<USkeletalMeshComponent>(Child) && Cast<USkeletalMeshComponent>(Child)->GetSkeletalMeshAsset()) { ++Pieces; } }
			Check(Body->GetSkeletalMeshAsset() == Model && Pieces == Settings->WatchContact.Extras.Num() && (Body->IsPlaying() || Cast<UPWSimpleAnimInstance>(Body->GetAnimInstance())), // (with a greeting to give, her idle is played by our own animation class)
				FString::Printf(TEXT("she wears her own model with all %d of its pieces, and stands breathing (head bone %s)"), Pieces, Body->GetBoneIndex(TEXT("head")) != INDEX_NONE ? TEXT("found") : TEXT("not found")));
		}
		else
		{
			Note(TEXT("her character pack is not installed: she looks like the first contact, or a pillar"));
		}
		if (GM()->GetMissionState() == EPWMissionState::Active || GM()->GetMissionState() == EPWMissionState::ReturnToContact) { GM()->AbandonMission(); }
		RefillHero();
		H->BreakFree(30.f);
		TeleportHero(Watch->GetActorLocation() + Watch->GetActorForwardVector() * 180.f);
		const int32 RealMin = Watch->MinLevel;
		Watch->MinLevel = 1;
		const int32 ArcBefore = PS->GetArcParts(false);
		GM()->TryInteract(H);
		Watch->MinLevel = RealMin;
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionType() == EPWMissionType::Rescue && GM()->GetHostage() != nullptr && GM()->GetMissionArcPart() == 0,
			FString::Printf(TEXT("her first job is someone to bring home, outside the story arcs (%s)"), *GM()->GetMissionObjectiveText()));
		Check(PS->GetArcParts(false) == ArcBefore, TEXT("she leaves the first contact's story where it was"));
	});
	Add(TEXT("Third contact: close-up"), 1.6f, [this]() { if (GM() && GM()->GetWatchContact()) { Shot(TEXT("74_third_contact_talk")); } });
	Add(TEXT("Third contact: step back"), 0.3f, [this]()
	{
		APWContactNPC* Watch = GM() ? GM()->GetWatchContact() : nullptr;
		if (!Watch || !Hero()) { return; }
		Hero()->EndTalk();
		TeleportHero(Watch->GetActorLocation() + Watch->GetActorForwardVector() * 420.f);
		AimTarget = Watch;
	});
	Add(TEXT("Third contact: picture"), 0.8f, [this]()
	{
		if (GM() && GM()->GetWatchContact()) { Shot(TEXT("75_third_contact")); }
		AimTarget = nullptr;
	});
	Add(TEXT("Third contact: free the hostage"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWContactNPC* Watch = GM() ? GM()->GetWatchContact() : nullptr;
		APWHostage* Taken = GM() ? GM()->GetHostage() : nullptr;
		if (!H || !Watch || !Taken || GM()->GetMissionType() != EPWMissionType::Rescue) { return; }
		for (APWEnemyCharacter* Captor : AliveMembers(GM()->GetRescueGroup()))
		{
			UPWCombatLibrary::ApplyDamage(H, Captor, 100000000.f);
		}
		TeleportHero(Taken->GetActorLocation() + FVector(150.f, 0.f, 0.f));
		GM()->TryInteract(H);
		Check(Taken->IsFollowing() && GM()->GetObjectiveActor() == Watch, TEXT("once freed, the marker leads back to her and not to the first contact"));
		TeleportHero(Watch->GetActorLocation() + Watch->GetActorForwardVector() * 180.f);
	});
	Add(TEXT("Third contact: the next job"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWContactNPC* Watch = GM() ? GM()->GetWatchContact() : nullptr;
		if (!H || !Watch || GM()->GetMissionType() != EPWMissionType::Rescue) { return; }
		H->BreakFree(5.f);
		TeleportHero(Watch->GetActorLocation() + Watch->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && GM()->GetWatchJobsDone() == 1, FString::Printf(TEXT("she pays out for her own job (%s)"), *GM()->GetMissionObjectiveText()));
		const int32 RealMin = Watch->MinLevel;
		Watch->MinLevel = 1;
		GM()->TryInteract(H);
		Watch->MinLevel = RealMin;
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionType() == EPWMissionType::Recover && GM()->GetMissionArcPart() == 0,
			FString::Printf(TEXT("her next job is stolen goods to fetch back (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->AbandonMission();
		RefillHero();
	});

	// --- A hero look with a body of its own: another skeleton, its own animation, and back again. ---
	Add(TEXT("Hero body of its own"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		if (!H || !PS) { return; }
		int32 Own = INDEX_NONE;
		for (int32 i = 0; i < Settings->Costumes.Num(); ++i)
		{
			if (!Settings->Costumes[i].Body.IdleAnim.IsNull() && Settings->Costumes[i].Mesh.LoadSynchronous() && Settings->Costumes[i].Body.IdleAnim.LoadSynchronous()) { Own = i; }
		}
		if (Own == INDEX_NONE || H->IsUsingPlaceholder())
		{
			Note(TEXT("no hero costume with a body of its own is installed: skipped"));
			return;
		}
		const FPWCostume& Look = Settings->Costumes[Own];
		const int32 Before = PS->GetCostume();
		auto Pieces = [H]()
		{
			int32 Count = 0;
			for (const USceneComponent* Child : H->GetMesh()->GetAttachChildren()) { const USkeletalMeshComponent* Piece = Cast<USkeletalMeshComponent>(Child); if (Piece && Piece->GetSkeletalMeshAsset() && Piece->ComponentHasTag(TEXT("PWLookExtra"))) { ++Count; } }
			return Count;
		};
		PS->SetCostume(Own + 1);
		H->ApplyCostume();
		UPWSimpleAnimInstance* Simple = H->GetSimpleAnim();
		Check(H->HasOwnBody() && H->IsUsingSimpleAnim() && Simple && H->GetMesh()->GetSkeletalMeshAsset() == Look.Mesh.Get() && Pieces() == Look.Extras.Num(),
			FString::Printf(TEXT("the \"%s\" look brings its own body: model %s with %d pieces, moved by its own animations"), *Look.Name, *GetNameSafe(H->GetMesh()->GetSkeletalMeshAsset()), Pieces()));
		Check(H->GetNumSimpleAttacks() >= 2 && H->GetNumSimpleHits() >= 1 && Simple && Simple->bPinToSpot,
			FString::Printf(TEXT("it has %d strikes and %d flinches, and stays over its feet"), H->GetNumSimpleAttacks(), H->GetNumSimpleHits()));
		H->PlayMontageByKey(TEXT("MindBolt"));
		Check(Simple && Simple->IsActionPlaying(), FString::Printf(TEXT("using a power plays one of its strikes (%s)"), Simple ? *GetNameSafe(Simple->GetAction()) : TEXT("-")));
		Check(!H->PlayEmote(0) || (Simple && Simple->IsActionPlaying()), TEXT("an emote does not try the standard body's gestures on it"));
		PS->SetCostume(0);
		H->ApplyCostume();
		Check(!H->HasOwnBody() && !H->IsUsingSimpleAnim() && H->GetMesh()->GetSkeletalMeshAsset() == Settings->Player.Mesh.Get() && Pieces() == 0 && H->GetMesh()->GetAnimInstance() && !Cast<UPWSimpleAnimInstance>(H->GetMesh()->GetAnimInstance()),
			TEXT("back in the standard look the pieces are gone and the standard animation is back"));
		PS->SetCostume(Before);
		H->ApplyCostume();
	});
	Add(TEXT("Emotes"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(APWPlayerCharacter::GetEmoteCount() == 4, FString::Printf(TEXT("the hero has four emotes (%d)"), APWPlayerCharacter::GetEmoteCount()));
		if (H->GetCharacterMovement()->IsFalling()) { Note(TEXT("hero is in the air: skipping the emote")); return; }
		H->BreakFree(10.f);
		Check(H->PlayEmote(0) && H->IsEmoting(), FString::Printf(TEXT("J plays an emote (%s)"), *APWPlayerCharacter::GetEmoteName(0)));
	});
	Add(TEXT("Emotes: picture"), 0.9f, [this]()
	{
		if (Hero() && Hero()->IsEmoting()) { Shot(TEXT("43_emote")); }
	});
	Add(TEXT("Emotes: end"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !H->IsEmoting()) { return; }
		H->PlayEmote(3);
		Check(H->IsEmoting(), TEXT("a second emote replaces the first"));
	});
	Add(TEXT("Mission journal"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const TArray<FString>& Lines = PS->GetJournal();
		for (const FString& Line : Lines) { Note(Line); }
		Check(Lines.Num() >= 3 && Lines.Num() <= APWPlayerState::MaxJournal, FString::Printf(TEXT("completed missions are written in the journal (%d entries)"), Lines.Num()));
		Check(Lines.ContainsByPredicate([](const FString& L) { return L.Contains(TEXT("home safe")); }) && Lines.ContainsByPredicate([](const FString& L) { return L.Contains(TEXT("Dr. Maren Okafor")); }),
			TEXT("the rescue and the second contact's job are both recorded"));
		H->SetMapOpen(true);
		H->SetJournalOpen(true);
		Check(H->IsJournalOpen() && !H->IsMapOpen(), TEXT("L opens the journal and closes other screens"));
	});
	Add(TEXT("Mission journal: picture"), 0.5f, [this]()
	{
		if (Hero() && Hero()->IsJournalOpen()) { Shot(TEXT("44_journal")); }
	});
	Add(TEXT("Mission journal: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetJournalOpen(false); }
	});
	Add(TEXT("Titles"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->HasTitle(0) && PS->HasTitle(1) == (PS->GetHeroLevel() >= 5) && PS->HasTitle(4) == (PS->GetHeroLevel() >= 20), TEXT("titles are earned by level"));
		Check(PS->HasTitle(5) == PS->HasBadge(12) && PS->HasTitle(6) == PS->HasBadge(14), TEXT("and by badges"));
		const FString Plain = PS->GetTitledName(TEXT("Phase"));
		PS->CycleTitle();
		const FString Worn = PS->GetTitledName(TEXT("Phase"));
		Check(PS->GetTitle() > 0 && PS->HasTitle(PS->GetTitle()) && Worn != Plain && Worn.StartsWith(TEXT("Phase ")), FString::Printf(TEXT("U puts on the next earned title (%s)"), *Worn));
		// All the way round comes back to no title, and never lands on one that has not been earned.
		bool bOnlyEarned = true;
		for (int32 i = 0; i < APWPlayerState::NumTitles && PS->GetTitle() != 0; ++i)
		{
			PS->CycleTitle();
			bOnlyEarned &= PS->HasTitle(PS->GetTitle());
		}
		Check(PS->GetTitle() == 0 && bOnlyEarned, TEXT("cycling skips unearned titles and comes back to none"));
		PS->CycleTitle();
		H->SetInfoScreenOpen(true);
	});
	Add(TEXT("Titles: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("45_titles")); }
	});
	Add(TEXT("Titles: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetInfoScreenOpen(false); }
	});
	Add(TEXT("Rift event"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		RefillHero();
		H->BreakFree(30.f);
		if (GM()->HasEvent()) { Note(TEXT("a random event was running: ended it for the scripted rift")); GM()->CancelEvents(); }
		Check(GM()->StartRiftEvent(120.f) && GM()->IsRiftOpen(), TEXT("a rift can open in the streets"));
		if (!GM()->IsRiftOpen()) { return; }
		const float Dist = FVector::Dist2D(GM()->GetRiftLocation(), H->GetActorLocation());
		int32 Hollow = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : GM()->GetRiftCreatures()) { Hollow += (C.IsValid() && C->GetFaction() == EPWFaction::Hollow) ? 1 : 0; }
		Check(Hollow == 4 && GM()->GetRiftWave() == 1 && Dist > 1800.f, FString::Printf(TEXT("the first wave of Hollow creatures comes through a block or two away (%d creatures, %.0f m)"), Hollow, Dist / 100.f));
		Check(GM()->HasEvent() && GM()->GetEventLocation().Equals(GM()->GetRiftLocation()) && GM()->GetEventText().Contains(TEXT("rift")), FString::Printf(TEXT("the event panel and markers point at it (%s)"), *GM()->GetEventText()));
		Check(!GM()->StartRiftEvent(), TEXT("only one rift at a time"));
		SavedA = PS->GetInfluence();
		SavedB = GM()->GetRiftsClosed();
		TeleportHero(GM()->GetRiftLocation() + FVector(600.f, 0.f, 120.f));
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : GM()->GetRiftCreatures()) { if (C.IsValid()) { C->Stun(3.f); AimTarget = C.Get(); } }
	});
	Add(TEXT("Rift event: picture"), 1.0f, [this]()
	{
		if (GM() && GM()->IsRiftOpen()) { Shot(TEXT("46_rift")); }
		AimTarget = nullptr;
	});
	Add(TEXT("Rift event: second wave"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || !GM()->IsRiftOpen()) { return; }
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : GM()->GetRiftCreatures()) { if (C.IsValid()) { UPWCombatLibrary::ApplyDamage(H, C.Get(), 100000000.f); } }
		H->CurePoison(30.f);
	});
	Add(TEXT("Rift event: closing it"), 1.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM() || !GM()->IsRiftOpen()) { return; }
		int32 Alive = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : GM()->GetRiftCreatures()) { Alive += (C.IsValid() && !C->IsDead()) ? 1 : 0; }
		Check(GM()->GetRiftWave() == 2 && Alive == 5, FString::Printf(TEXT("clearing the first wave brings a bigger second one (wave %d, %d creatures)"), GM()->GetRiftWave(), Alive));
		for (const TWeakObjectPtr<APWEnemyCharacter>& C : GM()->GetRiftCreatures()) { if (C.IsValid()) { UPWCombatLibrary::ApplyDamage(H, C.Get(), 100000000.f); } }
	});
	Add(TEXT("Rift event: closed"), 1.6f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || !GM()) { return; }
		Check(!GM()->IsRiftOpen() && GM()->GetRiftsClosed() == FMath::RoundToInt(SavedB) + 1, TEXT("with both waves down the rift closes"));
		Check(PS->GetInfluence() > SavedA, FString::Printf(TEXT("closing it pays a bonus (influence %.0f -> %d)"), SavedA, PS->GetInfluence()));
		RefillHero();
	});
	Add(TEXT("Turned villains can be attacked"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		RefillHero();
		H->SetCurrentTarget(nullptr);
		const FVector Where = H->GetActorLocation() + H->GetActorForwardVector() * 500.f + FVector(0.f, 0.f, 40.f);
		const FTransform Transform(FRotator::ZeroRotator, Where);
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::Lieutenant, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(Transform);
		Victim = V;
		Check(UPWCombatLibrary::CanAttack(H, V) && V->Confuse(15.f), TEXT("a villain is turned"));
		Check(!UPWCombatLibrary::AreHostile(H, V) && UPWCombatLibrary::CanAttack(H, V) && !UPWCombatLibrary::CanAttack(V, H), TEXT("the hero may strike a turned villain, but it may not strike the hero"));
		H->SetCurrentTarget(V);
		Check(H->GetCurrentTarget() == V, TEXT("a turned villain can be selected as a target"));
		const float Before = V->GetHealth();
		const bool bHit = UPWCombatLibrary::ApplyDamage(H, V, 20.f);
		Check(bHit && V->GetHealth() < Before, FString::Printf(TEXT("the hero's attack hurts it (%.0f -> %.0f)"), Before, V->GetHealth()));
	});
	Add(TEXT("Turned villains: no retaliation"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = Victim.Get();
		if (!H || !V) { return; }
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(V->GetController());
		Check(V->IsConfused() && AI && AI->GetCombatTarget() != H, TEXT("it stays turned and does not hit back"));
		UPWCombatLibrary::ApplyDamage(H, V, 100000000.f);
		Check(V->IsDead(), TEXT("and it can be finished off"));
		H->SetCurrentTarget(nullptr);
	});
	Add(TEXT("Villains notice the hero's pet"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		Victim = nullptr;
		TestPet = nullptr;
		if (!H || !Nav) { return; }
		RefillHero();
		// A straight, open stretch: the pet 1300 out, a villain 900 beyond it - too far to notice the hero (1600).
		for (int32 i = 0; i < 16 && !Victim.IsValid(); ++i)
		{
			const FVector Dir = FRotator(0.f, 22.5f * i, 0.f).Vector();
			FNavLocation PetSpot, VillainSpot;
			if (!Nav->ProjectPointToNavigation(H->GetActorLocation() + Dir * 1300.f, PetSpot, FVector(120.f, 120.f, 300.f))
				|| !Nav->ProjectPointToNavigation(H->GetActorLocation() + Dir * 2200.f, VillainSpot, FVector(120.f, 120.f, 300.f)))
			{
				continue;
			}
			const FVector Up(0.f, 0.f, 120.f);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(PWSelfTestPet), false, H);
			if (GetWorld()->LineTraceSingleByChannel(Hit, VillainSpot.Location + Up, PetSpot.Location + Up, ECC_Visibility, Params)
				|| FVector::Dist2D(VillainSpot.Location, H->GetActorLocation()) < 1900.f)
			{
				continue;
			}
			bool bGangNear = false;
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It && !bGangNear; ++It)
			{
				bGangNear = !It->IsDead() && FVector::Dist(It->GetActorLocation(), PetSpot.Location) < 700.f; // (others may join in; the check is on the planted villain)
			}
			if (bGangNear) { continue; }

			const FTransform PetAt(FRotator::ZeroRotator, PetSpot.Location + Up);
			APWEnemyCharacter* Pet = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), PetAt, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			const FTransform VillainAt(FRotator::ZeroRotator, VillainSpot.Location + Up);
			APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), VillainAt, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Pet || !V) { return; }
			Pet->MarkSummoned();
			Pet->SetupEnemy(EPWEnemyRank::RangedMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			Pet->FinishSpawning(PetAt);
			Pet->BeginSummon(20.f);
			Pet->Stun(6.f); // held still, so it neither heels nor starts the fight itself
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(VillainAt);
			TestPet = Pet;
			Victim = V;
		}
		if (!Victim.IsValid()) { Note(TEXT("no open stretch of street here: skipping the pet check")); return; }
		Check(!UPWCombatLibrary::CanAttack(H, TestPet.Get()), TEXT("the hero cannot strike their own pet"));
	});
	Add(TEXT("Villains notice the hero's pet: result"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = Victim.Get();
		APWEnemyCharacter* Pet = TestPet.Get();
		if (!H || !V || !Pet) { return; }
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(V->GetController());
		Check(AI && AI->GetCombatTarget() == Pet, FString::Printf(TEXT("a villain that has not seen the hero goes for the pet (pet %.0f cm away, hero %.0f cm)"),
			FVector::Dist(V->GetActorLocation(), Pet->GetActorLocation()), FVector::Dist(V->GetActorLocation(), H->GetActorLocation())));
		Pet->Dismiss();
		UPWCombatLibrary::ApplyDamage(H, V, 100000000.f);
		RefillHero();
	});
	Add(TEXT("Story arc: part 1"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !PS || !GM() || !Contact) { return; }
		if (1 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			if (PS->GetStoryArcParts() > 0) { Note(FString::Printf(TEXT("arc already at part %d in this save"), PS->GetStoryArcParts())); }
			PS->SetStoryArcParts(0);
			SavedA = PS->GetFreeEnhancements();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 1 && GM()->GetMissionType() == EPWMissionType::Recover,
			FString::Printf(TEXT("arc part 1 is offered: the ledger pages (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetStoryArcParts() == 1, FString::Printf(TEXT("handing it in moves the arc on (%d of %d parts done)"), PS->GetStoryArcParts(), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Story arc: part 2"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !PS || !GM() || !Contact) { return; }
		if (2 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			if (PS->GetStoryArcParts() > 0) { Note(FString::Printf(TEXT("arc already at part %d in this save"), PS->GetStoryArcParts())); }
			PS->SetStoryArcParts(0);
			SavedA = PS->GetFreeEnhancements();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 2 && GM()->GetMissionType() == EPWMissionType::Rescue,
			FString::Printf(TEXT("arc part 2 is offered: the bookkeeper (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetStoryArcParts() == 2, FString::Printf(TEXT("handing it in moves the arc on (%d of %d parts done)"), PS->GetStoryArcParts(), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Story arc: part 3"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !PS || !GM() || !Contact) { return; }
		if (3 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			if (PS->GetStoryArcParts() > 0) { Note(FString::Printf(TEXT("arc already at part %d in this save"), PS->GetStoryArcParts())); }
			PS->SetStoryArcParts(0);
			SavedA = PS->GetFreeEnhancements();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f);
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 3 && GM()->GetMissionType() == EPWMissionType::BossHunt,
			FString::Printf(TEXT("arc part 3 is offered: the Ledgerkeeper (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		Check(GM()->GetMissionState() == EPWMissionState::Complete && PS->GetStoryArcParts() == 3, FString::Printf(TEXT("handing it in moves the arc on (%d of %d parts done)"), PS->GetStoryArcParts(), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Story arc: souvenir"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		const TArray<FString>& Lines = PS->GetJournal();
		Check(Lines.Num() > 0 && Lines.Last().Contains(TEXT("SOUVENIR")) && Lines.ContainsByPredicate([](const FString& L) { return L.Contains(TEXT("The Gilded Ledger, part 3")); }),
			TEXT("finishing the arc leaves a souvenir in the journal"));
		// At least one: a level gained along the way grants one of its own.
		Check(PS->GetFreeEnhancements() >= FMath::RoundToInt(SavedA) + 1, FString::Printf(TEXT("and pays a free enhancement (%d -> %d)"), FMath::RoundToInt(SavedA), PS->GetFreeEnhancements()));
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (Contact)
		{
			GM()->TryInteract(H);
			Check(GM()->GetMissionArcPart() == 0, FString::Printf(TEXT("after the arc the contact goes back to ordinary jobs (%s)"), *GM()->GetMissionObjectiveText()));
			GM()->AbandonMission();
		}
		H->SetJournalOpen(true);
	});
	Add(TEXT("Story arc: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("48_story_arc")); }
	});
	Add(TEXT("Story arc: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetJournalOpen(false); }
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (!It->IsDead() && Hero() && FVector::Dist(It->GetActorLocation(), Hero()->GetActorLocation()) < 1500.f) { It->Stun(2.f); } }
	});
	Add(TEXT("Resonance"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 500.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::Boss, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		V->Stun(30.f);
		Victim = V;
		AimTarget = V;
		H->ClearResonance();
		UPWCombatLibrary::bResonance = true;
		const float Plain = H->GetDamageMultiplier();
		const float Before = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(H, V, 10.f);
		SavedA = Before - V->GetHealth(); // what a plain hit does
		SavedB = Plain;
		Check(H->GetResonanceStacks() == 1, FString::Printf(TEXT("a landed attack starts Resonance (%d stack)"), H->GetResonanceStacks()));
		UPWCombatLibrary::ApplyDamage(H, V, 10.f);
		Check(H->GetResonanceStacks() == 1, TEXT("hits in the same instant count once (an area power is one stack)"));
	});
	Add(TEXT("Resonance: second stack"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWCharacterBase* V = Cast<APWCharacterBase>(Victim.Get());
		if (!H || !V) { return; }
		const float Before = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(H, V, 10.f);
		const float Dealt = Before - V->GetHealth();
		Check(H->GetResonanceStacks() == 2 && Dealt > SavedA * 1.03f && Dealt < SavedA * 1.05f, FString::Printf(TEXT("the next hit is 4%% stronger and adds a stack (%.1f -> %.1f)"), SavedA, Dealt));
		for (int32 i = 0; i < 8; ++i) { H->AddResonance(); }
		Check(H->GetResonanceStacks() == 2, TEXT("stacks cannot be rushed"));
	});
	Add(TEXT("Resonance: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("49_resonance")); }
	});
	Add(TEXT("Resonance: cap"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->ClearResonance();
		Check(H->GetResonanceStacks() == 0 && FMath::IsNearlyEqual(H->GetDamageMultiplier(), SavedB, 0.001f), TEXT("without stacks damage is back to normal"));
		UPWCombatLibrary::bResonance = false;
		if (Victim.IsValid()) { Victim->Destroy(); }
		Victim = nullptr;
		AimTarget = nullptr;
	});
	Add(TEXT("Rift arc: part 1"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWContactNPC* Rift = nullptr;
		for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { if (It->bRiftContact) { Rift = *It; } }
		if (!H || !PS || !GM()) { return; }
		if (!Rift) { Note(TEXT("no rift researcher in this level: skipping her arc")); return; }
		if (1 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			PS->SetArcParts(true, 0);
			SavedA = PS->GetStoryArcParts();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		const bool bOffered = GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 1 && GM()->IsMissionArcRift() && GM()->GetMissionType() == EPWMissionType::BossHunt;
		Check(bOffered, FString::Printf(TEXT("rift arc part 1 is offered: the Burrower (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		const bool bMoved = GM()->GetMissionState() == EPWMissionState::Complete && PS->GetArcParts(true) == 1 && PS->GetStoryArcParts() == FMath::RoundToInt(SavedA);
		Check(bMoved, FString::Printf(TEXT("handing it in moves her arc on, and only hers (%d of %d)"), PS->GetArcParts(true), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Rift arc: part 2"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWContactNPC* Rift = nullptr;
		for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { if (It->bRiftContact) { Rift = *It; } }
		if (!H || !PS || !GM()) { return; }
		if (!Rift) { Note(TEXT("no rift researcher in this level: skipping her arc")); return; }
		if (2 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			PS->SetArcParts(true, 0);
			SavedA = PS->GetStoryArcParts();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		const bool bOffered = GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 2 && GM()->IsMissionArcRift() && GM()->GetMissionType() == EPWMissionType::Rescue;
		Check(bOffered, FString::Printf(TEXT("rift arc part 2 is offered: the lost surveyor (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		const bool bMoved = GM()->GetMissionState() == EPWMissionState::Complete && PS->GetArcParts(true) == 2 && PS->GetStoryArcParts() == FMath::RoundToInt(SavedA);
		Check(bMoved, FString::Printf(TEXT("handing it in moves her arc on, and only hers (%d of %d)"), PS->GetArcParts(true), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Rift arc: part 3"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWContactNPC* Rift = nullptr;
		for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { if (It->bRiftContact) { Rift = *It; } }
		if (!H || !PS || !GM()) { return; }
		if (!Rift) { Note(TEXT("no rift researcher in this level: skipping her arc")); return; }
		if (3 == 1)
		{
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			GM()->CancelEvents();
			PS->SetArcParts(true, 0);
			SavedA = PS->GetStoryArcParts();
			GM()->bForceArcNext = true;
		}
		RefillHero();
		H->BreakFree(20.f);
		TeleportHero(Rift->GetActorLocation() + Rift->GetActorForwardVector() * 180.f);
		GM()->TryInteract(H);
		const bool bOffered = GM()->GetMissionState() == EPWMissionState::Active && GM()->GetMissionArcPart() == 3 && GM()->IsMissionArcRift() && GM()->GetMissionType() == EPWMissionType::BossHunt;
		Check(bOffered, FString::Printf(TEXT("rift arc part 3 is offered: the First Hunger (%s)"), *GM()->GetMissionObjectiveText()));
		GM()->CompleteObjectiveNow();
		GM()->TryInteract(H);
		const bool bMoved = GM()->GetMissionState() == EPWMissionState::Complete && PS->GetArcParts(true) == 3 && PS->GetStoryArcParts() == FMath::RoundToInt(SavedA);
		Check(bMoved, FString::Printf(TEXT("handing it in moves her arc on, and only hers (%d of %d)"), PS->GetArcParts(true), APWGameMode::StoryArcLength));
	});
	Add(TEXT("Rift arc: souvenir"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM() || PS->GetArcParts(true) < APWGameMode::StoryArcLength) { return; }
		const TArray<FString>& Lines = PS->GetJournal();
		Check(Lines.Num() > 0 && Lines.Last().Contains(TEXT("rift glass")) && Lines.ContainsByPredicate([](const FString& L) { return L.Contains(TEXT("What the Rift Remembers, part 3")); }),
			TEXT("finishing her arc leaves its own souvenir in the journal"));
		H->SetJournalOpen(true);
	});
	Add(TEXT("Rift arc: picture"), 0.5f, [this]()
	{
		if (Hero() && Hero()->IsJournalOpen()) { Shot(TEXT("53_rift_arc")); }
	});
	Add(TEXT("Rift arc: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetJournalOpen(false); }
	});
	Add(TEXT("Bulwark taunt"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		RefillHero();
		H->BreakFree(10.f);
		// Two villains fighting a turned gang-mate (as they would fight a pet), standing 3 m apart.
		APWEnemyCharacter* Trio[3] = { nullptr, nullptr, nullptr };
		for (int32 i = 0; i < 3; ++i)
		{
			const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 500.f + H->GetActorRightVector() * (i - 1) * 300.f + FVector(0.f, 0.f, 40.f));
			Trio[i] = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!Trio[i]) { return; }
			Trio[i]->SetupEnemy(i == 2 ? EPWEnemyRank::MeleeMinion : EPWEnemyRank::Lieutenant, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			Trio[i]->FinishSpawning(At);
			if (!Trio[i]->GetController()) { Trio[i]->SpawnDefaultController(); }
		}
		APWEnemyAIController* A = Cast<APWEnemyAIController>(Trio[0]->GetController());
		APWEnemyAIController* B = Cast<APWEnemyAIController>(Trio[1]->GetController());
		const bool bTurned = Trio[2]->Confuse(30.f);
		if (A && B && bTurned)
		{
			PS->AddInfluence(100000);
			PS->SetArchetype(0);
			A->Aggro(Trio[2], false);
			B->Aggro(Trio[2], false);
			const bool bBusy = A->GetCombatTarget() == Trio[2] && B->GetCombatTarget() == Trio[2];
			UPWCombatLibrary::ApplyDamage(H, Trio[0], 1.f);
			const bool bOnlyVictim = A->GetCombatTarget() == H && B->GetCombatTarget() == Trio[2];
			Check(bBusy && bOnlyVictim, TEXT("an ordinary hero's hit pulls the villain it lands on, and nobody else"));
			UPWCombatLibrary::ApplyDamage(Trio[2], Trio[0], 1.f);
			const bool bPulledOff = A->GetCombatTarget() == Trio[2];
			Check(bPulledOff, TEXT("...and that villain turns away again when someone else hits it"));
			PS->SetArchetype(2);
			UPWCombatLibrary::ApplyDamage(H, Trio[0], 1.f);
			const bool bBoth = A->GetCombatTarget() == H && B->GetCombatTarget() == H;
			Check(bBoth, TEXT("a Bulwark's hit taunts the villain and the one fighting beside it"));
			UPWCombatLibrary::ApplyDamage(Trio[2], Trio[0], 1.f);
			UPWCombatLibrary::ApplyDamage(Trio[2], Trio[1], 1.f);
			const bool bStuck = A->GetCombatTarget() == H && B->GetCombatTarget() == H && A->IsTaunted();
			Check(bStuck, TEXT("taunted villains stay on the Bulwark when someone else hits them"));
			PS->SetArchetype(0);
		}
		else
		{
			Note(FString::Printf(TEXT("taunt not checked (AI %d/%d, turned %d)"), A ? 1 : 0, B ? 1 : 0, bTurned ? 1 : 0));
		}
		for (APWEnemyCharacter* E : Trio) { E->Destroy(); }
		RefillHero();
	});
	Add(TEXT("Under the street"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->BreakFree(10.f);
	});
	Add(TEXT("Under the street: drop"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		SavedLoc = H->GetActorLocation();
		Check(H->GetCharacterMovement()->IsMovingOnGround(), TEXT("the hero is standing on the street"));
		H->SetActorLocation(SavedLoc - FVector(0.f, 0.f, 3000.f), false, nullptr, ETeleportType::TeleportPhysics);
	});
	Add(TEXT("Under the street: rescued"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const FVector Now = H->GetActorLocation();
		const bool bBack = Now.Z > SavedLoc.Z - 200.f && FVector::Dist2D(Now, SavedLoc) < 500.f;
		Check(bBack, FString::Printf(TEXT("a hero dropped 30 m under the street is put back on solid ground (%.0f cm from where they stood)"), FVector::Dist(Now, SavedLoc)));
		RefillHero();
	});
	Add(TEXT("Create your hero"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		H->BreakFree(30.f);
		const bool bNotOffered = !H->IsCreateScreenOpen() && !PS->ConsumeCreationOffer();
		Check(bNotOffered, TEXT("the create-your-hero panel is not forced on the automated playthrough's hero"));
		PS->SetCostume(0);
		H->SetCreateScreenOpen(true);
		PressKey(EKeys::F6);
	});
	Add(TEXT("Create your hero: picture"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const bool bDressed = APWPlayerState::GetNumCostumes() < 2 || PS->GetCostume() == 1;
		Check(H->IsCreateScreenOpen() && bDressed, FString::Printf(TEXT("F6 changes the costume while the panel is open (%s)"), *APWPlayerState::GetCostumeName(PS->GetCostume())));
		Shot(TEXT("59_create_hero"));
	});
	Add(TEXT("Create your hero: start"), 1.0f, [this]()
	{
		PressKey(EKeys::Enter);
	});
	Add(TEXT("Create your hero: closed"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(!H->IsCreateScreenOpen(), TEXT("Enter closes the panel"));
		H->SetCreateScreenOpen(false);
		PS->SetCostume(0);
	});
	Add(TEXT("Robbery"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		RefillHero();
		H->BreakFree(60.f);
		H->AddDamageResistance(1.f, 60.f);
		SavedA = 0.f; // (stays 0 if no robbery could be placed: the later steps then skip)
	});
	Add(TEXT("Robbery: the hold-up"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		bool bStarted = false;
		for (int32 Try = 0; Try < 4 && !bStarted; ++Try) { bStarted = GM()->StartRobberyEvent(); }
		APWEnemyCharacter* Runner = GM()->GetRobberyBagman();
		if (!bStarted || !Runner)
		{
			Note(TEXT("no open spot for a robbery near the contact this run: not checked"));
			return;
		}
		SavedA = FVector::Dist2D(Runner->GetActorLocation(), GM()->GetRobberyGetaway());
		SavedLoc = Runner->GetActorLocation();
		const bool bSetUp = GM()->IsRobbery() && GM()->HasEvent() && !GM()->IsBagmanRunning() && SavedA > 4500.f && GM()->GetEventText().Contains(TEXT("Robbery"));
		Check(bSetUp, FString::Printf(TEXT("a robbery is called in: %s, %.0f m from the hero, getaway %.0f m from the hold-up"), *Runner->GetCharacterName().ToString(),
			FVector::Dist(Runner->GetActorLocation(), H->GetActorLocation()) / 100.f, SavedA / 100.f));
		const bool bNoSecond = !GM()->StartRobberyEvent() && !GM()->StartRiftEvent();
		Check(bNoSecond, TEXT("no second event starts while the robbery is on"));
		GM()->ForceRobberyRun();
	});
	Add(TEXT("Robbery: the run"), 5.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* Runner = GM() ? GM()->GetRobberyBagman() : nullptr;
		if (!H || !Runner || SavedA <= 0.f) { return; }
		APWEnemyAIController* AI = Cast<APWEnemyAIController>(Runner->GetController());
		const float Left = FVector::Dist2D(Runner->GetActorLocation(), GM()->GetRobberyGetaway());
		// (Ground covered, not straight-line gain: his route may start by going round a corner.)
		const float Covered = FVector::Dist2D(Runner->GetActorLocation(), SavedLoc);
		// (Held up at the start now and then - a car, a passer-by - he works free within a couple of seconds: then he has
		// covered less ground but is plainly on his way.)
		const bool bRunning = GM()->IsBagmanRunning() && AI && AI->IsEscaping() && (Covered > 500.f || (Covered > 250.f && Runner->GetVelocity().Size2D() > 200.f));
		if (!bRunning) { Note(FString::Printf(TEXT("bagman: %s"), *Describe(Runner))); }
		Check(bRunning, FString::Printf(TEXT("the bagman runs for his getaway (%.0f m covered in 4 s, %.0f m closer, %.0f m to go)"), Covered / 100.f, (SavedA - Left) / 100.f, Left / 100.f));
		UPWCombatLibrary::ApplyDamage(H, Runner, 1.f);
		const bool bKeepsRunning = AI && AI->IsEscaping() && AI->GetCombatTarget() != H && !Runner->IsDead();
		Check(bKeepsRunning, TEXT("...and does not stop to fight when the hero hits him"));
		const FVector Ahead = (GM()->GetRobberyGetaway() - Runner->GetActorLocation()).GetSafeNormal2D();
		if (!PlaceProbeHero(Runner->GetActorLocation() - Ahead * 500.f, 250.f)) { TeleportHero(Runner->GetActorLocation() - Ahead * 500.f); }
		if (H->GetController()) { H->GetController()->SetControlRotation(FRotator(-10.f, Ahead.Rotation().Yaw, 0.f)); }
	});
	Add(TEXT("Robbery: picture"), 0.6f, [this]()
	{
		if (GM() && GM()->GetRobberyBagman()) { Shot(TEXT("58_robbery_run")); }
	});
	Add(TEXT("Robbery: the getaway"), 0.6f, [this]()
	{
		APWEnemyCharacter* Runner = GM() ? GM()->GetRobberyBagman() : nullptr;
		if (!Runner || SavedA <= 0.f) { return; }
		SavedInt = GM()->GetEventsCompleted();
		Runner->SetActorLocation(GM()->GetRobberyGetaway() + FVector(0.f, 0.f, 120.f), false, nullptr, ETeleportType::TeleportPhysics);
	});
	Add(TEXT("Robbery: got away"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM() || SavedA <= 0.f) { return; }
		SavedC = GM()->GetRobberiesFoiled();
		const bool bEscaped = !GM()->IsRobbery() && !GM()->GetRobberyBagman() && GM()->GetEventsCompleted() == SavedInt;
		Check(bEscaped, TEXT("a bagman who reaches his getaway is gone, and there is no bonus"));
		// Again, and this time he does not make it.
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		SavedB = static_cast<float>(PS->GetInfluence());
		bool bAgain = false;
		for (int32 Try = 0; Try < 4 && !bAgain; ++Try) { bAgain = GM()->StartRobberyEvent(); }
		APWEnemyCharacter* Runner = bAgain ? GM()->GetRobberyBagman() : nullptr;
		if (!Runner) { Note(TEXT("no second robbery could be placed: the foiled case is not checked")); SavedA = 0.f; return; }
		for (int32 i = 0; i < 40 && !Runner->IsDead(); ++i) { UPWCombatLibrary::ApplyDamage(H, Runner, 100000.f); }
	});
	Add(TEXT("Robbery: foiled"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		if (SavedA > 0.f)
		{
			const bool bFoiled = !GM()->IsRobbery() && GM()->GetRobberiesFoiled() == SavedC + 1 && GM()->GetEventsCompleted() == SavedInt + 1 && PS->GetInfluence() > SavedB;
			Check(bFoiled, FString::Printf(TEXT("dropping the bagman foils the robbery and pays out (+%d influence)"), PS->GetInfluence() - FMath::RoundToInt(SavedB)));
			const bool bBadge = PS->HasBadge(16) && PS->GetRobberiesFoiled() >= 1;
			Check(bBadge, FString::Printf(TEXT("foiling a robbery earns the %s badge (%d foiled)"), *APWPlayerState::GetBadgeName(16), PS->GetRobberiesFoiled()));
		}
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		H->ClearDamageResistance();
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		RefillHero();
	});
	Add(TEXT("Defensive inspirations"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		H->ClearDamageResistance();
		while (PS->GetInspirations().Num() > 0 && PS->ConsumeInspiration(PS->GetInspirations()[0])) {}
		const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 600.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* Foe = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Foe) { return; }
		Foe->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		Foe->FinishSpawning(At);
		const float HitBefore = UPWCombatLibrary::GetHitChance(Foe, H);
		const bool bGotLuck = PS->AddInspiration(EPWInspiration::LuckyBreak);
		const bool bUsedLuck = bGotLuck && PS->UseInspiration(PS->GetInspirations().Num() - 1);
		const float HitAfter = UPWCombatLibrary::GetHitChance(Foe, H);
		const bool bDodging = bUsedLuck && FMath::IsNearlyEqual(HitBefore - HitAfter, 0.25f, 0.01f) && H->GetDodgeRemaining() > 25.f;
		Check(bDodging, FString::Printf(TEXT("Lucky Break makes villains miss more (their chance to hit: %.0f%% -> %.0f%%)"), HitBefore * 100.f, HitAfter * 100.f));
		H->ClearDodge();
		float HealthBefore = H->GetHealth();
		UPWCombatLibrary::ApplyDamage(Foe, H, 20.f);
		const float Plain = HealthBefore - H->GetHealth();
		RefillHero();
		const bool bGotHide = PS->AddInspiration(EPWInspiration::IronHide);
		const bool bUsedHide = bGotHide && PS->UseInspiration(PS->GetInspirations().Num() - 1);
		HealthBefore = H->GetHealth();
		UPWCombatLibrary::ApplyDamage(Foe, H, 20.f);
		const float Taken = HealthBefore - H->GetHealth();
		const bool bTough = bUsedHide && FMath::IsNearlyEqual(H->GetTimedResistance(), 0.25f, 0.001f) && Plain > 1.f && FMath::IsNearlyEqual(Taken / Plain, 0.75f, 0.02f);
		Check(bTough, FString::Printf(TEXT("Iron Hide cuts damage taken by a quarter (the same hit did %.1f before and %.1f after)"), Plain, Taken));
		// A stronger barrier is not swapped for the weaker inspiration.
		H->AddDamageResistance(0.6f, 15.f);
		PS->AddInspiration(EPWInspiration::IronHide);
		const int32 Held = PS->GetInspirations().Num();
		const bool bRefused = !PS->UseInspiration(Held - 1) && PS->GetInspirations().Num() == Held && FMath::IsNearlyEqual(H->GetTimedResistance(), 0.6f, 0.001f);
		Check(bRefused, TEXT("Iron Hide is kept, not wasted, while a stronger barrier is up"));
		H->ClearDamageResistance();
		H->ClearDodge();
		PS->ConsumeInspiration(EPWInspiration::IronHide);
		Foe->Destroy();
		RefillHero();
	});
	Add(TEXT("Costumes"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const int32 Num = APWPlayerState::GetNumCostumes();
		if (Num < 2 || !H->GetMesh() || !H->GetMesh()->GetSkeletalMeshAsset())
		{
			Note(TEXT("no extra costumes set up (or placeholder hero): not checked"));
			return;
		}
		USkeletalMesh* Standard = H->GetMesh()->GetSkeletalMeshAsset();
		const UClass* AnimBefore = H->GetMesh()->GetAnimInstance() ? H->GetMesh()->GetAnimInstance()->GetClass() : nullptr;
		PS->SetCostume(1);
		USkeletalMesh* Worn = H->GetMesh()->GetSkeletalMeshAsset();
		const bool bChanged = Worn && Worn != Standard && PS->GetCostume() == 1;
		Check(bChanged, FString::Printf(TEXT("the hero can put on another costume (%s, %d to choose from)"), *APWPlayerState::GetCostumeName(1), Num));
		const UClass* AnimAfter = H->GetMesh()->GetAnimInstance() ? H->GetMesh()->GetAnimInstance()->GetClass() : nullptr;
		const bool bAnimKept = AnimBefore && AnimAfter == AnimBefore;
		Check(bAnimKept, TEXT("the costume keeps the hero's animation"));
		Note(TEXT("saving is off during the self-test: that the costume survives a restart is not checked here"));
		H->SetInfoScreenOpen(true);
	});
	Add(TEXT("Costumes: picture"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || APWPlayerState::GetNumCostumes() < 2) { return; }
		Shot(TEXT("56_costume_screen"));
	});
	Add(TEXT("Costumes: picture of the hero"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || APWPlayerState::GetNumCostumes() < 2) { return; }
		H->SetInfoScreenOpen(false); // (a picture is taken on the next frame, so the screen is closed here, not in the step before)
		Shot(TEXT("57_costume_worn"));
	});
	Add(TEXT("Costumes: back to standard"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || APWPlayerState::GetNumCostumes() < 2) { return; }
		H->SetInfoScreenOpen(false);
		PS->SetCostume(APWPlayerState::GetNumCostumes()); // past the end: clamps to the last
		const bool bClamped = PS->GetCostume() == APWPlayerState::GetNumCostumes() - 1;
		PS->SetCostume(0);
		const bool bBack = H->GetMesh()->GetSkeletalMeshAsset() == UPWAssetSettings::Get()->Player.Mesh.LoadSynchronous();
		Check(bClamped && bBack, TEXT("the standard costume can be put back on"));
	});
	Add(TEXT("Power sets"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		PS->AddInfluence(100000);
		const int32 Known = PS->GetPowers().Num();
		const TSubclassOf<UPWGameplayAbility> OldFirst = PS->GetPowers()[0];
		const bool bPsi = PS->GetPowerSet() == 0 && OldFirst == UPWAbility_MindBolt::StaticClass();
		Check(bPsi, TEXT("a hero starts with the Psionics set"));
		PS->BuyEnhancement(OldFirst, EPWEnhancement::Damage);
		int32 Slotted = 0;
		for (int32 i = 0; i < APWPlayerState::NumStarterPowers; ++i) { Slotted += PS->GetEnhancements(PS->GetPowers()[i]).Num(); }
		const int32 Free = PS->GetFreeEnhancements();
		const bool bSwapped = PS->SetPowerSet(1) && PS->GetPowerSet() == 1 && PS->GetPowers().Num() == Known
			&& PS->GetPowers()[0] == UPWAbility_EmberDart::StaticClass() && PS->GetPowers()[1] == UPWAbility_SearingLance::StaticClass() && PS->GetPowers()[2] == UPWAbility_Flashfire::StaticClass();
		Check(bSwapped, TEXT("changing to the Cinder set swaps the three starting powers and keeps the rest"));
		const bool bAbilities = H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UPWAbility_Flashfire::StaticClass()) && !H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UPWAbility_KineticBurst::StaticClass());
		Check(bAbilities, TEXT("the hero can use the new powers and no longer has the old ones"));
		const bool bRefund = PS->GetFreeEnhancements() == Free + Slotted && PS->GetEnhancements(OldFirst).Num() == 0;
		Check(bRefund, FString::Printf(TEXT("enhancements in the old powers come back as free ones (%d)"), Slotted));
		// A villain next to the hero, and fire in every direction.
		const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 350.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::Boss, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		Victim = V;
		RefillHero();
		H->BreakFree(10.f);
		H->AddDamageResistance(1.f, 8.f);
		SavedA = V->GetHealth();
		const bool bUsed = H->TryActivatePower(UPWAbility_Flashfire::StaticClass());
		Check(bUsed, TEXT("Flashfire can be used"));
		H->SetInfoScreenOpen(true);
		Shot(TEXT("55_power_sets"));
	});
	Add(TEXT("Power sets: burning"), 1.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = Victim.Get();
		if (!H || !V) { return; }
		H->SetInfoScreenOpen(false);
		const bool bBurning = V->IsBurning() && V->GetHealth() < SavedA;
		if (bBurning && APWPowerVisual::HasEffect(TEXT("OnFire"))) { Check(V->HasBurnEffect(), TEXT("A burning villain is visibly on fire")); }
		Check(bBurning, FString::Printf(TEXT("Flashfire hurts a villain next to the hero and sets it alight (%.0f -> %.0f)"), SavedA, V->GetHealth()));
		const bool bStayed = FVector::Dist2D(V->GetActorLocation(), H->GetActorLocation()) < 900.f;
		Check(bStayed, TEXT("Flashfire does not knock villains back"));
		SavedB = V->GetHealth();
	});
	Add(TEXT("Power sets: back to Psionics"), 2.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (APWEnemyCharacter* V = Victim.Get())
		{
			const bool bTicked = V->GetHealth() < SavedB - 0.5f;
			Check(bTicked, FString::Printf(TEXT("a burning villain keeps losing health (%.0f -> %.0f)"), SavedB, V->GetHealth()));
			V->Destroy();
		}
		const bool bBack = PS->SetPowerSet(0) && PS->GetPowerSet() == 0 && PS->GetPowers()[0] == UPWAbility_MindBolt::StaticClass()
			&& H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UPWAbility_KineticBurst::StaticClass()) && !H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UPWAbility_Flashfire::StaticClass());
		Check(bBack, TEXT("changing back restores the Psionics powers"));
		H->ClearDamageResistance();
		H->BreakFree(10.f);
		RefillHero();
	});
	// --- Talking: the close-up comes, keeps villains off, and goes again for every good reason. ---
	static auto MeetContact = [](UPWSelfTestSubsystem* Test) -> APWContactNPC*
	{
		APWPlayerCharacter* H = Test->Hero();
		TActorIterator<APWContactNPC> Contact(Test->GetWorld());
		if (!H || !Contact) { return nullptr; }
		for (TActorIterator<APWEnemyCharacter> It(Test->GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		Test->TeleportHero(Contact->GetActorLocation() - Contact->GetHomeForward() * 190.f); // behind them
		H->GetCharacterMovement()->StopMovementImmediately();
		Test->RefillHero();
		return *Contact;
	};
	Add(TEXT("Talking: walk up"), 0.8f, [this]() { if (GM()) { GM()->CancelEvents(); } MeetContact(this); });
	Add(TEXT("Talking: the close-up"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWContactNPC* Contact = MeetContact(this);
		APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
		if (!Contact || !PC) { return; }
		Contact->Face(H);
		H->StartTalk(Contact, TEXT("Tester"), TEXT("This is how a close-up looks when somebody has quite a lot to say about the state of the city."));
		Check(H->IsTalking() && PC->GetViewTarget() == H->GetTalkCamera() && H->GetNoticeScale() == 0.f, TEXT("talking to a contact brings up a close-up, and villains leave the hero be meanwhile"));
	});
	Add(TEXT("Talking: picture"), 1.6f, [this]() { Shot(TEXT("56_talking")); });
	Add(TEXT("Talking: the face"), 0.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
		if (!Contact || !PC || !H->GetTalkCamera()) { return; }
		const float Turned = FVector::DotProduct(Contact->GetActorForwardVector(), (H->GetActorLocation() - Contact->GetActorLocation()).GetSafeNormal2D());
		FVector2D OnScreen;
		int32 W = 1, HH = 1;
		PC->GetViewportSize(W, HH);
		const bool bSeen = PC->ProjectWorldLocationToScreen(Contact->GetBodyMesh()->GetBoneLocation(TEXT("head")), OnScreen) && OnScreen.X > W * 0.25f && OnScreen.X < W * 0.75f && OnScreen.Y > HH * 0.1f && OnScreen.Y < HH * 0.75f;
		Check(Turned > 0.95f && bSeen, FString::Printf(TEXT("the contact turns to the hero (%.2f) and their face is in the picture (%.0f%%, %.0f%%)"), Turned, OnScreen.X * 100.f / W, OnScreen.Y * 100.f / HH));
		H->OnInteractForTest();
		Check(!H->IsTalking() && PC->GetViewTarget() == H, TEXT("the talk key ends the close-up and gives the view back"));
		H->StartTalk(*Contact, TEXT("Tester"), TEXT("Once more."));
		const bool bAgain = H->IsTalking();
		H->PressPowerKey(0);
		Check(bAgain && !H->IsTalking(), TEXT("using a power ends it too"));
		H->StartTalk(*Contact, TEXT("Tester"), TEXT("And again."));
		if (APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), FTransform(H->GetActorLocation() + H->GetActorRightVector() * 350.f), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, 1, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(FTransform(H->GetActorLocation() + H->GetActorRightVector() * 350.f));
			V->Stun(5.f);
			Victim = V;
		}
	});
	Add(TEXT("Talking: a villain comes"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		TActorIterator<APWContactNPC> Contact(GetWorld());
		if (!H || !Contact) { return; }
		const bool bEnded = !H->IsTalking();
		H->StartTalk(*Contact, TEXT("Tester"), TEXT("Not now."));
		Check(bEnded && !H->IsTalking(), TEXT("a villain close by ends it, and it does not start with one there"));
		if (Victim.IsValid()) { Victim->Destroy(); }

		// Gangs of more than one body, and a crowd in more than one outfit.
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		FString Wrong;
		for (int32 i = 0; i < Settings->VillainLooks.Num(); ++i)
		{
			const FString Kind = Settings->VillainLooks[i].Kind.ToString();
			if (Settings->VillainLooks[i].Visual.Mesh.IsNull() || !Settings->VillainLooks[i].Visual.Mesh.LoadSynchronous()) { continue; } // the pack is not installed
			const EPWFaction Side = APWEnemyCharacter::FactionOfKind(Kind);
			const EPWEnemyRank Rank = Kind.EndsWith(TEXT("Ranged")) ? EPWEnemyRank::RangedMinion : Kind.EndsWith(TEXT("Lieutenant")) ? EPWEnemyRank::Lieutenant : Kind.EndsWith(TEXT("Siege")) ? EPWEnemyRank::Siege : Kind.EndsWith(TEXT("Boss")) ? EPWEnemyRank::Boss : EPWEnemyRank::MeleeMinion;
			float Health[2] = { 0.f, 0.f };
			for (int32 k = 0; k < 2; ++k)
			{
				APWEnemyCharacter::VillainLookOverride = k ? i : -1;
				const FTransform T(H->GetActorLocation() + FVector(0.f, 0.f, 3000.f));
				APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (!V) { continue; }
				V->SetupEnemy(Rank, 5, nullptr, FText::GetEmpty(), Side);
				V->FinishSpawning(T);
				Health[k] = V->GetMaxHealth();
				if (k && (V->GetVillainLook() != i || V->GetMesh()->GetSkeletalMeshAsset() != Settings->VillainLooks[i].Visual.Mesh.Get() || V->GetNumSimpleAttacks() == 0 || V->GetNumSimpleHits() < FMath::Min(4, Settings->VillainLooks[i].Visual.HitAnims.Num()) || V->GetNumSimpleDeaths() < FMath::Min(2, Settings->VillainLooks[i].Visual.DeathAnims.Num()))) { Wrong += Settings->VillainLooks[i].Name + TEXT(" "); }
				V->Destroy();
			}
			// (A body may be written down as tougher or frailer than the usual one: then it is exactly that much.)
			if (!FMath::IsNearlyEqual(Health[0] * Settings->VillainLooks[i].Health, Health[1], 0.5f)) { Wrong += Settings->VillainLooks[i].Name + TEXT("(health) "); }
		}
		APWEnemyCharacter::VillainLookOverride = -2;
		Check(Wrong.IsEmpty(), FString::Printf(TEXT("the %d extra villain bodies have their model, attacks, flinches and falls, and fight like the usual ones (wrong: %s)"), Settings->VillainLooks.Num(), Wrong.IsEmpty() ? TEXT("none") : *Wrong));
		// The First Nation: a faction of bodies built from separate pieces. With or without its character pack, an archer and an axe come.
		{
			const TArray<APWEnemyCharacter*> Two = GM() ? GM()->SpawnNationPair(H->GetActorLocation() + FVector(600.f, 0.f, 3000.f), 3) : TArray<APWEnemyCharacter*>();
			bool bRight = Two.Num() == 2;
			FString Seen;
			for (APWEnemyCharacter* V : Two)
			{
				bRight &= V->GetFaction() == EPWFaction::FirstNation && V->GetTeamId() != H->GetTeamId() && V->GetMaxHealth() > 0.f;
				Seen += FString::Printf(TEXT("%s (reach %.0f) "), *V->GetCharacterName().ToString(), V->GetAttackRange());
			}
			bRight &= Two.Num() == 2 && Two[0]->GetRank() == EPWEnemyRank::RangedMinion && Two[1]->GetRank() == EPWEnemyRank::MeleeMinion && Two[0]->GetAttackRange() > Two[1]->GetAttackRange() * 3.f;
			for (APWEnemyCharacter* V : Two) { V->Destroy(); }
			Check(bRight, FString::Printf(TEXT("the First Nation sends an archer who keeps her distance and an axe who closes in: %s"), *Seen));
			int32 Bodies = 0, Built = 0;
			for (const FPWVillainLook& Look : Settings->VillainLooks)
			{
				if (!Look.Kind.ToString().StartsWith(TEXT("FirstNation"))) { continue; }
				++Bodies;
				const bool bWhole = Look.Visual.Parts.Num() == 0 && !Look.Visual.Mesh.IsNull() && !Look.Visual.AttackAnim.IsNull();
				Built += ((bWhole || (Look.Visual.Parts.Num() >= 4 && Look.Visual.Attachments.Num() >= 1 && Look.Visual.Colors.Num() >= 3)) && Look.HalfHeight > 0.f) ? 1 : 0;
			}
			Check(Bodies >= 2 && Built == Bodies, FString::Printf(TEXT("the First Nation has %d bodies written down, each either of separate pieces with a weapon in hand and colours of its own, or one whole body with its own attack (%d are)"), Bodies, Built));
		}
		TSet<FString> Names;
		for (const FPWCostume& Look : Settings->CityLife.People) { Names.Add(Look.Name); }
		Check(Names.Num() == Settings->CityLife.People.Num() && Names.Num() >= 12, FString::Printf(TEXT("the people on the sidewalks have %d different outfits"), Names.Num()));
	});
	// --- The Arclight set: every power does what it says, and its own level-up powers come and go with it. ---
	static FVector ArcWay(1.f, 0.f, 0.f);
	static TWeakObjectPtr<APWEnemyCharacter> ArcOther;
	static auto ArcVillain = [](UWorld* World, APWPlayerCharacter* H, const FVector& Where) -> APWEnemyCharacter*
	{
		const FTransform At((H->GetActorLocation() - Where).GetSafeNormal2D().Rotation(), Where + FVector(0.f, 0.f, 20.f));
		APWEnemyCharacter* V = World->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return nullptr; }
		V->SetupEnemy(EPWEnemyRank::Boss, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		V->Stun(30.f);
		return V;
	};
	// A fresh pair of villains: one in front at Ahead, the other at Other from the hero (along the open way, and across it).
	static auto ArcSet = [](UPWSelfTestSubsystem* Test, APWPlayerCharacter* H, float Ahead, const FVector2D& Other)
	{
		UWorld* World = Test->GetWorld();
		for (TActorIterator<APWEnemyCharacter> It(World); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		const FVector Across(-ArcWay.Y, ArcWay.X, 0.f);
		Test->Victim = ArcVillain(World, H, H->GetActorLocation() + ArcWay * Ahead);
		ArcOther = ArcVillain(World, H, H->GetActorLocation() + ArcWay * Other.X + Across * Other.Y);
		Test->RefillHero();
		H->BreakFree(0.f);
		H->SetCurrentTarget(Test->Victim.Get());
		for (int32 i = 0; i < 2; ++i)
		{
			for (const TSubclassOf<UPWGameplayAbility>& Power : i ? APWPlayerState::GetSetPicks(2) : APWPlayerState::GetStarterPowers(2)) { H->StartCooldown(Power, 0.f); }
		}
	};
	Add(TEXT("Arclight"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		GM()->CancelEvents();
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		float Best = 0.f;
		for (int32 i = 0; i < 16; ++i)
		{
			const FVector Dir = FRotator(0.f, i * 22.5f, 0.f).Vector();
			FHitResult Hit;
			const bool bHit = GetWorld()->SweepSingleByObjectType(Hit, H->GetActorLocation() + FVector(0.f, 0.f, 40.f), H->GetActorLocation() + FVector(0.f, 0.f, 40.f) + Dir * 2500.f, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(60.f));
			const float Open = bHit ? Hit.Distance : 2500.f;
			if (Open > Best) { Best = Open; ArcWay = Dir; }
		}
		PS->AddInfluence(100000);
		UPWCombatLibrary::KnockRollOverride = 0.f;
		H->AddDamageResistance(1.f, 60.f);
		const TArray<FString> Missing = APWEnergyFX::GetMissing();
		Check(Missing.IsEmpty(), FString::Printf(TEXT("All the shapes and glows of the energy powers are there (missing: %s)"), Missing.IsEmpty() ? TEXT("none") : *FString::Join(Missing, TEXT(" "))));
		const bool bSet = PS->SetPowerSet(2) && PS->GetPowerSet() == 2 && APWPlayerState::GetPowerSetName(2) == TEXT("Arclight") && PS->GetPowers()[0] == UPWAbility_ArcBolt::StaticClass() && PS->GetPowers()[1] == UPWAbility_ArcCannon::StaticClass() && PS->GetPowers()[2] == UPWAbility_Starburst::StaticClass();
		Check(bSet, TEXT("changing to the Arclight set gives its three starting powers"));
		for (const TSubclassOf<UPWGameplayAbility>& Pick : APWPlayerState::GetSetPicks(2)) { H->GrantAbility(Pick); }
		ArcSet(this, H, 700.f, FVector2D(-600.f, 0.f));
		Note(FString::Printf(TEXT("Arclight: %.0f m of open street that way"), Best / 100.f));
	});
	Add(TEXT("Arclight: bolt"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		SavedA = Victim->GetHealth();
		SavedLoc = Victim->GetActorLocation();
		SavedInt = APWEnergyFX::GetNumPlayed();
		Check(H->TryActivatePower(UPWAbility_ArcBolt::StaticClass()), TEXT("Arc Bolt can be used"));
	});
	Add(TEXT("Arclight: bolt lands"), 0.9f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(Victim->GetHealth() < SavedA && FVector::Dist2D(Victim->GetActorLocation(), SavedLoc) > 60.f, FString::Printf(TEXT("Arc Bolt hurts its target and can knock it over (%.0f -> %.0f, moved %.1f m)"), SavedA, Victim->GetHealth(), FVector::Dist2D(Victim->GetActorLocation(), SavedLoc) / 100.f));
		Check(APWEnergyFX::GetNumPlayed() >= SavedInt + 3, FString::Printf(TEXT("the shot shows its flash, its bolt and its burst (%d effects)"), APWEnergyFX::GetNumPlayed() - SavedInt));
		SavedB = SavedA - Victim->GetHealth();
		ArcSet(this, H, 700.f, FVector2D(-600.f, 0.f));
		SavedA = Victim->GetHealth();
		SavedLoc = Victim->GetActorLocation();
		Check(H->TryActivatePower(UPWAbility_ArcCannon::StaticClass()), TEXT("Arc Cannon can be used"));
	});
	Add(TEXT("Arclight: cannon lands"), 1.1f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid() || !ArcOther.IsValid()) { return; }
		const float Moved = FVector::Dist2D(Victim->GetActorLocation(), H->GetActorLocation()) - FVector::Dist2D(SavedLoc, H->GetActorLocation());
		Check(SavedA - Victim->GetHealth() > 2.f * SavedB && Moved > 150.f, FString::Printf(TEXT("Arc Cannon hits much harder and sends its target flying (%.0f damage, %.1f m back)"), SavedA - Victim->GetHealth(), Moved / 100.f));
		ArcSet(this, H, 800.f, FVector2D(1000.f, 220.f));
		SavedA = Victim->GetHealth();
		SavedB = ArcOther.IsValid() ? ArcOther->GetHealth() : 0.f;
		Check(H->TryActivatePower(UPWAbility_Starburst::StaticClass()), TEXT("Starburst can be used"));
	});
	Add(TEXT("Arclight: starburst lands"), 1.1f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid() || !ArcOther.IsValid()) { return; }
		Check(Victim->GetHealth() < SavedA && ArcOther->GetHealth() < SavedB, FString::Printf(TEXT("Starburst hurts its target and the villain next to it (%.0f -> %.0f, %.0f -> %.0f)"), SavedA, Victim->GetHealth(), SavedB, ArcOther->GetHealth()));
		ArcSet(this, H, 600.f, FVector2D(-600.f, 0.f));
		SavedA = Victim->GetHealth();
		SavedB = ArcOther.IsValid() ? ArcOther->GetHealth() : 0.f;
		const bool bUsed = H->TryActivatePower(UPWAbility_ArcWave::StaticClass());
		Check(bUsed && ArcOther.IsValid() && Victim->GetHealth() < SavedA && ArcOther->GetHealth() == SavedB, TEXT("Arc Wave hurts the villain in front of the hero and not the one behind"));
	});
	Add(TEXT("Arclight: longshot charges"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		ArcSet(this, H, 900.f, FVector2D(-600.f, 0.f));
		SavedA = Victim->GetHealth();
		const bool bUsed = H->TryActivatePower(UPWAbility_Longshot::StaticClass());
		const bool bOther = H->TryActivatePower(UPWAbility_ArcBolt::StaticClass());
		Check(bUsed && H->IsCharging() && !bOther && Victim->GetHealth() == SavedA, TEXT("Longshot gathers first, and no other power can be used meanwhile"));
	});
	Add(TEXT("Arclight: longshot lands"), 1.9f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(!H->IsCharging() && SavedA - Victim->GetHealth() > 100.f, FString::Printf(TEXT("Longshot is the strongest single blow (%.0f damage)"), SavedA - Victim->GetHealth()));
		ArcSet(this, H, 900.f, FVector2D(-600.f, 0.f));
		SavedA = Victim->GetHealth();
		H->TryActivatePower(UPWAbility_Longshot::StaticClass());
	});
	Add(TEXT("Arclight: interrupted"), 0.4f, [this]() { if (APWPlayerCharacter* H = Hero()) { H->Stun(0.5f); } });
	Add(TEXT("Arclight: interrupted, after"), 2.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid()) { return; }
		Check(!H->IsCharging() && Victim->GetHealth() == SavedA && !H->IsPowerActive(UPWAbility_Longshot::StaticClass()), TEXT("a stunned hero loses the shot, and can use powers again afterwards"));
		ArcSet(this, H, 350.f, FVector2D(-350.f, 0.f));
		SavedA = Victim->GetHealth();
		SavedB = ArcOther.IsValid() ? ArcOther->GetHealth() : 0.f;
		SavedInt = PWFeel::GetNumCracks();
		Check(H->TryActivatePower(UPWAbility_Daybreak::StaticClass()) && H->IsCharging(), TEXT("Daybreak gathers light round the hero"));
	});
	Add(TEXT("Arclight: daybreak"), 1.25f, [this]() { Shot(TEXT("55_daybreak")); });
	Add(TEXT("Arclight: daybreak, after"), 0.7f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !Victim.IsValid() || !ArcOther.IsValid()) { return; }
		const float Near = FMath::Min(FVector::Dist2D(Victim->GetActorLocation(), H->GetActorLocation()), FVector::Dist2D(ArcOther->GetActorLocation(), H->GetActorLocation()));
		Check(Victim->GetHealth() < SavedA && ArcOther->GetHealth() < SavedB && Near > 450.f, FString::Printf(TEXT("Daybreak hurts everyone round the hero and throws them back (the nearest is now %.1f m away)"), Near / 100.f));
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }

		// Level-ups: the set's own powers are offered in order, first in the list, and go away again with the set.
		H->ForgetPowers(APWPlayerState::GetSetPicks(2));
		const int32 Known = PS->GetPowers().Num(), Waiting = PS->GetUnspentPicks();
		if (PS->GetPickedPowerCount() >= 3 && PS->Respec())
		{
			bool bInOrder = true;
			int32 Offered = 0;
			for (const TSubclassOf<UPWGameplayAbility>& Pick : APWPlayerState::GetSetPicks(2))
			{
				if (!PS->GetNextSetPick()) { continue; } // (the last one waits for level 8)
				bInOrder &= PS->GetNextSetPick() == Pick && PS->GetPendingChoices().Num() > 1 && PS->GetPendingChoices()[0] == Pick;
				PS->ChoosePower(0);
				++Offered;
			}
			Check(bInOrder && Offered == (H->GetCharacterLevel() >= 8 ? 3 : 2) && PS->GetNumSetPicks() == Offered, FString::Printf(TEXT("level-ups offer the set's other powers first, in order (%d of 3 at level %d)"), Offered, H->GetCharacterLevel()));
			const int32 Unspent = PS->GetUnspentPicks();
			bool bGone = PS->SetPowerSet(0) && PS->GetNumSetPicks() == 0 && PS->GetUnspentPicks() == Unspent + Offered;
			for (const TSubclassOf<UPWGameplayAbility>& Pick : APWPlayerState::GetSetPicks(2))
			{
				bGone &= !PS->GetPowers().Contains(Pick) && !PS->GetPendingChoices().Contains(Pick) && !H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(Pick);
			}
			Check(bGone, TEXT("changing the set hands those powers back as new picks"));
			int32 Guard = 0;
			while (PS->GetPendingChoices().Num() > 0 && Guard++ < 40) { PS->ChoosePower(0); }
			Check(PS->GetPowers().Num() == Known + Waiting && PS->GetUnspentPicks() == 0, FString::Printf(TEXT("and the hero ends up with as many powers as before (%d, from %d and %d picks not yet made)"), PS->GetPowers().Num(), Known, Waiting));
		}
		else
		{
			Note(TEXT("too few picked powers: the Arclight level-up offers were not checked"));
			PS->SetPowerSet(0);
		}
		UPWCombatLibrary::KnockRollOverride = -1.f;
		H->ClearDamageResistance();
		H->BreakFree(10.f);
		RefillHero();
	});
	Add(TEXT("Mind Veil"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->GrantAbility(UPWAbility_MindVeil::StaticClass());
		RefillHero();
		H->BreakFree(12.f);
		H->ClearDamageResistance();
		// A lone villain 9 m off, in plain view: well inside its normal 16 m sight, outside the veil's 4.8 m.
		FVector Spot = FVector::ZeroVector;
		for (const FVector& Dir : { H->GetActorForwardVector(), -H->GetActorForwardVector(), H->GetActorRightVector(), -H->GetActorRightVector() })
		{
			const FVector Candidate = H->GetActorLocation() + Dir * 900.f;
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, H->GetActorLocation(), Candidate, ECC_Visibility, FCollisionQueryParams(NAME_None, false, H))) { Spot = Candidate; break; }
		}
		if (Spot.IsZero()) { Note(TEXT("no open spot 9 m from the hero: Mind Veil not checked")); Victim = nullptr; return; }
		const FTransform At(FRotator::ZeroRotator, Spot + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::Lieutenant, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		if (!V->GetController()) { V->SpawnDefaultController(); }
		Victim = V;
		const bool bOn = H->TryActivatePower(UPWAbility_MindVeil::StaticClass()) && H->IsVeiled();
		Check(bOn, TEXT("Mind Veil toggles on"));
		Check(PWHasPsiStrokes(GetWorld(), EPWPsi::Veil), TEXT("Psychic FX: Veil draws without collision"));
		Shot(TEXT("54_mind_veil"));
	});
	Add(TEXT("Mind Veil: unnoticed"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = Victim.Get();
		if (!H || !V) { return; }
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(V->GetController());
		const bool bCalm = AI && AI->GetCombatTarget() == nullptr && H->IsVeiled();
		Check(bCalm, FString::Printf(TEXT("a villain %.0f m away does not notice the veiled hero"), FVector::Dist(V->GetActorLocation(), H->GetActorLocation()) / 100.f));
		SavedA = H->GetEndurance();
		H->TryActivatePower(UPWAbility_MindVeil::StaticClass()); // pressing it again switches it off
		const bool bOff = !H->IsVeiled() && !H->IsPowerActive(UPWAbility_MindVeil::StaticClass());
		Check(bOff, TEXT("pressing the power again drops the veil"));
	});
	Add(TEXT("Mind Veil: noticed without it"), 2.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = Victim.Get();
		if (!H || !V) { return; }
		const APWEnemyAIController* AI = Cast<APWEnemyAIController>(V->GetController());
		const bool bSeen = AI && AI->GetCombatTarget() == H;
		Check(bSeen, TEXT("without the veil the same villain notices the hero"));
		// Ambush: the first hit from the veil does half as much again and ends it.
		RefillHero();
		H->BreakFree(8.f);
		if (!H->TryActivatePower(UPWAbility_MindVeil::StaticClass())) { Note(TEXT("veil still recharging: switched on directly for the ambush check")); H->SetVeiled(true); }
		UPWCombatLibrary::CritRollOverride = 1.f;
		float Before = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(H, V, 4.f);
		const float Ambush = Before - V->GetHealth();
		const bool bEnded = !H->IsVeiled();
		Before = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(H, V, 4.f);
		const float Plain = Before - V->GetHealth();
		UPWCombatLibrary::CritRollOverride = -1.f;
		Check(bEnded, TEXT("attacking ends the veil"));
		const bool bAmbush = Plain > 0.f && FMath::IsNearlyEqual(Ambush, Plain * 1.5f, FMath::Max(0.3f, Plain * 0.03f));
		Check(bAmbush, FString::Printf(TEXT("the first hit from the veil is an ambush for half as much again (%.1f, then %.1f)"), Ambush, Plain));
	});
	Add(TEXT("Mind Veil: toggle ends"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		if (Victim.IsValid())
		{
			const bool bOff = !H->IsPowerActive(UPWAbility_MindVeil::StaticClass());
			Check(bOff, TEXT("the toggle switches itself off after the ambush"));
			Check(!PWHasPsiStrokes(GetWorld(), EPWPsi::Veil), TEXT("The veil effect clears after the ambush"));
			Victim->Destroy();
		}
		H->BreakFree(10.f);
		RefillHero();
	});
	Add(TEXT("Fight probe"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		if (!H || !PS || !Group || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		if (PS->GetArchetype() != 0) { PS->AddInfluence(100000); PS->SetArchetype(0); }
		PS->SetNotoriety(0);
		Group->SpawnGroup();
		ProbeGang = AliveMembers(Group).Num();
		if (ProbeGang == 0) { Note(TEXT("the street gang did not spawn: no fight probe")); return; }
		RefillHero();
		H->BreakFree(0.f);
		H->ClearResonance();
		const FVector Centre = Group->GetCentreSpot(88.f);
		if (!PlaceProbeHero(Centre, 1100.f)) { Note(TEXT("no open street in view of the gang: hero placed blind")); TeleportHero(Centre + (H->GetActorLocation() - Centre).GetSafeNormal2D() * 1100.f); }
		UPWCombatLibrary::bAlwaysHit = false; // real dice, real Resonance: this is how it plays
		UPWCombatLibrary::bResonance = true;
		ProbeOutcome = 0;
		ProbeStart = GetWorld()->GetTimeSeconds();
		GetWorld()->GetTimerManager().SetTimer(ProbeTimer, this, &UPWSelfTestSubsystem::ProbeTick, 0.25f, true);
	});
	Add(TEXT("Fight probe: result"), 45.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemySpawnGroup* Group = StreetGroup.Get();
		GetWorld()->GetTimerManager().ClearTimer(ProbeTimer);
		UPWCombatLibrary::bAlwaysHit = true;
		UPWCombatLibrary::bResonance = false;
		if (!H || !Group || ProbeGang == 0) { return; }
		const int32 Left = AliveMembers(Group).Num();
		if (ProbeOutcome == 1)
		{
			Note(FString::Printf(TEXT("BALANCE: level %d hero with the three starting powers beat a gang of %d at its level in %.0f s with %.0f%% health left"), H->GetCharacterLevel(), ProbeGang, ProbeEnd - ProbeStart, ProbeHealthLeft * 100.f));
		}
		else if (ProbeOutcome == 2)
		{
			Note(FString::Printf(TEXT("BALANCE: level %d hero with the three starting powers was beaten by a gang of %d after %.0f s"), H->GetCharacterLevel(), ProbeGang, ProbeEnd - ProbeStart));
		}
		else
		{
			Note(FString::Printf(TEXT("BALANCE: after 45 s the fight was still going: %d of %d villains left, hero at %.0f%% health"), Left, ProbeGang, 100.f * H->GetHealth() / FMath::Max(1.f, H->GetMaxHealth())));
		}
		Check(ProbeOutcome != 0 || Left < ProbeGang, TEXT("the three starting powers make progress against a street gang (somebody wins, or villains fall)"));
		for (APWEnemyCharacter* E : AliveMembers(Group)) { E->Destroy(); }
		H->ClearDamageResistance(); // (the protection given when the probe ended must not leak into later checks)
		H->BreakFree(20.f);
		AimTarget = nullptr;
		RefillHero();
	});
	Add(TEXT("Enhancement drops"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		auto Fell = [this, H](EPWEnemyRank Rank)
		{
			const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 400.f + FVector(0.f, 0.f, 40.f));
			APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
			if (!V) { return; }
			V->SetupEnemy(Rank, 1, nullptr, FText::GetEmpty(), EPWFaction::Scrap); // level 1: next to no XP, so no level-up muddies the count
			V->FinishSpawning(At);
			UPWCombatLibrary::ApplyDamage(H, V, 100000000.f);
		};
		const int32 Level = PS->GetHeroLevel();
		int32 Free = PS->GetFreeEnhancements();
		APWGameMode::EnhancementDropRollOverride = 0.f;
		Fell(EPWEnemyRank::MeleeMinion);
		const bool bDropped = PS->GetFreeEnhancements() == Free + 1 && PS->GetHeroLevel() == Level;
		Check(bDropped, FString::Printf(TEXT("a lucky defeat drops a free enhancement (%d -> %d)"), Free, PS->GetFreeEnhancements()));
		Free = PS->GetFreeEnhancements();
		APWGameMode::EnhancementDropRollOverride = 0.05f; // too high for a minion's 3%, low enough for a boss's 30%
		Fell(EPWEnemyRank::MeleeMinion);
		const bool bNone = PS->GetFreeEnhancements() == Free;
		Check(bNone, TEXT("most minions drop nothing"));
		Fell(EPWEnemyRank::Boss);
		const bool bBoss = PS->GetFreeEnhancements() == Free + 1;
		Check(bBoss, TEXT("a boss is far more likely to drop one"));
		APWGameMode::EnhancementDropRollOverride = 1.f;
		RefillHero();
	});
	Add(TEXT("Archetypes"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		PS->AddInfluence(100000);
		if (PS->GetArchetype() != 0) { PS->SetArchetype(0); }
		H->ClearResonance();
		const float Health0 = H->GetMaxHealth();
		const float Damage0 = H->GetDamageMultiplier();
		const float Cost0 = H->GetPowerCostScale(UPWAbility_MindBolt::StaticClass());
		const float Rech0 = H->GetPowerRechargeScale(UPWAbility_MindBolt::StaticClass());
		const int32 Purse = PS->GetInfluence();
		const bool bStriker = PS->SetArchetype(1) && FMath::IsNearlyEqual(H->GetMaxHealth(), Health0 * 0.85f, 1.f) && FMath::IsNearlyEqual(H->GetDamageMultiplier(), Damage0 * 1.15f, 0.001f);
		Check(bStriker,
			FString::Printf(TEXT("Striker: more damage, less health (%.0f -> %.0f health, x%.2f damage)"), Health0, H->GetMaxHealth(), H->GetDamageMultiplier() / Damage0));
		Check(PS->GetInfluence() == Purse - PS->GetArchetypeChangeCost() && PS->GetArchetypeChangeCost() > 0, TEXT("past level 1 a change of archetype costs influence"));
		const bool bBulwark = PS->SetArchetype(2) && FMath::IsNearlyEqual(H->GetMaxHealth(), Health0 * 1.30f, 1.f) && H->GetDamageResistance() >= 0.149f && H->GetHealth() <= H->GetMaxHealth();
		Check(bBulwark,
			FString::Printf(TEXT("Bulwark: more health and built-in resistance (%.0f health, %.0f%% resistance)"), H->GetMaxHealth(), H->GetDamageResistance() * 100.f));
		Check(PS->SetArchetype(3) && FMath::IsNearlyEqual(H->GetPowerCostScale(UPWAbility_MindBolt::StaticClass()), Cost0 * 0.8f, 0.001f) && FMath::IsNearlyEqual(H->GetPowerRechargeScale(UPWAbility_MindBolt::StaticClass()), Rech0 * 0.85f, 0.001f),
			TEXT("Warden: powers cost less endurance and recharge faster"));
		Check(!PS->SetArchetype(3), TEXT("choosing the archetype you already are does nothing"));
		H->SetInfoScreenOpen(true);
	});
	Add(TEXT("Archetypes: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("52_archetype")); }
	});
	Add(TEXT("Archetypes: back to Adept"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetInfoScreenOpen(false);
		PS->AddInfluence(-PS->GetInfluence());
		Check(!PS->SetArchetype(0) && PS->GetArchetype() == 3, TEXT("no influence, no change"));
		PS->AddInfluence(100000);
		PS->SetArchetype(0);
		Check(PS->GetArchetype() == 0 && FMath::IsNearlyEqual(H->GetInnateResistance(), 0.f, 0.001f) && FMath::IsNearlyEqual(H->GetInnateDamageScale(), 1.f, 0.001f), TEXT("back to Adept: the bonuses are gone"));
		PS->AddInfluence(-PS->GetInfluence());
		PS->AddInfluence(30000);
		RefillHero();
	});
	Add(TEXT("Archetype traits"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 300.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::Boss, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		V->Stun(30.f);
		PS->AddInfluence(100000);
		RefillHero();
		auto Hit = [H, V]() { const float Before = V->GetHealth(); UPWCombatLibrary::ApplyDamage(H, V, 10.f); return Before - V->GetHealth(); };

		// Striker: critical hits.
		PS->SetArchetype(1);
		UPWCombatLibrary::CritRollOverride = 1.f;
		const float Plain = Hit();
		UPWCombatLibrary::CritRollOverride = 0.f;
		const float Crit = Hit();
		Check(Plain > 0.f && FMath::IsNearlyEqual(Crit, Plain * 1.5f, Plain * 0.02f), FString::Printf(TEXT("Striker: a critical hit does half as much again (%.1f -> %.1f)"), Plain, Crit));
		PS->SetArchetype(0);
		const float NoCrit = Hit();
		Check(NoCrit < Crit * 0.8f, TEXT("other archetypes never land critical hits"));
		UPWCombatLibrary::CritRollOverride = -1.f;

		// Warden: longer holds.
		PS->SetArchetype(3);
		Check(FMath::IsNearlyEqual(H->GetControlDurationScale(), 1.25f, 0.001f), TEXT("Warden: holds, sleeps and confusion last 25% longer"));

		// Bulwark: a melee attacker takes a share back.
		PS->SetArchetype(2);
		RefillHero();
		H->ClearDamageResistance(); // protection left over from an earlier step would hide the hit
		Note(FString::Printf(TEXT("before the Bulwark hit: hero resistance %.2f, villain dead=%d, same team=%d"), H->GetDamageResistance(), V->IsDead() ? 1 : 0, V->GetTeamId() == H->GetTeamId() ? 1 : 0));
		const float HeroBefore = H->GetHealth();
		const float VillainBefore = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(V, H, 40.f);
		const float Taken = HeroBefore - H->GetHealth();
		const float Back = VillainBefore - V->GetHealth();
		Check(Taken > 1.f && FMath::IsNearlyEqual(Back, Taken * 0.2f, FMath::Max(0.5f, Taken * 0.03f)), FString::Printf(TEXT("Bulwark: a melee attacker takes 20%% of its hit back (%.1f dealt, %.1f back)"), Taken, Back));
		V->SetActorLocation(H->GetActorLocation() + H->GetActorForwardVector() * 1500.f + FVector(0.f, 0.f, 60.f), false, nullptr, ETeleportType::TeleportPhysics);
		const float FarBefore = V->GetHealth();
		UPWCombatLibrary::ApplyDamage(V, H, 40.f);
		Check(FMath::IsNearlyEqual(V->GetHealth(), FarBefore, 0.01f), TEXT("a ranged attacker takes nothing back"));

		PS->SetArchetype(0);
		PS->AddInfluence(-PS->GetInfluence());
		PS->AddInfluence(30000);
		RefillHero();
		V->Destroy();
	});
	Add(TEXT("Tips"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetEnhanceScreenOpen(false);
		H->SetJournalOpen(false);
		PS->ResetTips();
		H->ClearTip();
		PS->AddInfluence(500);
		APWPlayerCharacter::bTipsEnabled = true;
	});
	Add(TEXT("Tips: first"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const int32 Tip = H->GetCurrentTip();
		Check(Tip >= 0 && PS->HasSeenTip(Tip) && !APWPlayerState::GetTipText(Tip).IsEmpty(), FString::Printf(TEXT("a tip appears when it first applies (tip %d)"), Tip));
		Check(Tip != 0, TEXT("the welcome tip is only for a brand new hero"));
		SavedInt = Tip;
		Shot(TEXT("51_tip"));
	});
	Add(TEXT("Tips: next"), 0.6f, [this]()
	{
		if (Hero()) { Hero()->ClearTip(); }
	});
	Add(TEXT("Tips: once each"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const int32 Tip = H->GetCurrentTip();
		Check(Tip >= 0 && Tip != SavedInt, FString::Printf(TEXT("each tip shows once: the next one is different (tip %d, then %d)"), SavedInt, Tip));
		APWPlayerCharacter::bTipsEnabled = false;
		H->ClearTip();
	});
	Add(TEXT("Respec"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const int32 Picked = PS->GetPickedPowerCount();
		if (Picked == 0) { Note(TEXT("no picked powers: skipping the respec check")); return; }
		// An enhancement in a picked power, to see it come back.
		const TSubclassOf<UPWGameplayAbility> Last = PS->GetPowers().Last();
		if (PS->GetEnhancementCost(Last) > 0) { PS->AddFreeEnhancements(1); PS->BuyEnhancement(Last, EPWEnhancement::Recharge); }
		int32 Slotted = 0;
		for (int32 i = APWPlayerState::NumStarterPowers; i < PS->GetPowers().Num(); ++i) { Slotted += PS->GetEnhancements(PS->GetPowers()[i]).Num(); }
		if (H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()) == false && PS->GetPowers().Contains(UPWAbility_MindfireAura::StaticClass())) { RefillHero(); H->TryActivatePower(UPWAbility_MindfireAura::StaticClass()); }
		PS->AddInfluence(-PS->GetInfluence());
		Check(!PS->Respec() && PS->GetPickedPowerCount() == Picked, TEXT("a respec cannot be bought without the influence"));
		PS->AddInfluence(PS->GetRespecCost() + 50);
		const int32 Free = PS->GetFreeEnhancements();
		const int32 Unspent = PS->GetUnspentPicks();
		Check(PS->Respec() && PS->GetPowers().Num() == APWPlayerState::NumStarterPowers && PS->GetInfluence() == 50,
			FString::Printf(TEXT("a respec takes back the %d picked powers and costs its price"), Picked));
		Check(PS->GetUnspentPicks() == Unspent + Picked && PS->GetPendingChoices().Num() > 0, FString::Printf(TEXT("the picks are offered again (%d to make)"), PS->GetUnspentPicks()));
		Check(PS->GetFreeEnhancements() == Free + Slotted, FString::Printf(TEXT("enhancements in the forgotten powers come back as free ones (%d)"), Slotted));
		Check(!H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(Last) && !H->IsPowerActive(UPWAbility_MindfireAura::StaticClass()), TEXT("the hero no longer has the forgotten powers, and a toggle among them is off"));
		Check(H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(UPWAbility_MindBolt::StaticClass()) != nullptr && H->GetActiveTray() == 0, TEXT("the starting powers stay"));
		H->SetEnhanceScreenOpen(true);
		SavedInt = Picked;
	});
	Add(TEXT("Respec: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("50_respec")); }
	});
	Add(TEXT("Respec: choose again"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetEnhanceScreenOpen(false);
		PS->AddInfluence(20000); // the check above emptied the purse
		if (PS->GetPickedPowerCount() > 0 || PS->GetPendingChoices().Num() == 0) { return; }
		int32 Guard = 0;
		while (PS->GetPendingChoices().Num() > 0 && Guard++ < 40) { PS->ChoosePower(0); }
		Check(PS->GetPickedPowerCount() > 0 && PS->GetUnspentPicks() == 0 && H->GetAbilitySystemComponent()->FindAbilitySpecFromClass(PS->GetPowers().Last()) != nullptr,
			FString::Printf(TEXT("choosing again rebuilds the hero (%d powers picked, had %d)"), PS->GetPickedPowerCount(), SavedInt));
	});
	Add(TEXT("Accuracy enhancement"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		// A power that can miss and still has a free slot.
		TSubclassOf<UPWGameplayAbility> Power;
		for (const TSubclassOf<UPWGameplayAbility>& Known : PS->GetPowers())
		{
			if (Known && UPWGameplayAbility::HasScalableEffect(Known) && PS->GetEnhancementCost(Known) > 0) { Power = Known; break; }
		}
		if (!Power) { Note(TEXT("no power with a free slot: skipping the accuracy check")); return; }
		// A villain two levels above the hero: a plain shot hits 75% of the time.
		const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 600.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!V) { return; }
		V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel() + 2, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		V->BreakFree(0.f);
		H->SetAccuracyBonus(0.f);
		const float Plain = UPWCombatLibrary::GetHitChance(H, V);
		const float Had = PS->GetAccuracyBonus(Power);
		PS->AddFreeEnhancements(1);
		const bool bBought = PS->BuyEnhancement(Power, EPWEnhancement::Accuracy);
		Check(bBought && FMath::IsNearlyEqual(PS->GetAccuracyBonus(Power), Had + 0.10f, 0.001f),
			FString::Printf(TEXT("an Accuracy enhancement can be slotted (%s, +%.0f%%)"), *Power->GetDefaultObject<UPWGameplayAbility>()->PowerName.ToString(), PS->GetAccuracyBonus(Power) * 100.f));
		H->SetAccuracyBonus(H->GetPowerAccuracyBonus(Power));
		const float Sharp = UPWCombatLibrary::GetHitChance(H, V);
		Check(Sharp > Plain + 0.05f && Sharp <= 0.95f, FString::Printf(TEXT("the enhanced power hits a tougher villain more often (%.0f%% -> %.0f%%)"), Plain * 100.f, Sharp * 100.f));
		H->SetAccuracyBonus(0.f);
		H->SetEnhanceScreenOpen(true);
		V->Destroy();
	});
	Add(TEXT("Accuracy enhancement: picture"), 0.5f, [this]()
	{
		if (Hero()) { Shot(TEXT("47_accuracy")); }
	});
	Add(TEXT("Accuracy enhancement: close"), 0.4f, [this]()
	{
		if (Hero()) { Hero()->SetEnhanceScreenOpen(false); }
	});
	Add(TEXT("Keys: N opens enhancements"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetEnhanceScreenOpen(false); H->SetInfoScreenOpen(false); H->SetJournalOpen(false); H->SetMapOpen(false); PS->AddInfluence(60000);
		// These checks are about keys, not the fight: with villains about, the hero can be beaten half way through them.
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		if (GM()) { GM()->CancelEvents(); }
		RefillHero();
		H->AddDamageResistance(1.f, 45.f);
		PressKey(EKeys::N);
	});
	Add(TEXT("Keys: N opens enhancements (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsEnhanceScreenOpen(), TEXT("the N key opens the enhancement screen"));
	});
	Add(TEXT("Keys: 3 picks a power to enhance"), 0.5f, [this]()
	{
		PressKey(EKeys::Three);
	});
	Add(TEXT("Keys: F2 buys a recharge enhancement"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetPowers().Num() < 3) { SavedInt = -1; return; }
		Check(H->GetEnhanceSelection() == 2, FString::Printf(TEXT("the 3 key picks the third power on the enhancement screen (selection %d)"), H->GetEnhanceSelection() + 1));
		SavedInt = PS->GetEnhancements(PS->GetPowers()[2]).Num();
		if (SavedInt > 1) { Note(TEXT("the third power has fewer than two free slots: F2 and F4 not checked")); SavedInt = -1; return; }
		PressKey(EKeys::F2);
	});
	Add(TEXT("Keys: F2 buys a recharge enhancement (result)"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || SavedInt < 0) { return; }
		const TArray<EPWEnhancement>& Slots = PS->GetEnhancements(PS->GetPowers()[2]);
		const bool bBought = Slots.Num() == SavedInt + 1 && Slots.Last() == EPWEnhancement::Recharge;
		Check(bBought, FString::Printf(TEXT("the F2 key buys a recharge enhancement (%d -> %d slotted)"), SavedInt, Slots.Num()));
		PressKey(EKeys::F4);
	});
	Add(TEXT("Keys: F4 buys an accuracy enhancement (result)"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || SavedInt < 0) { return; }
		const TArray<EPWEnhancement>& Slots = PS->GetEnhancements(PS->GetPowers()[2]);
		const bool bBought = Slots.Num() == SavedInt + 2 && Slots.Last() == EPWEnhancement::Accuracy;
		Check(bBought, FString::Printf(TEXT("the F4 key buys an accuracy enhancement (%d slotted)"), Slots.Num()));
	});
	Add(TEXT("Keys: K arms the respec"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		SavedInt = PS->GetPickedPowerCount(); SavedA = PS->GetInfluence();
		PressKey(EKeys::K);
	});
	Add(TEXT("Keys: K arms the respec (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetPickedPowerCount() == SavedInt && PS->GetInfluence() == FMath::RoundToInt(SavedA), TEXT("one press of K only asks: nothing is spent yet"));
	});
	Add(TEXT("Keys: K again respecs"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::K);
	});
	Add(TEXT("Keys: K again respecs (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(SavedInt > 0 && PS->GetPickedPowerCount() == 0 && PS->GetPendingChoices().Num() > 0 && PS->GetInfluence() < FMath::RoundToInt(SavedA), FString::Printf(TEXT("a second press of K respecs (%d picks handed back)"), SavedInt));
	});
	Add(TEXT("Keys: N closes enhancements"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::N);
	});
	Add(TEXT("Keys: N closes enhancements (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(!H->IsEnhanceScreenOpen(), TEXT("the N key closes the screen again"));
	});
	Add(TEXT("Keys: F1 picks a power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::F1);
	});
	Add(TEXT("Keys: F1 picks a power (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetPickedPowerCount() == 1, TEXT("the F1 key picks the first offered power")); { int32 Guard = 0; while (PS->GetPendingChoices().Num() > 0 && Guard++ < 40) { PS->ChoosePower(0); } }
	});
	Add(TEXT("Keys: P opens hero info"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (PS->GetArchetype() != 0) { PS->SetArchetype(0); }
		PressKey(EKeys::P);
	});
	Add(TEXT("Keys: P opens hero info (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsInfoScreenOpen(), TEXT("the P key opens the hero info screen"));
	});
	Add(TEXT("Keys: I arms the archetype change"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::I);
	});
	Add(TEXT("Keys: I arms the archetype change (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetArchetype() == 0, TEXT("one press of I only asks (past level 1 it costs influence)"));
	});
	Add(TEXT("Keys: I again changes archetype"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::I);
	});
	Add(TEXT("Keys: I again changes archetype (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetArchetype() == 1, TEXT("a second press of I changes the archetype")); PS->SetArchetype(0);
	});
	Add(TEXT("Keys: P closes hero info"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::P);
	});
	Add(TEXT("Keys: P closes hero info (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(!H->IsInfoScreenOpen(), TEXT("the P key closes the hero info screen"));
	});
	Add(TEXT("Keys: L opens the journal"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::L);
	});
	Add(TEXT("Keys: L opens the journal (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsJournalOpen(), TEXT("the L key opens the mission journal")); H->SetJournalOpen(false);
	});
	Add(TEXT("Keys: M opens the map"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::M);
	});
	Add(TEXT("Keys: M opens the map (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsMapOpen(), TEXT("the M key opens the city map")); H->SetMapOpen(false);
	});
	Add(TEXT("Keys: U changes the title"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		SavedInt = PS->GetTitle();
		PressKey(EKeys::U);
	});
	Add(TEXT("Keys: U changes the title (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetTitle() != SavedInt, FString::Printf(TEXT("the U key changes the title (%d -> %d)"), SavedInt, PS->GetTitle()));
	});
	Add(TEXT("Keys: O raises notoriety"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		PS->SetNotoriety(0);
		PressKey(EKeys::O);
	});
	Add(TEXT("Keys: O raises notoriety (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetNotoriety() == 1, TEXT("the O key raises notoriety")); PS->SetNotoriety(0);
	});
	Add(TEXT("Keys: T switches travel power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		SavedInt = PS->GetTravelChoice();
		PressKey(EKeys::T);
	});
	Add(TEXT("Keys: T switches travel power (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetTravelChoice() != SavedInt, TEXT("the T key switches travel power"));
	});
	Add(TEXT("Keys: G toggles auto-attack"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetAutoAttack(false);
		PressKey(EKeys::G);
	});
	Add(TEXT("Keys: G toggles auto-attack (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsAutoAttacking(), TEXT("the G key switches auto-attack on")); H->SetAutoAttack(false);
	});
	Add(TEXT("Keys: Y swaps the power tray"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		SavedInt = H->GetActiveTray();
		PressKey(EKeys::Y);
	});
	Add(TEXT("Keys: Y swaps the power tray (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (H->GetTrayCount() > 1) { Check(H->GetActiveTray() != SavedInt, TEXT("the Y key swaps the power tray")); } else { Note(TEXT("only one tray of powers: Y has nothing to swap")); }
		{ int32 Guard = 0; while (H->GetActiveTray() != 0 && Guard++ < 4) { H->SwapTray(); } }
	});
	Add(TEXT("Keys: W walks forward"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetResting(false); if (H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->BreakFree(20.f); SavedA = H->GetActorLocation().X; SavedB = H->GetActorLocation().Y;
		PressKey(EKeys::W, 0.45f);
	});
	Add(TEXT("Keys: W walks forward (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		const float Moved = FVector2D(H->GetActorLocation().X - SavedA, H->GetActorLocation().Y - SavedB).Size(); Check(Moved > 40.f, FString::Printf(TEXT("holding W walks the hero forward (%.0f cm)"), Moved));
	});
	Add(TEXT("Keys: S walks backwards"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		SavedLoc = H->GetActorLocation();
		PressKey(EKeys::S, 0.45f);
	});
	Add(TEXT("Keys: S walks backwards (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const FRotator Yaw(0.f, H->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const float Along = FVector::DotProduct(H->GetActorLocation() - SavedLoc, Fwd) * -1.f;
		Check(Along > 30.f, FString::Printf(TEXT("holding S walks the hero back of where the camera looks (%.0f cm)"), Along));
	});
	Add(TEXT("Keys: A walks to the left"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		SavedLoc = H->GetActorLocation();
		PressKey(EKeys::A, 0.45f);
	});
	Add(TEXT("Keys: A walks to the left (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const FRotator Yaw(0.f, H->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const float Along = FVector::DotProduct(H->GetActorLocation() - SavedLoc, Right) * -1.f;
		Check(Along > 30.f, FString::Printf(TEXT("holding A walks the hero left of where the camera looks (%.0f cm)"), Along));
	});
	Add(TEXT("Keys: D walks to the right"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		SavedLoc = H->GetActorLocation();
		PressKey(EKeys::D, 0.45f);
	});
	Add(TEXT("Keys: D walks to the right (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const FRotator Yaw(0.f, H->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const float Along = FVector::DotProduct(H->GetActorLocation() - SavedLoc, Right) * 1.f;
		Check(Along > 30.f, FString::Printf(TEXT("holding D walks the hero right of where the camera looks (%.0f cm)"), Along));
	});
	Add(TEXT("Keys: Space jumps"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::SpaceBar, 0.12f);
	});
	Add(TEXT("Keys: Space jumps (result)"), 0.25f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->GetCharacterMovement()->IsFalling(), TEXT("the Space bar makes the hero jump"));
	});
	Add(TEXT("Keys: Shift sprints"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetSprinting(false);
		PressKey(EKeys::LeftShift, 0.12f);
	});
	Add(TEXT("Keys: Shift sprints (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsSprinting(), TEXT("the Shift key switches sprint on")); H->SetSprinting(false);
	});
	Add(TEXT("Keys: F starts the travel power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		RefillHero();
		PressKey(EKeys::F, 0.12f);
	});
	Add(TEXT("Keys: F starts the travel power (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsPowerActive(H->GetTravelPower()), TEXT("the F key switches the travel power on")); if (H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
		// Back on the ground by the contact: the next checks need a hero who is standing, not falling.
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->GetCharacterMovement()->StopMovementImmediately(); // (a super jump would otherwise carry on upwards from here)
	});
	Add(TEXT("Keys: land"), 1.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (H && H->GetCharacterMovement()->IsFalling()) { Note(FString::Printf(TEXT("hero still in the air 1.5 s after the travel power went off (height speed %.0f)"), H->GetVelocity().Z)); }
		// The next few checks are about keys, not the fight: a gang's mortar or ground pound would throw the hero about.
		int32 Cleared = 0;
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); H && It; ++It)
		{
			if (It->GetTeamId() != H->GetTeamId() && FVector::Dist(It->GetActorLocation(), H->GetActorLocation()) < 6000.f) { It->Destroy(); ++Cleared; }
		}
		if (Cleared > 0) { Note(FString::Printf(TEXT("%d villains near the contact removed for the key checks"), Cleared)); }
		if (H) { H->BreakFree(30.f); H->AddDamageResistance(1.f, 45.f); }
	});
	Add(TEXT("Keys: H shows the controls"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		
		PressKey(EKeys::H, 0.12f);
	});
	Add(TEXT("Keys: H shows the controls (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		{ APlayerController* PC = GetWorld()->GetFirstPlayerController(); APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr; Check(HUD && HUD->IsHelpShown(), TEXT("the H key shows the controls panel")); if (HUD && HUD->IsHelpShown()) { HUD->ToggleHelp(); } }
	});
	Add(TEXT("Keys: J plays an emote"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		H->BreakFree(10.f);
		SavedInt = (H->GetCharacterMovement()->IsFalling() ? 1 : 0) + (H->IsStunned() ? 2 : 0);
		PressKey(EKeys::J, 0.12f);
	});
	Add(TEXT("Keys: J plays an emote (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsEmoting(), FString::Printf(TEXT("the J key plays an emote (at the press: falling %d, held %d)"), SavedInt & 1, (SavedInt & 2) ? 1 : 0));
	});
	Add(TEXT("Keys: Z uses an inspiration"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		PS->ClearInspirations(); PS->AddInspiration(EPWInspiration::ClearMind); H->AddEndurance(-40.f); SavedA = H->GetEndurance();
		PressKey(EKeys::Z, 0.12f);
	});
	Add(TEXT("Keys: Z uses an inspiration (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetInspirations().Num() == 0 && H->GetEndurance() > SavedA, FString::Printf(TEXT("the Z key uses the first inspiration (endurance %.0f -> %.0f)"), SavedA, H->GetEndurance()));
	});
	Add(TEXT("Keys: R rests"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->AddDamageResistance(1.f, 4.f); // a passing villain's hit would end the rest at once
		H->AddEndurance(-90.f);
		PressKey(EKeys::R, 0.12f);
	});
	Add(TEXT("Keys: R rests (result)"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->IsResting(), FString::Printf(TEXT("the R key starts resting (endurance %.0f / %.0f, flying %d, held %d)"), H->GetEndurance(), H->GetMaxEndurance(), H->IsFlying() ? 1 : 0, H->IsStunned() ? 1 : 0)); H->SetResting(false);
	});
	Add(TEXT("Keys: Tab selects a villain"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		{
			APWEnemyCharacter* V = SpawnKeyTarget();
			Victim = V; AimTarget = V; H->SetCurrentTarget(nullptr);
		}
	});
	Add(TEXT("Keys: Tab selects a villain (press)"), 0.6f, [this]()
	{
		// (A step later: if the camera had to turn to the villain, it has arrived.)
		PressKey(EKeys::Tab, 0.12f);
	});
	Add(TEXT("Keys: Tab selects a villain (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(H->GetCurrentTarget() != nullptr, FString::Printf(TEXT("the Tab key selects a villain (%s)"), H->GetCurrentTarget() ? *H->GetCurrentTarget()->GetCharacterName().ToString() : TEXT("nobody")));
	});
	Add(TEXT("Keys: Tab takes the nearest and turns the hero"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWCharacterBase* T = H ? H->GetCurrentTarget() : nullptr;
		if (!H || !T) { return; }
		const float Mine = FVector::Dist(T->GetActorLocation(), H->GetActorLocation());
		float Nearest = Mine;
		for (APWCharacterBase* Other : H->GetSightedEnemies()) { Nearest = FMath::Min(Nearest, FVector::Dist(Other->GetActorLocation(), H->GetActorLocation())); }
		Check(Mine <= Nearest + 1.f, FString::Printf(TEXT("Tab takes the nearest villain in sight (%.0f cm away, nearest %.0f, %d in sight)"), Mine, Nearest, H->GetSightedEnemies().Num()));
		const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(H->GetActorRotation().Yaw, (T->GetActorLocation() - H->GetActorLocation()).Rotation().Yaw));
		Check(Off < 20.f, FString::Printf(TEXT("the hero turns to face the Tab target (%.0f degrees off)"), Off));
		// A second villain, farther off and to one side, for the ` key.
		const FVector Away = (T->GetActorLocation() - H->GetActorLocation()).GetSafeNormal2D();
		const FVector Spot = T->GetActorLocation() + Away * 350.f + FVector(-Away.Y, Away.X, 0.f) * 300.f;
		const FTransform At(FRotator(0.f, Away.Rotation().Yaw + 180.f, 0.f), Spot);
		if (APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(At);
			V->Stun(30.f);
			FarVictim = V;
		}
	});
	Add(TEXT("Keys: ` goes to the next villain (press)"), 0.6f, [this]()
	{
		PressKey(EKeys::Tilde, 0.12f);
	});
	Add(TEXT("Keys: ` goes to the next villain (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !Victim.IsValid() || !FarVictim.IsValid()) { return; }
		const TArray<APWCharacterBase*> Seen = H->GetSightedEnemies();
		Check(Seen.Contains(FarVictim.Get()), FString::Printf(TEXT("a second villain in the open is in sight (%d in sight)"), Seen.Num()));
		Check(H->GetCurrentTarget() && H->GetCurrentTarget() != Victim.Get(), FString::Printf(TEXT("the ` key moves on from the nearest villain (%s)"), H->GetCurrentTarget() ? *H->GetCurrentTarget()->GetCharacterName().ToString() : TEXT("nobody")));
		// Going round: as many presses as villains in sight visits each of them once.
		H->SetCurrentTarget(nullptr);
		TSet<APWCharacterBase*> Visited;
		for (int32 i = 0; i < Seen.Num(); ++i) { H->CycleTarget(); Visited.Add(H->GetCurrentTarget()); }
		Check(Visited.Num() == Seen.Num() && !Visited.Contains(nullptr), FString::Printf(TEXT("` goes through every villain in sight once (%d of %d)"), Visited.Num(), Seen.Num()));
		// A wall between the hero and the far villain takes it out of the round.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const FVector Mid = (H->GetActorLocation() + FarVictim->GetActorLocation()) * 0.5f;
		const float Yaw = (FarVictim->GetActorLocation() - H->GetActorLocation()).Rotation().Yaw;
		AStaticMeshActor* Wall = Cube ? GetWorld()->SpawnActor<AStaticMeshActor>(Mid, FRotator(0.f, Yaw, 0.f)) : nullptr;
		if (Wall)
		{
			Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
			Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
			Wall->SetActorScale3D(FVector(0.3f, 4.f, 6.f));
			SightWall = Wall;
			Check(!H->GetSightedEnemies().Contains(FarVictim.Get()), TEXT("a villain behind a wall is not in sight"));
			H->SetCurrentTarget(nullptr);
			bool bReached = false;
			for (int32 i = 0; i < Seen.Num() + 1; ++i) { H->CycleTarget(); bReached |= H->GetCurrentTarget() == FarVictim.Get(); }
			Check(!bReached, TEXT("` skips the villain behind the wall"));
		}
		if (SightWall.IsValid()) { SightWall->Destroy(); }
		FarVictim->Destroy();
		H->SetCurrentTarget(Victim.Get());
	});
	Add(TEXT("Keys: 1 fires the first power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (Victim.IsValid()) { H->SetCurrentTarget(Victim.Get()); SavedA = Victim->GetHealth(); } RefillHero();
		PressKey(EKeys::One, 0.12f);
	});
	Add(TEXT("Keys: 1 fires the first power (result)"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (Victim.IsValid()) { Check(Victim->GetHealth() < SavedA, FString::Printf(TEXT("the 1 key fires the first power at the target (its health %.0f -> %.0f; tray %d, %.0f cm away)"), SavedA, Victim->GetHealth(), H->GetActiveTray() + 1, FVector::Dist(H->GetActorLocation(), Victim->GetActorLocation()))); Victim->Destroy(); } Victim = nullptr; AimTarget = nullptr;
	});
	Add(TEXT("Keys: 2 fires the second power"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (!Victim.IsValid())
		{
			// (The villain from the Tab and 1 checks is gone by now: stand up another one, held so it stays put.)
			APWEnemyCharacter* V = SpawnKeyTarget();
			Victim = V; AimTarget = V;
		}
		if (Victim.IsValid()) { H->SetCurrentTarget(Victim.Get()); }
		RefillHero();
		PressKey(EKeys::Two, 0.12f);
	});
	Add(TEXT("Keys: 2 fires the second power (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || PS->GetPowers().Num() < 2) { return; }
		if (!Victim.IsValid()) { Note(TEXT("no villain left to aim at: the 2 key is not checked")); return; }
		const float Recharge = H->GetCooldownRemaining(PS->GetPowers()[1]);
		Check(Recharge > 0.f, FString::Printf(TEXT("the 2 key fires the second power (recharging, %.1f s left)"), Recharge));
	});
	Add(TEXT("Keys: left click selects"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (!H || !PC || !Victim.IsValid()) { return; }
		H->SetCurrentTarget(nullptr);
		PC->SetControlRotation((Victim->GetActorLocation() - H->GetPawnViewLocation()).Rotation());
	});
	Add(TEXT("Keys: left click selects (aim)"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (!H || !PC || !PC->PlayerCameraManager || !Victim.IsValid()) { return; }
		// Second pass from where the camera has settled, so the crosshair is on the villain.
		PC->SetControlRotation((Victim->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
	});
	Add(TEXT("Keys: left click selects (press)"), 0.4f, [this]()
	{
		if (Hero() && Victim.IsValid()) { PressKey(EKeys::LeftMouseButton, 0.1f); }
	});
	Add(TEXT("Keys: left click selects (result)"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		if (!Victim.IsValid()) { Note(TEXT("no villain left to aim at: the left click is not checked")); return; }
		Check(H->GetCurrentTarget() == Victim.Get(), FString::Printf(TEXT("a left click selects the villain under the crosshair (%s)"), H->GetCurrentTarget() ? *H->GetCurrentTarget()->GetCharacterName().ToString() : TEXT("nothing selected")));
		H->SetCurrentTarget(nullptr);
		Victim->Destroy();
	});
	Add(TEXT("Keys: B uses the fourth inspiration"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		PS->ClearInspirations();
		PS->AddInspiration(EPWInspiration::SecondWind); PS->AddInspiration(EPWInspiration::ClearMind); PS->AddInspiration(EPWInspiration::SecondWind); PS->AddInspiration(EPWInspiration::ClearMind);
		PressKey(EKeys::B, 0.12f);
	});
	Add(TEXT("Keys: V uses the third inspiration"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		Check(PS->GetInspirations().Num() == 3, FString::Printf(TEXT("the B key uses the fourth inspiration (%d left of 4)"), PS->GetInspirations().Num()));
		PressKey(EKeys::V, 0.12f);
	});
	Add(TEXT("Keys: X uses the second inspiration"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		Check(PS->GetInspirations().Num() == 2, FString::Printf(TEXT("the V key uses the third inspiration (%d left)"), PS->GetInspirations().Num()));
		PressKey(EKeys::X, 0.12f);
	});
	Add(TEXT("Keys: Q uses the temporary power"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		Check(PS->GetInspirations().Num() == 1, FString::Printf(TEXT("the X key uses the second inspiration (%d left)"), PS->GetInspirations().Num()));
		PS->ClearInspirations();
		PS->GrantTempPower(EPWTempPower::ShieldCore, 2);
		SavedInt = PS->GetTempCharges();
		PressKey(EKeys::Q, 0.12f);
	});
	Add(TEXT("Keys: C flies down"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(PS->GetTempCharges() == SavedInt - 1, FString::Printf(TEXT("the Q key uses the temporary power (%d of %d uses left)"), PS->GetTempCharges(), SavedInt));
		{ int32 Guard = 0; while (PS->GetTravelChoice() != 0 && Guard++ < 4) { H->CycleTravelPower(); } }
		RefillHero();
		H->SetActorLocation(H->GetActorLocation() + FVector(0.f, 0.f, 900.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (!H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
	});
	Add(TEXT("Keys: C flies down (press)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		SavedA = H->GetActorLocation().Z;
		SavedB = H->IsPowerActive(H->GetTravelPower()) && H->GetCharacterMovement()->IsFlying() ? 1.f : 0.f;
		PressKey(EKeys::C, 0.6f);
	});
	Add(TEXT("Keys: C flies down (result)"), 0.9f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const float Dropped = SavedA - H->GetActorLocation().Z;
		Check(SavedB > 0.f && Dropped > 60.f, FString::Printf(TEXT("the C key flies down (%.0f cm lower after 0.6 s; flying %d)"), Dropped, SavedB > 0.f ? 1 : 0));
		if (H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->GetCharacterMovement()->StopMovementImmediately();
		H->BreakFree(30.f); H->AddDamageResistance(1.f, 45.f);
	});
	Add(TEXT("Keys: Ctrl flies down"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		RefillHero();
		H->SetActorLocation(H->GetActorLocation() + FVector(0.f, 0.f, 900.f), false, nullptr, ETeleportType::TeleportPhysics);
		if (!H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
	});
	Add(TEXT("Keys: Ctrl flies down (press)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		H->GetCharacterMovement()->StopMovementImmediately();
		SavedA = H->GetActorLocation().Z;
		SavedB = H->IsPowerActive(H->GetTravelPower()) && H->GetCharacterMovement()->IsFlying() ? 1.f : 0.f;
		PressKey(EKeys::LeftControl, 0.6f);
	});
	Add(TEXT("Keys: Ctrl flies down (result)"), 0.9f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		const float Dropped = SavedA - H->GetActorLocation().Z;
		Check(SavedB > 0.f && Dropped > 60.f, FString::Printf(TEXT("the Ctrl key flies down too (%.0f cm lower after 0.6 s; flying %d)"), Dropped, SavedB > 0.f ? 1 : 0));
		if (H->IsPowerActive(H->GetTravelPower())) { H->TryActivatePower(H->GetTravelPower()); }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 400.f); } }
		H->GetCharacterMovement()->StopMovementImmediately();
		H->BreakFree(30.f); H->AddDamageResistance(1.f, 45.f);
	});
	Add(TEXT("Keys: F10 asks before erasing"), 1.2f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		SavedInt = PS->GetHeroLevel();
		PressKey(EKeys::F10, 0.12f);
	});
	Add(TEXT("Keys: F10 asks before erasing (result)"), 0.5f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS || !GM()) { return; }
		bool bAsked = false;
		for (const FPWHudMessage& Msg : GM()->GetMessages()) { bAsked |= Msg.Text.Contains(TEXT("F10 again")); }
		Check(bAsked && PS->GetHeroLevel() == SavedInt, TEXT("one press of F10 only asks; the hero is untouched"));
	});
	Add(TEXT("Keys: F10 lapses"), 3.2f, [this]() {});
	Add(TEXT("Keys: E talks to the contact"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		if (GM() && GM()->GetMissionState() == EPWMissionState::Active) { GM()->AbandonMission(); }
		{ TActorIterator<APWContactNPC> Contact(GetWorld()); if (Contact) { TeleportHero(Contact->GetActorLocation() + Contact->GetHomeForward() * 180.f); } }
		PressKey(EKeys::E, 0.12f);
	});
	Add(TEXT("Keys: E talks to the contact (result)"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		Check(GM() && GM()->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("the E key takes a mission from the contact (%s)"), GM() ? *GM()->GetMissionObjectiveText() : TEXT("")));
	});
	Add(TEXT("Keys: tidy up"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS) { return; }
		H->SetEnhanceScreenOpen(false); H->SetInfoScreenOpen(false); H->SetJournalOpen(false); H->SetMapOpen(false);
		if (PS->GetArchetype() != 0) { PS->AddInfluence(100000); PS->SetArchetype(0); }
		PS->SetNotoriety(0);
		if (GM() && GM()->GetMissionState() == EPWMissionState::Active) { GM()->AbandonMission(); }
		APWGameMode::EnhancementDropRollOverride = -1.f;
		H->ClearDamageResistance();
		// Leave the travel power as the run found it.
		{ int32 Guard = 0; while (PS->GetTravelChoice() != 0 && Guard++ < 4) { H->CycleTravelPower(); } }
		RefillHero();
	});
	Add(TEXT("Police band"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		H->AddDamageResistance(1.f, 30.f);
		H->SetJournalOpen(true);
		// On a mission (the E-key check just took one): Enter is refused.
		const bool bBusy = GM()->GetMissionState() == EPWMissionState::Active;
		const bool bRefused = !bBusy || (!GM()->CanStartPoliceBandJob() && !GM()->StartPoliceBandJob() && !GM()->IsPoliceBandJob());
		Check(bRefused, TEXT("no police-band job while a mission is running"));
		GM()->AbandonMission();
		SavedInt = PS->GetMissionsCompleted();
		SavedB = PS->GetInfluence();
	});
	Add(TEXT("Police band: journal"), 0.5f, [this]()
	{
		Shot(TEXT("62_police_band"));
	});
	Add(TEXT("Police band: Enter takes the job"), 0.5f, [this]()
	{
		PressKey(EKeys::Enter);
	});
	Add(TEXT("Police band: the job"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		if (!H || !PS || !GM()) { return; }
		const bool bTaken = GM()->GetMissionState() == EPWMissionState::Active && GM()->IsPoliceBandJob() && GM()->GetMissionType() == EPWMissionType::Sweep
			&& GM()->GetSweepTarget() >= 4 && !H->IsJournalOpen();
		Check(bTaken, FString::Printf(TEXT("Enter on the journal takes a police-band job and closes the journal (%s)"), *GM()->GetMissionObjectiveText()));
		// Villains turn up and go down, one after another, until the job pays out.
		int32 Dropped = 0;
		for (int32 i = 0; i < 12 && GM()->GetMissionState() == EPWMissionState::Active; ++i)
		{
			const FTransform At(FRotator::ZeroRotator, H->GetActorLocation() + H->GetActorForwardVector() * 500.f + FVector(0.f, (i % 4) * 120.f - 180.f, 60.f));
			APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!V) { break; }
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(At);
			UPWCombatLibrary::ApplyDamage(H, V, 1000000.f);
			++Dropped;
		}
		const bool bPaid = GM()->GetMissionState() == EPWMissionState::Complete && PS->GetMissionsCompleted() == SavedInt + 1 && PS->GetInfluence() > SavedB
			&& PS->GetJournal().Num() > 0 && PS->GetJournal().Last().Contains(TEXT("police-band"));
		Check(bPaid, FString::Printf(TEXT("the job pays out on the spot after %d villains, with no contact (+%d influence; journal: %s)"), Dropped,
			PS->GetInfluence() - FMath::RoundToInt(SavedB), PS->GetJournal().Num() > 0 ? *PS->GetJournal().Last() : TEXT("-")));
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
	});
	Add(TEXT("Assets stay loaded"), 0.5f, [this]()
	{
		if (!GM()) { return; }
		Check(GM()->GetPinnedAssetCount() >= 20, FString::Printf(TEXT("character models and animations are held loaded for the session (%d assets)"), GM()->GetPinnedAssetCount()));
	});
	// Long enough for the last bodies to be cleaned up and two garbage collections to pass.
	for (int32 i = 0; i < 4; ++i) { Add(TEXT("Settle"), 3.0f, [this]() {}); }
	// --- Villain animation: several attacks, flinches layered on, a stun loop, a fall that is held, a body that breaks apart ---
	static TWeakObjectPtr<APWEnemyCharacter> AnimVillain;
	Add(TEXT("Villain animation"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		APWEnemyCharacter* Probe = SpawnKeyTarget(); // only to find a clear spot in view
		const FTransform At = Probe ? Probe->GetActorTransform() : FTransform(H->GetActorLocation() + H->GetActorForwardVector() * 500.f);
		if (Probe) { Probe->Destroy(); }
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		AnimVillain = V;
		if (!V) { Check(false, TEXT("A villain to animate")); return; }
		V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		if (AController* C = V->GetController()) { C->UnPossess(); C->Destroy(); }
		if (!V->IsUsingSimpleAnim()) { Note(TEXT("villain has no simple animation set (asset packs missing?): animation checks skipped")); AnimVillain = nullptr; V->Destroy(); return; }
		Check(V->GetSimpleAnim() != nullptr, TEXT("Villains use the cross-fading animation player"));
		Check(V->GetNumSimpleAttacks() >= 2 && V->GetNumSimpleDeaths() >= 2, FString::Printf(TEXT("A villain has several attacks and falls to pick from (%d attacks, %d falls)"), V->GetNumSimpleAttacks(), V->GetNumSimpleDeaths()));
		Check(V->GetNumSimpleHits() == 4 && V->HasSimpleStun() && V->HasSimpleKnock(), FString::Printf(TEXT("A villain has flinches from four sides, a stun and a knock-back (%d flinches)"), V->GetNumSimpleHits()));
		if (V->GetNumSimpleEmotes() > 0)
		{
			const bool bPlayed = V->PlayIdleEmote();
			Check(bPlayed && V->GetSimpleAnim()->IsActionPlaying() && V->GetNumEmotesPlayed() == 1, FString::Printf(TEXT("A villain with nobody to fight has something to do (%d to pick from)"), V->GetNumSimpleEmotes()));
			V->StopIdleEmote();
		}
		else { Note(TEXT("this villain has no idle emotes set")); }
		V->PlayMontageByKey(TEXT("MinionMelee"));
	});
	Add(TEXT("Villain animation: attack"), 0.3f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bAttacking = A->IsActionPlaying() && GetNameSafe(A->GetCurrentSequence()).Contains(TEXT("Attack"));
		Check(bAttacking, FString::Printf(TEXT("An attack plays an attack animation (%s)"), *GetNameSafe(A->GetCurrentSequence())));
	});
	Add(TEXT("Villain animation: back to idle, then a flinch"), 1.7f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bIdle = !A->IsActionPlaying() && GetNameSafe(A->GetCurrentSequence()).Contains(TEXT("Idle"));
		Check(bIdle, FString::Printf(TEXT("After the attack the villain is back in its idle (%s)"), *GetNameSafe(A->GetCurrentSequence())));
		V->OnDamaged(5.f, Hero());
	});
	Add(TEXT("Villain animation: flinch, then held"), 0.15f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bFlinch = A->GetOverlay() != nullptr && GetNameSafe(A->GetCurrentSequence()).Contains(TEXT("Idle"));
		Check(bFlinch, FString::Printf(TEXT("A hit lays a flinch over what the villain was doing (%s over %s)"), *GetNameSafe(A->GetOverlay()), *GetNameSafe(A->GetCurrentSequence())));
		V->Stun(0.9f);
	});
	Add(TEXT("Villain animation: held"), 0.5f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bStun = V->IsStunned() && GetNameSafe(A->GetAction()).Contains(TEXT("Stun"));
		Check(bStun, FString::Printf(TEXT("A held villain loops its stun animation (%s)"), *GetNameSafe(A->GetAction())));
	});
	Add(TEXT("Villain animation: free again, then defeated"), 0.9f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bFree = !V->IsStunned() && !A->IsActionPlaying();
		Check(bFree, FString::Printf(TEXT("The stun animation ends with the hold (%s)"), *GetNameSafe(A->GetCurrentSequence())));
		V->HandleDeath(Hero());
		V->SetLifeSpan(1.2f); // (six seconds in play)
	});
	Add(TEXT("Villain animation: the fall"), 0.6f, [this]()
	{
		APWEnemyCharacter* V = AnimVillain.Get();
		const UPWSimpleAnimInstance* A = V ? V->GetSimpleAnim() : nullptr;
		if (!A) { return; }
		const bool bFall = A->IsActionPlaying() && GetNameSafe(A->GetCurrentSequence()).Contains(TEXT("Death"));
		Check(bFall, FString::Printf(TEXT("A defeated villain plays one of its falls and stays down (%s)"), *GetNameSafe(A->GetCurrentSequence())));
		V->OnDamaged(5.f, Hero());
		Check(A->GetOverlay() == nullptr, TEXT("A body does not flinch"));
		SavedInt = APWPowerVisual::GetEffectsPlayed();
		Shot(TEXT("63_villain_fall"));
	});
	Add(TEXT("Villain animation: the body breaks apart"), 1.0f, [this]()
	{
		if (!APWPowerVisual::HasEffect(TEXT("BreakMelee"))) { return; }
		const bool bBroke = !AnimVillain.IsValid() && APWPowerVisual::GetEffectsPlayed() > SavedInt;
		Check(bBroke, FString::Printf(TEXT("The body breaks apart when it is cleared away (gone %d, effects %d -> %d)"), !AnimVillain.IsValid(), SavedInt, APWPowerVisual::GetEffectsPlayed()));
		Check(APWPowerVisual::HasEffect(TEXT("LevelUp")) && APWPowerVisual::HasEffect(TEXT("Shield")) && APWPowerVisual::HasEffect(TEXT("Heal")) && APWPowerVisual::HasEffect(TEXT("SpawnIn")) && APWPowerVisual::HasEffect(TEXT("BossRoar")) && APWPowerVisual::HasEffect(TEXT("MinionMuzzle")),
			TEXT("The new level-up, shield, heal, arrival, boss roar and muzzle effects are all found in the packs"));
	});

	// --- Hero animation: a cast of its own for every power, flinches, a stun loop, a knock-back, a fall and getting back up ---
	static bool bHeroAnims = false;
	Add(TEXT("Hero animation"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		bHeroAnims = false;
		if (!H || !GM()) { return; }
		GM()->CancelEvents();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		if (!H->HasPowerAnimation(TEXT("MindBolt")) || !H->FindHeroAnim(TEXT("KineticBurst"))) { Note(TEXT("hero has no animations of its own (asset packs missing?): hero animation checks skipped")); return; }
		bHeroAnims = true;
		static const TCHAR* const Keys[] = { TEXT("MindBolt"), TEXT("PsionicLance"), TEXT("KineticBurst"), TEXT("TelekineticSlam"), TEXT("PsychicMend"), TEXT("PsychicScream"), TEXT("MindStorm"), TEXT("PsiBarrier"), TEXT("MindLock"), TEXT("DrainPsyche"), TEXT("DreadWave"),
			TEXT("Focus"), TEXT("PsionicEcho"), TEXT("Turncoat"), TEXT("SummonFamiliar"), TEXT("Hush"), TEXT("Teleport"), TEXT("EmberDart"), TEXT("SearingLance"), TEXT("Flashfire"), TEXT("MindfireAura"), TEXT("MindVeil"),
			TEXT("ArcBolt"), TEXT("ArcCannon"), TEXT("Starburst"), TEXT("ArcWave"), TEXT("LongshotCharge"), TEXT("Longshot"), TEXT("DaybreakCharge"), TEXT("Daybreak") };
		FString Missing;
		TSet<FName> Distinct;
		for (const TCHAR* Key : Keys)
		{
			const FName Anim = H->GetPowerAnimationName(Key);
			if (Anim.IsNone()) { Missing += FString(Key) + TEXT(" "); } else { Distinct.Add(Anim); }
		}
		Check(Missing.IsEmpty(), FString::Printf(TEXT("Every hero power has an animation to play (missing: %s)"), Missing.IsEmpty() ? TEXT("none") : *Missing));
		Check(Distinct.Num() >= 14, FString::Printf(TEXT("The hero's 28 animated powers use many different animations (%d)"), Distinct.Num()));
		H->PlayMontageByKey(TEXT("KineticBurst"));
	});
	Add(TEXT("Hero animation: a cast"), 0.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(H->GetHeroAnimKind() == EPWHeroAnim::Cast && H->GetHeroAnimPlaying() == H->GetPowerAnimationName(TEXT("KineticBurst")), FString::Printf(TEXT("Kinetic Burst plays its own cast animation (%s)"), *H->GetHeroAnimPlaying().ToString()));
	});
	Add(TEXT("Hero animation: cast over, then a hit"), 2.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(H->GetHeroAnimKind() == EPWHeroAnim::None, FString::Printf(TEXT("The cast animation ends by itself (%s)"), *H->GetHeroAnimPlaying().ToString()));
		H->OnDamaged(5.f, nullptr);
	});
	Add(TEXT("Hero animation: a flinch, then held"), 0.15f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(H->GetHeroAnimKind() == EPWHeroAnim::Flinch, FString::Printf(TEXT("A hit makes the hero flinch (%s)"), *H->GetHeroAnimPlaying().ToString()));
		H->BreakFree(0.f);
		H->Stun(1.2f);
	});
	Add(TEXT("Hero animation: held"), 0.5f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(H->IsStunned() && H->GetHeroAnimKind() == EPWHeroAnim::Stun, FString::Printf(TEXT("A held hero loops a stun animation (%s)"), *H->GetHeroAnimPlaying().ToString()));
		Shot(TEXT("64_hero_held"));
	});
	Add(TEXT("Hero animation: free again, then thrown"), 1.3f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(!H->IsStunned() && H->GetHeroAnimKind() != EPWHeroAnim::Stun, TEXT("The hero's stun animation ends with the hold"));
		H->OnKnockedBack(700.f, 450.f);
	});
	Add(TEXT("Hero animation: knock-back, then a level-up flourish"), 0.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		Check(H->GetHeroAnimKind() == EPWHeroAnim::Knock, FString::Printf(TEXT("A thrown hero plays a knock-back animation (%s)"), *H->GetHeroAnimPlaying().ToString()));
		H->StopHeroAnim(0.f);
	});
	Add(TEXT("Hero animation: flourish"), 0.6f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		const bool bPlayed = H->PlayGesture(TEXT("LevelUp"));
		Check(bPlayed && H->GetHeroAnimKind() == EPWHeroAnim::Gesture, FString::Printf(TEXT("A standing hero plays a flourish on levelling up (%s)"), *H->GetHeroAnimPlaying().ToString()));
		H->PlayMontageByKey(TEXT("PsychicMend"));
		Check(H->GetHeroAnimKind() == EPWHeroAnim::Cast, TEXT("A power takes over from the flourish"));
	});
	// ---- Weight and impact ----
	static TWeakObjectPtr<APWEnemyCharacter> FeelVillain;
	static FVector FeelSpot;
	static FVector FeelDrive;
	static int32 FeelBefore = 0;
	Add(TEXT("Feel: set up"), 2.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		H->StopHeroAnim(0.f);
		RefillHero();
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		APWEnemyCharacter* Probe = SpawnKeyTarget(); // only to find a clear spot in view
		const FTransform At = Probe ? Probe->GetActorTransform() : FTransform(H->GetActorLocation() + H->GetActorForwardVector() * 500.f);
		if (Probe) { Probe->Destroy(); }
		FeelSpot = H->GetActorLocation();
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		FeelVillain = V;
		if (!V) { Check(false, TEXT("A villain to hit")); return; }
		V->SetupEnemy(EPWEnemyRank::MeleeMinion, H->GetCharacterLevel(), nullptr, FText::GetEmpty(), EPWFaction::Scrap);
		V->FinishSpawning(At);
		if (AController* C = V->GetController()) { C->UnPossess(); C->Destroy(); }
		V->SetMaxVitals(100000.f, 100.f, true);
		const TArray<FString> Missing = PWSound::GetMissing(), Unknown = PWSound::GetUnknown();
		Check(Missing.IsEmpty() && Unknown.IsEmpty(), FString::Printf(TEXT("Every sound in the table has its files (missing: %s; unknown: %s)"), *FString::Join(Missing, TEXT(" ")), *FString::Join(Unknown, TEXT(" "))));
		// Sounds mixed from a bought library replace ours where they are installed; the game is whole without them.
		const TArray<FString> Licensed = PWSound::GetLicensed();
		const bool bArcWhole = !Missing.ContainsByPredicate([](const FString& Name) { return Name.StartsWith(TEXT("Arc")); });
		Check(bArcWhole, FString::Printf(TEXT("Arclight has every one of its sounds (%d sounds come from the bought library: %s)"), Licensed.Num(), *FString::Join(Licensed, TEXT(" "))));
		// The energy powers are drawn as light over the realistic city and inked only while the comic look is on.
		if (APWCityLook* Look = APWCityLook::Get(this))
		{
			const bool bWas = Look->IsInkOn();
			Look->SetInk(false);
			const float Plain = APWEnergyFX::GetInk(this);
			Look->SetInk(true);
			const float Inked = APWEnergyFX::GetInk(this);
			Look->SetInk(bWas);
			Check(Plain == 0.f && (Inked == 1.f || !Look->HasInk()), FString::Printf(TEXT("Energy powers follow the look of the game (ink off %.0f, ink on %.0f)"), Plain, Inked));
		}
		// The heaviest blows hold the world for a moment and shove the view back; both must let go again.
		{
			const int32 Stops = PWFeel::GetNumStops();
			PWFeel::Stop(this, 0.05f);
			const bool bHeld = PWFeel::IsStopped() && GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation() < 0.5f;
			PWFeel::Kick(this, H->GetActorLocation(), 1.f, 1000.f);
			Check(bHeld && PWFeel::GetNumStops() == Stops + 1 && H->GetCameraKick() > 0.9f, FString::Printf(TEXT("A heavy blast holds the world for a beat and kicks the view (kick %.2f)"), H->GetCameraKick()));
		}
	});
	Add(TEXT("Feel: a light hit, then a heavy one"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = FeelVillain.Get();
		if (!H || !V) { return; }
		const bool bWas = UPWCombatLibrary::bAlwaysHit;
		UPWCombatLibrary::bAlwaysHit = true;
		const int32 Light = PWSound::GetNumPlayed(TEXT("Hit")), Heavy = PWSound::GetNumPlayed(TEXT("HitHeavy"));
		UPWCombatLibrary::ApplyDamage(H, V, 4.f);
		Check(PWSound::GetNumPlayed(TEXT("Hit")) == Light + 1 && PWSound::GetNumPlayed(TEXT("HitHeavy")) == Heavy, TEXT("A light hit has a light sound"));
		Check(V->GetLastHitWeight() < 0.3f && !V->IsHitPaused(), FString::Printf(TEXT("A light hit does not stop anybody (weight %.2f)"), V->GetLastHitWeight()));
		const int32 Shakes = PWFeel::GetNumShakes();
		UPWCombatLibrary::ApplyDamage(H, V, 60.f);
		Check(V->GetLastHitWeight() > 0.55f && V->IsHitPaused(), FString::Printf(TEXT("A heavy hit freezes its victim for a moment (weight %.2f)"), V->GetLastHitWeight()));
		Check(PWFeel::GetNumShakes() > Shakes && H->GetCameraShake() > 0.1f && H->GetCameraShake() < 0.6f, FString::Printf(TEXT("A heavy hit is felt in the camera (%.2f)"), H->GetCameraShake()));
		Check(PWSound::GetNumPlayed(TEXT("HitHeavy")) == Heavy + 1, TEXT("and a heavy one a heavy sound"));
		Check(FMath::IsNearlyEqual(GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation(), 1.f), TEXT("Time itself runs on at full speed")); // (also after the stop of a heavy blast in the step before)
		Check(!PWFeel::IsStopped() && H->GetCameraKick() < 0.05f, TEXT("The held beat and the kick of the view are over"));
		V->AddPoison(3.f, 2, H);
		UPWCombatLibrary::bAlwaysHit = bWas;
	});
	Add(TEXT("Feel: the last blow"), 0.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWEnemyCharacter* V = FeelVillain.Get();
		if (!H || !V) { return; }
		Check(!V->IsHitPaused() && FMath::IsNearlyEqual(V->GetMesh()->GlobalAnimRateScale, 1.f), TEXT("The freeze is over in a blink"));
		const bool bWas = UPWCombatLibrary::bAlwaysHit;
		UPWCombatLibrary::bAlwaysHit = true;
		V->SetMaxVitals(10.f, 100.f, true);
		FeelBefore = PWSound::GetNumPlayed(TEXT("BodyFall"));
		UPWCombatLibrary::ApplyDamage(H, V, 60.f);
		UPWCombatLibrary::bAlwaysHit = bWas;
		Check(V->IsDead() && (V->IsBodyThrown() || !PWFeel::Get().bThrowBodies), TEXT("A villain finished by a heavy blow is thrown"));
		H->ShakeCamera(1.f);
	});
	Add(TEXT("Feel: aim while shaking"), 0.1f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
		if (!PC) { return; }
		FVector At; FRotator View;
		PC->GetPlayerViewPoint(At, View);
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(View.Vector(), PC->GetControlRotation().Vector()), -1.0, 1.0)));
		Check(H->GetCameraShake() > 0.3f && Off < 0.2f, FString::Printf(TEXT("A shaking camera still points where it was aimed (shake %.2f, off by %.2f degrees)"), H->GetCameraShake(), Off));
	});
	Add(TEXT("Feel: where the body ended up; a small drop"), 1.4f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (APWEnemyCharacter* V = FeelVillain.Get())
		{
			const float Far = FVector::Dist2D(V->GetMesh()->Bounds.Origin, V->GetActorLocation());
			Check(!V->CanThrowBody() || (Far > 120.f && Far < 2500.f), FString::Printf(TEXT("The thrown body lands some way off (%.0f)"), Far));
			Check(PWSound::GetNumPlayed(TEXT("BodyFall")) > FeelBefore, TEXT("and is heard to land"));
			V->Destroy();
		}
		if (!H) { return; }
		Check(H->GetCameraShake() <= 0.f, TEXT("The shaking dies away"));
		FeelBefore = PWFeel::GetNumCracks();
		TeleportHero(FeelSpot);
	});
	Add(TEXT("Feel: a long drop"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(PWFeel::GetNumCracks() == FeelBefore, TEXT("A small drop leaves the street whole"));
		FeelBefore = H->GetNumHardLandings();
		H->GetCharacterMovement()->StopMovementImmediately();
		H->SetActorLocation(FeelSpot + FVector(0.f, 0.f, 1700.f), false, nullptr, ETeleportType::TeleportPhysics);
	});
	Add(TEXT("Feel: hard landing"), 2.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->GetNumHardLandings() == FeelBefore + 1, FString::Printf(TEXT("A long drop ends in a hard landing (%d)"), H->GetNumHardLandings() - FeelBefore));
		if (!PWFeel::Get().Crack.IsNull()) { Check(PWFeel::GetNumCracks() > 0, TEXT("It cracks the street")); }
		Check(H->GetHealth() > 0.f && H->GetCharacterMovement()->IsMovingOnGround(), TEXT("and costs the hero nothing"));
		Check(PWSound::GetNumPlayed(TEXT("LandHard")) > 0, TEXT("and can be heard"));
		RefillHero();
		if (!H->IsFlying()) { H->TryActivatePower(UPWAbility_Flight::StaticClass()); }
		H->SetActorLocation(FeelSpot + FVector(0.f, 0.f, 5000.f), false, nullptr, ETeleportType::TeleportPhysics);
		FeelDrive = H->GetActorForwardVector();
		static FTimerHandle Steer;
		GetWorld()->GetTimerManager().SetTimer(Steer, FTimerDelegate::CreateWeakLambda(this, [this]() { if (APWPlayerCharacter* Now = Hero()) { if (!FeelDrive.IsZero()) { Now->AddMovementInput(FeelDrive, 1.f); } } }), 0.004f, true);
	});
	Add(TEXT("Feel: fast flight"), 1.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(H->IsFlying() && H->GetLean().Pitch < -45.f, FString::Printf(TEXT("Fast flight stretches the hero out (%.0f degrees at %.0f)"), H->GetLean().Pitch, H->GetVelocity().Size()));
		Check(H->GetViewWidth() > 94.f, FString::Printf(TEXT("The view widens with speed (%.0f)"), H->GetViewWidth()));
		if (H->FindHeroAnim(TEXT("FlyPose"))) { Check(H->GetHeroAnimKind() == EPWHeroAnim::Fly, FString::Printf(TEXT("with a pose of its own (%s)"), *H->GetHeroAnimPlaying().ToString())); }
		H->PlayMontageByKey(TEXT("KineticBurst"));
		Check(H->GetHeroAnimKind() != EPWHeroAnim::Fly, TEXT("A power takes over from the flight pose"));
		FeelDrive = FVector::ZeroVector;
	});
	Add(TEXT("Feel: hovering, then down"), 3.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H) { return; }
		Check(FMath::Abs(H->GetLean().Pitch) < 4.f && H->GetViewWidth() < 92.f && H->GetHeroAnimKind() != EPWHeroAnim::Fly, FString::Printf(TEXT("Hovering stands her up again (%.1f degrees, view %.0f)"), H->GetLean().Pitch, H->GetViewWidth()));
		if (H->IsFlying()) { H->TryActivatePower(UPWAbility_Flight::StaticClass()); }
		TeleportHero(FeelSpot);
	});
	Add(TEXT("Hero animation: defeated"), 2.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		SavedInt = H->GetCharacterMovement()->IsMovingOnGround() ? 1 : 0;
		H->HandleDeath(nullptr);
	});
	Add(TEXT("Hero animation: the fall"), 0.9f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !bHeroAnims) { return; }
		if (SavedInt == 1 && H->FindHeroAnim(TEXT("Death")))
		{
			Check(H->IsDead() && H->GetHeroAnimKind() == EPWHeroAnim::Death, FString::Printf(TEXT("A defeated hero plays a fall and stays down (%s)"), *H->GetHeroAnimPlaying().ToString()));
		}
		Shot(TEXT("65_hero_fall"));
	});
	Add(TEXT("Hero animation: back up"), 4.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!bHeroAnims) { return; }
		const bool bUp = H && !H->IsDead();
		Check(bUp, TEXT("The hero is back after the fall"));
		if (bUp && H->FindHeroAnim(TEXT("Respawn")))
		{
			Check(H->GetLastHeroAnimKind() == EPWHeroAnim::Gesture && H->GetLastHeroAnimName() == H->FindHeroAnim(TEXT("Respawn"))->GetFName(), FString::Printf(TEXT("The hero gets back up with an animation (%s)"), *H->GetLastHeroAnimName().ToString()));
		}
	});

	// ---- The city's look: the sun, sky, lamps and picture grade, changed with F8 ----
	static bool bLooks = false;
	Add(TEXT("City look: the game starts in the first look"), 1.0f, [this]()
	{
		const APWCityLook* Look = APWCityLook::Get(this);
		const TArray<FPWCityLookSettings>& Looks = GetDefault<UPWAssetSettings>()->CityLooks;
		Check(Look != nullptr, TEXT("The city has a look director"));
		bLooks = Look && Looks.Num() >= 2 && !Looks[0].bAsShipped;
		if (!bLooks) { return; }
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (Hero() && It->GetTeamId() != Hero()->GetTeamId()) { It->Destroy(); } }
		Check(Look->GetLook() == 0 && Look->IsGradeOn(), FString::Printf(TEXT("The game starts in the first look with its picture grade on (%s)"), *Look->GetLookName(Look->GetLook())));
		Check(FMath::IsNearlyEqual(Look->GetSunHeight(), Looks[0].SunHeight, 1.f), FString::Printf(TEXT("The sun is where the first look puts it (%.0f degrees up, wanted %.0f)"), Look->GetSunHeight(), Looks[0].SunHeight));
		SavedA = Look->GetSunHeight();
		SavedB = Look->GetSunBrightness();
		PressKey(EKeys::F8);
	});
	Add(TEXT("City look: F8 goes to the next look"), 2.5f, [this]()
	{
		const APWCityLook* Look = APWCityLook::Get(this);
		if (!bLooks || !Look) { return; }
		const TArray<FPWCityLookSettings>& Looks = GetDefault<UPWAssetSettings>()->CityLooks;
		Check(Look->GetLook() == 1, FString::Printf(TEXT("F8 changes the city's look (now %s)"), *Look->GetLookName(Look->GetLook())));
		Check(FMath::IsNearlyEqual(Look->GetSunHeight(), Looks[1].SunHeight, 1.f) && !FMath::IsNearlyEqual(Look->GetSunHeight(), SavedA, 1.f), FString::Printf(TEXT("The sun moved with the look (%.0f degrees up, was %.0f)"), Look->GetSunHeight(), SavedA));
		Shot(TEXT("66_look_two"));
		PressKey(EKeys::F8);
	});
	Add(TEXT("City look: the third look"), 2.5f, [this]()
	{
		APWCityLook* Look = APWCityLook::Get(this);
		if (!bLooks || !Look) { return; }
		if (Look->GetNumLooks() >= 3) { Check(Look->GetLook() == 2, FString::Printf(TEXT("F8 again goes to the third look (%s)"), *Look->GetLookName(Look->GetLook()))); }
		const TArray<FPWCityLookSettings>& Looks = GetDefault<UPWAssetSettings>()->CityLooks;
		if (Looks.IsValidIndex(2) && Looks[2].LampScale > 1.f && Look->GetNumLamps() > 0)
		{
			Check(Look->GetLampBrightness() > 100.f * Looks[2].LampScale * 0.5f, FString::Printf(TEXT("The street lamps are turned up (%d lamps at %.0f)"), Look->GetNumLamps(), Look->GetLampBrightness()));
		}
		if (Looks.IsValidIndex(2) && Looks[2].KeyLight > 0.f) { Check(Look->GetKeyLight() > 0.f && Hero() && Hero()->GetMesh()->LightingChannels.bChannel1, TEXT("In a dark look a light for people only is on, and falls on the hero")); }
		{
			// (The contact the hero is nearest to is lit by it as well: contacts are not pawns.)
			int32 Lit = 0, Near = 0;
			for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
			{
				if (!Hero() || FVector::Dist(It->GetActorLocation(), Hero()->GetActorLocation()) > 3000.f) { continue; }
				++Near;
				TInlineComponentArray<UMeshComponent*> Meshes(*It);
				for (UMeshComponent* Mesh : Meshes) { if (Mesh->LightingChannels.bChannel1) { ++Lit; break; } }
			}
			if (Near > 0 && Looks.IsValidIndex(2) && Looks[2].KeyLight > 0.f) { Check(Lit == Near, FString::Printf(TEXT("That light falls on contacts near the hero too (%d of %d)"), Lit, Near)); }
		}
		if (GM())
		{
			// (Contacts stand among buildings, not at the edge of the map with nothing behind them. Only where there is a city to stand in.)
			float Worst = 0.f;
			FString WorstName;
			int32 Num = 0;
			bool bCity = false;
			for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
			{
				const float Open = GM()->GetOpenSkyline(It->GetActorLocation() - FVector(0.f, 0.f, 94.f));
				++Num; bCity |= Open < 0.3f; // (somebody has streets round them: the city is there)
				Note(FString::Printf(TEXT("contact %s: %.0f%% of the view round them is open"), *It->GetContactName().ToString(), Open * 100.f));
				if (Open > Worst) { Worst = Open; WorstName = It->GetContactName().ToString(); }
			}
			if (bCity && Num > 1) { Check(Worst <= 0.6f, FString::Printf(TEXT("Every contact stands among buildings, not at the edge of the map (most open: %s, %.0f%%)"), *WorstName, Worst * 100.f)); }
		}
		Shot(TEXT("67_look_three"));
		if (Looks.IsValidIndex(2) && Looks[2].WindowLight > 1.f && Look->GetNumWindows() > 0)
		{
			const float Night = Look->GetWindowLight();
			Look->SetLook(0);
			const float Day = Look->GetWindowLight();
			Check(Night > Day * 3.f && !Look->IsDark(), FString::Printf(TEXT("The rooms behind the windows are lit at night (%d pieces of building, %.2f against %.2f by day)"), Look->GetNumWindows(), Night, Day));
		}
		// On to the last look, which leaves the level as its asset pack made it.
		int32 Shipped = INDEX_NONE;
		for (int32 i = 0; i < Looks.Num(); ++i) { if (Looks[i].bAsShipped) { Shipped = i; } }
		SavedInt = Shipped;
		if (Shipped != INDEX_NONE) { Look->SetLook(Shipped); }
	});
	Add(TEXT("City look: as shipped"), 1.5f, [this]()
	{
		APWCityLook* Look = APWCityLook::Get(this);
		if (!bLooks || !Look) { return; }
		if (SavedInt != INDEX_NONE)
		{
			Check(!Look->IsGradeOn(), TEXT("The as-shipped look turns the picture grade off"));
			Check(Look->GetSunHeight() > 70.f && FMath::IsNearlyEqual(Look->GetSunBrightness(), 3.f, 0.05f), FString::Printf(TEXT("The as-shipped look puts the sun back (%.0f degrees up, brightness %.2f)"), Look->GetSunHeight(), Look->GetSunBrightness()));
			Look->SetLook(Look->GetNumLooks() - 1);
			PressKey(EKeys::F8);
		}
		else { Look->SetLook(0); }
	});
	Add(TEXT("City look: round to the first again"), 1.5f, [this]()
	{
		const APWCityLook* Look = APWCityLook::Get(this);
		if (!bLooks || !Look) { return; }
		auto Setting = [](const TCHAR* Name) { const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetInt() : -1; };
		Check(Setting(TEXT("r.DynamicGlobalIlluminationMethod")) == 1 && Setting(TEXT("r.ReflectionMethod")) == 1 && Setting(TEXT("r.Shadow.Virtual.Enable")) == 1,
			TEXT("Bounced light, whole-scene reflections and virtual shadows are on"));
		Check(Look->GetLook() == 0 && Look->IsGradeOn() && FMath::IsNearlyEqual(Look->GetSunHeight(), SavedA, 1.f) && FMath::IsNearlyEqual(Look->GetSunBrightness(), SavedB, 0.01f),
			FString::Printf(TEXT("F8 from the last look comes round to the first (%s, sun %.0f degrees up)"), *Look->GetLookName(Look->GetLook()), Look->GetSunHeight()));
	});

	// ---- The living city: traffic, people on the sidewalks, working lights ----
	static TWeakObjectPtr<AActor> TestCar;
	static TWeakObjectPtr<APWEnemyCharacter> TestBully;
	static FVector LanePoint, LaneAlong;
	static bool bCity = false;
	Add(TEXT("Living city: cars and people are about"), 0.5f, [this]()
	{
		APWCityLife* City = APWCityLife::Get(this);
		const FPWCityLifeSettings& Life = GetDefault<UPWAssetSettings>()->CityLife;
		Check(City != nullptr, TEXT("The city has its traffic and people"));
		bCity = City && Life.Streets.Num() > 0 && City->GetNumCars() > 0;
		if (!City) { return; }
		for (const FString& Line : City->Describe()) { Note(TEXT("City: ") + Line); }
		Check(City->GetNumCars() >= Life.MaxCars / 2, FString::Printf(TEXT("Cars are driving (%d of %d)"), City->GetNumCars(), Life.MaxCars));
		Check(City->GetNumPeople() >= Life.MaxPeople / 2, FString::Printf(TEXT("People are on the sidewalks (%d of %d)"), City->GetNumPeople(), Life.MaxPeople));
		Check(City->GetNumSignals() > 0 && City->GetNumVents() > 0, FString::Printf(TEXT("%d traffic lights work and %d manholes steam"), City->GetNumSignals(), City->GetNumVents()));
		SavedA = City->GetDistanceDriven();
		SavedB = City->GetDistanceWalked();
		if (!bCity || !Hero() || !City->FindLane(FVector(4800.f, 7500.f, 0.f), LanePoint, LaneAlong)) { bCity = false; return; }
		TeleportHero(LanePoint);
		if (AController* C = Hero()->GetController()) { C->SetControlRotation(FRotator(-8.f, LaneAlong.Rotation().Yaw + 150.f, 0.f)); }
		TestCar = City->PutCarBefore(LanePoint, 2500.f);
	});
	Add(TEXT("Living city: a car comes along"), 0.8f, [this]()
	{
		const APWCityLife* City = APWCityLife::Get(this);
		if (!bCity || !City) { return; }
		SavedC = FMath::RoundToInt(City->GetCarSpeed(TestCar.Get()));
		Check(SavedC > 400, FString::Printf(TEXT("A car comes down the street at %d cm/s"), SavedC));
		if (Hero()) { SavedLoc = Hero()->GetActorLocation(); }
	});
	Add(TEXT("Living city: it stops for the hero"), 4.0f, [this]()
	{
		const APWCityLife* City = APWCityLife::Get(this);
		if (!bCity || !City || !Hero()) { return; }
		const AActor* Car = TestCar.Get();
		const float Gap = Car ? FVector::Dist2D(Car->GetActorLocation(), Hero()->GetActorLocation()) : -1.f;
		Check(Car && City->GetCarSpeed(Car) < 5.f && Gap > 300.f && Gap < 900.f, FString::Printf(TEXT("It stops for the hero standing in the road (%.0f cm away, %.0f cm/s)"), Gap, City->GetCarSpeed(Car)));
		Check(FVector::Dist2D(SavedLoc, Hero()->GetActorLocation()) < 60.f, TEXT("and does not push the hero"));
		Shot(TEXT("68_city_car"));
		if (Car) { Hero()->SetActorLocation(Car->GetActorLocation() + FVector(0.f, 0.f, 290.f), false, nullptr, ETeleportType::TeleportPhysics); Hero()->GetCharacterMovement()->StopMovementImmediately(); }
	});
	Add(TEXT("Living city: on its roof"), 0.9f, [this]()
	{
		if (!bCity || !Hero() || !TestCar.IsValid()) { return; }
		const float Up = Hero()->GetActorLocation().Z - Hero()->GetSimpleCollisionHalfHeight() - TestCar->GetActorLocation().Z;
		Check(Up > 110.f && Up < 190.f && FVector::Dist2D(Hero()->GetActorLocation(), TestCar->GetActorLocation()) < 300.f, FString::Printf(TEXT("The hero can ride on its roof (feet %.0f cm above the road)"), Up));
		// Off to the side, out of its way.
		const FVector Right(-LaneAlong.Y, LaneAlong.X, 0.f);
		TeleportHero(LanePoint + Right * 1000.f);
	});
	Add(TEXT("Living city: it drives on"), 4.0f, [this]()
	{
		APWCityLife* City = APWCityLife::Get(this);
		if (!bCity || !City || !Hero()) { return; }
		const float Gone = TestCar.IsValid() ? FVector::Dist2D(TestCar->GetActorLocation(), LanePoint) : 9999.f;
		Check(Gone > 800.f, FString::Printf(TEXT("It drives on when the road is clear (%.0f cm further)"), Gone));
		Check(City->GetDistanceDriven() > SavedA + 2000.f && City->GetDistanceWalked() > SavedB + 500.f, FString::Printf(TEXT("The city keeps moving (%.0f m driven and %.0f m walked meanwhile)"), (City->GetDistanceDriven() - SavedA) / 100.f, (City->GetDistanceWalked() - SavedB) / 100.f));
		// Trouble on the sidewalk.
		SavedInt = City->GetNumFleeing();
		for (int32 i = 0; i < 3; ++i) { City->PutPersonNear(Hero()->GetActorLocation() + LaneAlong * (500.f + i * 150.f)); }
		const FTransform At(FRotator(0.f, LaneAlong.Rotation().Yaw + 180.f, 0.f), Hero()->GetActorLocation() + LaneAlong * 450.f + FVector(0.f, 0.f, 40.f));
		APWEnemyCharacter* V = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (V)
		{
			V->SetupEnemy(EPWEnemyRank::MeleeMinion, 1, nullptr, FText::GetEmpty(), EPWFaction::Scrap);
			V->FinishSpawning(At);
		}
		TestBully = V;
	});
	Add(TEXT("Living city: people run from a fight"), 2.0f, [this]()
	{
		const APWCityLife* City = APWCityLife::Get(this);
		if (!bCity || !City) { return; }
		const APWEnemyAIController* AI = TestBully.IsValid() ? Cast<APWEnemyAIController>(TestBully->GetController()) : nullptr;
		Check(City->GetNumFleeing() >= 3, FString::Printf(TEXT("People run when a fight starts (%d running, the villain is %s)"), City->GetNumFleeing(), AI && AI->GetCombatTarget() ? TEXT("fighting") : TEXT("idle")));
		Shot(TEXT("69_city_fight"));
		if (TestBully.IsValid()) { TestBully->Destroy(); }
		RefillHero();
		for (const FString& Line : City->Describe()) { Note(TEXT("City: ") + Line); }
		Check(City->GetJunctionsCrossed() > 0 && City->GetRedRuns() == 0, FString::Printf(TEXT("Traffic obeys the lights (%d junctions crossed, %d against the other street's green)"), City->GetJunctionsCrossed(), City->GetRedRuns()));
		Check(City->GetClosestCars() > 216.f, FString::Printf(TEXT("No two cars are inside each other (closest %.0f cm between middles)"), City->GetClosestCars()));
	});

	// ---- HUD art: every power, inspiration and temporary power has a picture of its own ----
	Add(TEXT("HUD art: a picture for everything"), 1.0f, [this]()
	{
		APWPlayerState* PS = HeroState();
		if (!PS) { return; }
		TArray<FString> Missing;
		TSet<FString> Seen;
		int32 Powers = 0;
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (!It->IsChildOf(UPWGameplayAbility::StaticClass()) || It->HasAnyClassFlags(CLASS_Abstract)) { continue; }
			const UPWGameplayAbility* CDO = It->GetDefaultObject<UPWGameplayAbility>();
			if (!It->GetName().StartsWith(TEXT("PWAbility_")) || It->GetName().Contains(TEXT("Enemy")) || CDO->ShortName.IsEmpty()) { continue; }
			if (!PS->GetPowers().Contains(*It) && !PWHUDArt::HasGlyph(CDO->ShortName)) { continue; } // villain powers never reach the hotbar
			++Powers;
			Seen.Add(CDO->ShortName);
		}
		for (const TSubclassOf<UPWGameplayAbility>& Power : PS->GetPowers())
		{
			if (Power && !PWHUDArt::HasGlyph(Power->GetDefaultObject<UPWGameplayAbility>()->ShortName)) { Missing.AddUnique(Power->GetDefaultObject<UPWGameplayAbility>()->ShortName); }
		}
		for (const TCHAR* Name : { TEXT("Bolt"), TEXT("Lance"), TEXT("Burst"), TEXT("Port"), TEXT("Dart"), TEXT("Sear"), TEXT("Flash"), TEXT("Fly"), TEXT("Jump"), TEXT("Speed"), TEXT("Slam"), TEXT("Mend"), TEXT("Scream"),
			TEXT("Storm"), TEXT("Barrier"), TEXT("Lock"), TEXT("Drain"), TEXT("Dread"), TEXT("Focus"), TEXT("Echo"), TEXT("Aura"), TEXT("Veil"), TEXT("Turn"), TEXT("Pet"), TEXT("Hush") })
		{
			if (!PWHUDArt::HasGlyph(Name)) { Missing.AddUnique(Name); }
		}
		Check(Missing.Num() == 0, FString::Printf(TEXT("Every hero power has a picture of its own (%d known, missing: %s)"), Seen.Num(), Missing.Num() ? *FString::Join(Missing, TEXT(", ")) : TEXT("none")));
		TArray<FString> NoPicture;
		for (int32 i = 0; i <= (int32)EPWInspiration::IronHide; ++i)
		{
			if (!PWHUDArt::HasGlyph(APWPlayerState::GetInspirationName((EPWInspiration)i))) { NoPicture.Add(APWPlayerState::GetInspirationName((EPWInspiration)i)); }
		}
		for (EPWTempPower T : { EPWTempPower::ShieldCore, EPWTempPower::BlastCharge })
		{
			if (!PWHUDArt::HasGlyph(APWPlayerState::GetTempPowerName(T))) { NoPicture.Add(APWPlayerState::GetTempPowerName(T)); }
		}
		Check(NoPicture.Num() == 0, FString::Printf(TEXT("Every inspiration and temporary power has a picture (missing: %s)"), NoPicture.Num() ? *FString::Join(NoPicture, TEXT(", ")) : TEXT("none")));
		APWHUD::bShowIconSheet = true;
	});
	Add(TEXT("HUD art: the icon sheet"), 1.0f, [this]()
	{
		const APlayerController* PC = Hero() ? Cast<APlayerController>(Hero()->GetController()) : nullptr;
		const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
		Check(HUD && HUD->GetIconCount() >= PWHUDArt::GetGlyphNames().Num(), FString::Printf(TEXT("The HUD made its pictures (%d made, %d glyphs)"), HUD ? HUD->GetIconCount() : 0, PWHUDArt::GetGlyphNames().Num()));
		Shot(TEXT("68_icon_sheet"));
	});
	Add(TEXT("HUD art: back to the game"), 0.6f, [this]()
	{
		APWHUD::bShowIconSheet = false;
		if (APWPlayerState* PS = HeroState()) { PS->AddInspiration(EPWInspiration::SecondWind); PS->AddInspiration(EPWInspiration::Surge); PS->AddInspiration(EPWInspiration::LuckyBreak); }
	});
	Add(TEXT("HUD art: the hotbar"), 0.8f, [this]() { Shot(TEXT("69_hud_art")); });

	Add(TEXT("HUD art: lettering and size"), 0.5f, [this]()
	{
		const APlayerController* PC = Hero() ? Cast<APlayerController>(Hero()->GetController()) : nullptr;
		const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
		if (!HUD) { return; }
		Check(HUD->HasLetters() && HUD->MeasureForTest(TEXT("MISSION"), 4) > HUD->MeasureForTest(TEXT("MISSION"), 3), TEXT("the display has its own lettering"));
		const float Small = APWHUD::PickHudScale(960.f, 540.f, 1.f), Plain = APWHUD::PickHudScale(1280.f, 720.f, 1.f), Full = APWHUD::PickHudScale(1920.f, 1080.f, 1.f), Huge = APWHUD::PickHudScale(3840.f, 2160.f, 1.f);
		Check(FMath::IsNearlyEqual(Small, 0.75f, 0.01f) && FMath::IsNearlyEqual(Plain, 1.f, 0.01f) && Full > 1.3f && Full <= 1.5f && Huge > 2.4f && Huge <= 3.f,
			FString::Printf(TEXT("the display grows with the window (%.2f, %.2f, %.2f, %.2f)"), Small, Plain, Full, Huge));
		Check(APWHUD::PickHudScale(1920.f, 1080.f, 2.f) <= 1.5f && APWHUD::PickHudScale(1920.f, 1080.f, 0.8f) < Full, TEXT("HudSize makes it smaller or larger, never larger than fits"));
		// The longest texts of the hero screen against the room they have there.
		FString Long;
		auto Fits = [&](const FString& Text, int32 Face, float Room) { if (HUD->MeasureForTest(Text, Face) > Room) { Long += Text + TEXT("; "); } };
		for (int32 i = 0; i < APWPlayerState::NumBadges; ++i) { Fits(APWPlayerState::GetBadgeName(i), 0, 112.f); Fits(APWPlayerState::GetBadgeRequirement(i), 0, 270.f); }
		for (int32 i = 0; i < APWPlayerState::NumArchetypes; ++i) { Fits(APWPlayerState::GetArchetypeSummary(i), 0, 780.f); }
		for (int32 i = 0; i < APWPlayerState::NumPowerSets; ++i) { Fits(APWPlayerState::GetPowerSetSummary(i), 0, 780.f); }
		Check(Long.IsEmpty(), FString::Printf(TEXT("badges and choices fit their columns (too long: %s)"), Long.IsEmpty() ? TEXT("none") : *Long));
	});

	// --- Characters: one model dressed as several people ---
	static TArray<TWeakObjectPtr<AActor>> CastMade;
	Add(TEXT("Characters: costumes in other colours"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWPlayerState* PS = HeroState();
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		if (!H || !PS || !H->GetMesh() || !H->GetMesh()->GetSkeletalMeshAsset() || Settings->Player.Mesh.IsNull())
		{
			Note(TEXT("placeholder hero: characters not checked"));
			return;
		}
		int32 Recoloured = -1;
		for (int32 i = 0; i < Settings->Costumes.Num(); ++i) { if (Settings->Costumes[i].Colors.Num() > 0) { Recoloured = i + 1; break; } }
		if (Recoloured < 0) { Note(TEXT("no recoloured costume set up: not checked")); }
		else
		{
			PS->SetCostume(Recoloured);
			const int32 Parts = H->GetCostumePaintedParts();
			Check(Parts > 0, FString::Printf(TEXT("A recoloured costume changes the model's colours (%s, %d parts, %d costumes in all)"), *APWPlayerState::GetCostumeName(Recoloured), Parts, APWPlayerState::GetNumCostumes()));
			PS->SetCostume(0);
			Check((Settings->Player.Colors.Num() > 0 || H->GetMesh()->GetNumOverrideMaterials() == 0), TEXT("The standard costume puts the model's own colours back"));
		}
		// The contact that is already standing in the street.
		for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
		{
			if (!It->bRiftContact && It->GetBodyMesh() && It->GetBodyMesh()->GetSkeletalMeshAsset() && Settings->Contact.Colors.Num() > 0)
			{
				Check(It->GetPaintedParts() > 0, FString::Printf(TEXT("The contact wears colours of their own (%d parts)"), It->GetPaintedParts()));
				break;
			}
		}
	});
	Add(TEXT("Characters: citizens and bosses"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		if (!H) { return; }
		const FVector Near = H->GetActorLocation() + H->GetActorForwardVector() * 300.f;
		if (Settings->Civilians.Num() >= 2 && !Settings->Hostage.Mesh.IsNull())
		{
			APWHostage* A = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Near + FVector(0.f, -120.f, 0.f), FRotator::ZeroRotator);
			APWHostage* B = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Near + FVector(0.f, 120.f, 0.f), FRotator::ZeroRotator);
			APWHostage* C = GetWorld()->SpawnActor<APWHostage>(APWHostage::StaticClass(), Near + FVector(120.f, 0.f, 0.f), FRotator::ZeroRotator);
			if (A && B && C)
			{
				A->Setup(TEXT("Dr. Imre Solace")); B->Setup(TEXT("Mina Calder")); C->Setup(TEXT("Dr. Imre Solace"));
				Check(A->GetLookIndex() >= 0 && A->GetLookIndex() != B->GetLookIndex(), FString::Printf(TEXT("Two citizens look different (looks %d and %d of %d)"), A->GetLookIndex() + 1, B->GetLookIndex() + 1, Settings->Civilians.Num()));
				Check(A->GetLookIndex() == C->GetLookIndex() && A->GetPaintedParts() > 0, TEXT("The same citizen always looks the same"));
			}
			CastMade.Add(A); CastMade.Add(B); CastMade.Add(C);
		}
		else { Note(TEXT("no citizen looks set up: not checked")); }
		for (int32 i = 0; i < Settings->Civilians.Num(); ++i)
		{
			// Looks on another skeleton must bring their own animations, or the citizen stands in the T-pose.
			const FPWCostume& Look = Settings->Civilians[i];
			const USkeletalMesh* Own = Look.Mesh.LoadSynchronous();
			const USkeletalMesh* Common = Settings->Hostage.Mesh.LoadSynchronous();
			if (!Own || !Common || Own->GetSkeleton() == Common->GetSkeleton()) { continue; }
			const UAnimSequenceBase* Idle = Look.IdleAnim.LoadSynchronous();
			const UAnimSequenceBase* Move = Look.MoveAnim.LoadSynchronous();
			Check(Idle && Move && Idle->GetSkeleton() == Own->GetSkeleton() && Move->GetSkeleton() == Own->GetSkeleton(), FString::Printf(TEXT("Citizen look '%s' has its own way of standing and running"), *Look.Name));
		}
		if (Settings->BossLooks.Num() > 0 && !Settings->Boss.Mesh.IsNull())
		{
			USkeletalMesh* Standard = Settings->Boss.Mesh.LoadSynchronous();
			auto MakeBoss = [this, &Near](const TCHAR* Name, float Side) -> APWEnemyCharacter*
			{
				const FTransform T(FRotator::ZeroRotator, Near + FVector(500.f, Side, 80.f));
				APWEnemyCharacter* Boss = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				if (Boss) { Boss->SetupEnemy(EPWEnemyRank::Boss, 1, nullptr, FText::FromString(Name), EPWFaction::Scrap); Boss->FinishSpawning(T); Boss->Stun(10.f); CastMade.Add(Boss); }
				return Boss;
			};
			APWEnemyCharacter* Plain = MakeBoss(TEXT(""), -300.f);
			APWEnemyCharacter* Named = MakeBoss(TEXT("Ironjaw Vex"), 300.f);
			if (Plain && Named)
			{
				Check(Plain->GetBossLook() < 0 && Plain->GetMesh()->GetSkeletalMeshAsset() == Standard, TEXT("An unnamed boss keeps the standard model"));
				const bool bOwn = Named->GetBossLook() >= 0 && Named->GetMesh()->GetSkeletalMeshAsset() && Named->GetMesh()->GetSkeletalMeshAsset() != Standard;
				Check(bOwn, FString::Printf(TEXT("A named boss wears a look of its own (%s wears %s)"), TEXT("Ironjaw Vex"), *GetNameSafe(Named->GetMesh()->GetSkeletalMeshAsset())));
				Check(Named->GetMesh()->GetAnimInstance() != nullptr, TEXT("The boss look keeps the boss's animation"));
			}
		}
		else { Note(TEXT("no boss looks set up: not checked")); }
	});
	Add(TEXT("Characters: picture"), 2.0f, [this]() { Shot(TEXT("70_characters")); });
	Add(TEXT("Characters: tidy up"), 0.5f, [this]()
	{
		for (const TWeakObjectPtr<AActor>& Made : CastMade) { if (Made.IsValid()) { Made->Destroy(); } }
		CastMade.Reset();
		RefillHero();
	});

	// ---- Comic ink: outlines and clean tones over the picture, on F7 ----
	Add(TEXT("Comic ink: off to start with"), 1.0f, [this]()
	{
		APWCityLook* Look = APWCityLook::Get(this);
		if (!Look) { return; }
		Look->SetLook(0);
		Check(Look->HasInk(), TEXT("The comic ink effect is installed"));
		if (FParse::Param(FCommandLine::Get(), TEXT("PWInk"))) { Look->SetInk(false); }
		Check(!Look->IsInkOn() && (!Look->GetInkVolume() || !Look->GetInkVolume()->bEnabled), TEXT("The ink is off until it is asked for"));
		PressKey(EKeys::F7);
	});
	Add(TEXT("Comic ink: F7 turns it on"), 2.5f, [this]()
	{
		const APWCityLook* Look = APWCityLook::Get(this);
		if (!Look || !Look->HasInk()) { return; }
		const APostProcessVolume* V = Look->GetInkVolume();
		Check(Look->IsInkOn() && V && V->bEnabled && V->bUnbound, TEXT("F7 turns the comic ink on for the whole city"));
		Check(V && V->Settings.WeightedBlendables.Array.Num() >= 1 && V->Settings.WeightedBlendables.Array[0].Weight >= 1.f && V->Settings.WeightedBlendables.Array[0].Object == Look->GetInkMaterial(),
			TEXT("The ink is drawn by its full-screen effect at full strength"));
		float LightLevel = 0.f;
		Check(Look->GetInkMaterial()->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("LightLevel")), LightLevel) && LightLevel > 0.001f && LightLevel != 1.f,
			FString::Printf(TEXT("The comic tones are measured from this look's sun (%.3f)"), LightLevel));
		Check(Look->IsGradeOn(), TEXT("The city's look stays on under the ink"));
		Shot(TEXT("71_comic_ink"));
		// Comic lettering: a big hit gets a sound-effect word and speed lines, and speech goes in a balloon.
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
		APWPlayerCharacter* H = Hero();
		if (!HUD || !H) { return; }
		Check(HUD->IsComic(), TEXT("The HUD letters itself like a comic while the ink is on"));
		SavedInt = HUD->GetImpactCount();
		const FVector Ahead = H->GetActorLocation() + H->GetActorForwardVector() * 300.f + FVector(0.f, 0.f, 60.f);
		APWHUD::AddImpact(H, Ahead);
		APWHUD::AddImpact(H, Ahead);
		Check(HUD->GetImpactCount() == SavedInt + 1, TEXT("A big hit shows one impact word, and a second one straight after does not strobe"));
		APWHUD::AddFloatingText(H, Ahead + FVector(0.f, 120.f, 0.f), TEXT("128"), FLinearColor(1.f, 0.9f, 0.4f), 1.4f);
		APWHUD::AddSpeech(H, TEXT("Not in my city!"), 4.f);
	});
	Add(TEXT("Comic ink: lettering picture"), 0.08f, [this]() { Shot(TEXT("72_comic_lettering")); });
	Add(TEXT("Comic ink: balloon picture"), 1.2f, [this]()
	{
		Shot(TEXT("73_comic_balloon"));
		PressKey(EKeys::F7);
	});
	Add(TEXT("Comic ink: F7 turns it off"), 1.5f, [this]()
	{
		APWCityLook* Look = APWCityLook::Get(this);
		if (!Look || !Look->HasInk()) { return; }
		Check(!Look->IsInkOn() && Look->GetInkVolume() && !Look->GetInkVolume()->bEnabled, TEXT("F7 again turns the comic ink off"));
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
		if (HUD && Hero())
		{
			const int32 Before = HUD->GetImpactCount();
			APWHUD::AddImpact(Hero(), Hero()->GetActorLocation());
			Check(!HUD->IsComic() && HUD->GetImpactCount() == Before, TEXT("With the ink off there are no comic impact words"));
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("PWInk"))) { Look->SetInk(true); }
	});

	AddDoorSteps();
	AddZoneChecks();

	Add(TEXT("Done"), 1.5f, [this]() {});
}

void UPWSelfTestSubsystem::AddDoorSteps()
{
	// --- Mission doors: a job that plays inside a building, on a map of its own ---
	struct FDoorJob { const TCHAR* Name; int32 Kind; int32 Map; bool bBare; const TCHAR* Picture; };
	static const FDoorJob DoorJobs[] = {
		{ TEXT("raid"), 0, 1, false, TEXT("75_door_undercroft") },
		{ TEXT("evidence"), 1, 0, false, TEXT("76_door_annex") },
		{ TEXT("hostage"), 2, 1, false, TEXT("77_door_hostage") },
		{ TEXT("raid under the open sky"), 0, 2, false, TEXT("79_door_terrace") },
		{ TEXT("raid in low rooms"), 0, 0, false, TEXT("76c_door_annex_raid") },
		{ TEXT("raid without the map packs"), 0, 0, true, TEXT("78_door_plain_rooms") } };
	Add(TEXT("Doors: walk up to the captain"), 0.8f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWContactNPC* Dask = GM() ? GM()->GetBreachContact() : nullptr;
		if (!H || !Dask) { return; }
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		if (USkeletalMesh* Hers = Settings->BreachContact.Mesh.LoadSynchronous())
		{
			Check(Dask->GetBodyMesh() && Dask->GetBodyMesh()->GetSkeletalMeshAsset() == Hers && Hers != Settings->Contact.Mesh.Get(), TEXT("Doors: the captain has a look of her own"));
		}
		else
		{
			Note(TEXT("the captain's own model is not installed: she looks like the first contact"));
		}
		const FVector Ahead = Dask->GetActorForwardVector();
		TeleportHero(Dask->GetActorLocation() + Ahead * 260.f + FVector::CrossProduct(FVector::UpVector, Ahead) * 90.f);
		if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, (-Ahead).Rotation().Yaw + 12.f, 0.f)); }
	});
	Add(TEXT("Doors: the captain"), 0.3f, [this]()
	{
		if (GM() && GM()->GetBreachContact()) { Shot(TEXT("73_door_captain")); }
	});
	for (int32 j = 0; j < UE_ARRAY_COUNT(DoorJobs); ++j)
	{
		Add(TEXT("Doors: take the job"), 1.2f, [this, j]()
		{
			const FDoorJob& Job = DoorJobs[j];
			APWPlayerCharacter* H = Hero();
			APWContactNPC* Dask = GM() ? GM()->GetBreachContact() : nullptr;
			if (j == 0) { Check(Dask && Dask->bBreachContact, TEXT("Doors: the breach unit's captain is in the city")); }
			if (!H || !Dask) { return; }
			if (j == 0)
			{
				float Nearest = TNumericLimits<float>::Max();
				for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It) { if (*It != Dask) { Nearest = FMath::Min(Nearest, FVector::Dist2D(It->GetActorLocation(), Dask->GetActorLocation())); } }
				Check(Nearest > 1500.f, FString::Printf(TEXT("Doors: she stands apart from the other contacts (%.0f m)"), Nearest / 100.f));
			}
			GM()->CancelEvents();
			if (GM()->GetMissionState() != EPWMissionState::Complete && GM()->GetMissionState() != EPWMissionState::NotStarted) { GM()->AbandonMission(); }
			if (HeroState() && HeroState()->GetHeroLevel() < Dask->MinLevel) { Note(TEXT("hero is below the captain's level: let in for the test")); Dask->MinLevel = 1; }
			RefillHero();
			H->BreakFree(20.f);
			H->AddDamageResistance(0.95f, 40.f);
			if (APWPlayerState* PS = HeroState()) { while (PS->GetPendingChoices().Num() > 0) { PS->ChoosePower(0); } }
			TeleportHero(Dask->GetActorLocation() + Dask->GetActorForwardVector() * 180.f);
			GM()->ForceDoorKind = Job.Kind;
			GM()->ForceInterior = Job.Map;
			APWInterior::bForceBare = Job.bBare;
			GM()->TryInteract(H);
			const APWMissionDoor* Door = GM()->GetStreetDoor();
			const EPWMissionType Wanted = Job.Kind == 1 ? EPWMissionType::Recover : Job.Kind == 2 ? EPWMissionType::Rescue : EPWMissionType::BossHunt;
			Check(GM()->GetMissionState() == EPWMissionState::Active && GM()->IsMissionInside() && GM()->GetMissionType() == Wanted && GM()->GetInterior() && Door,
				FString::Printf(TEXT("Doors (%s): the captain hands out a job behind a door (%s)"), Job.Name, *GM()->GetMissionObjectiveText()));
			if (!Door) { return; }
			Check(GM()->GetObjectiveActor() == Door && GM()->GetMissionObjectiveText().Contains(TEXT("door of")), FString::Printf(TEXT("Doors (%s): the marker and the mission text send the hero to the door"), Job.Name));
			const float Walk = FVector::Dist2D(Door->GetActorLocation(), Dask->GetActorLocation());
			FNavLocation Stand;
			const UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			Check(Walk > 1000.f && Walk < 7000.f && Nav && Nav->ProjectPointToNavigation(Door->GetStandPoint(), Stand, FVector(80.f, 80.f, 200.f)), FString::Printf(TEXT("Doors (%s): the door is in a street a walk away, with room to stand in front (%.0f m)"), Job.Name, Walk / 100.f));
			TeleportHero(Door->GetStandPoint());
			if (!GM()->IsInteriorPopulated())
			{
				GM()->TryInteract(H);
				Check(!GM()->IsHeroInside() && !Door->IsOpen(), FString::Printf(TEXT("Doors (%s): the door stays shut until the inside is ready"), Job.Name));
			}
			// Step back and look at the door for the picture.
			TeleportHero(Door->GetStandPoint() + Door->GetActorForwardVector() * 260.f);
			if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-4.f, (-Door->GetActorForwardVector()).Rotation().Yaw, 0.f)); }
		});
		Add(TEXT("Doors: the door"), 9.f, [this, j]() { if (GM() && GM()->GetStreetDoor()) { Shot(FString::Printf(TEXT("74_door_street_%d"), j + 1)); } });
		Add(TEXT("Doors: go in"), 1.f, [this, j]()
		{
			const FDoorJob& Job = DoorJobs[j];
			APWPlayerCharacter* H = Hero();
			APWInterior* In = GM() ? GM()->GetInterior() : nullptr;
			const APWMissionDoor* Door = GM() ? GM()->GetStreetDoor() : nullptr;
			if (!H || !In || !Door) { return; }
			Check(In->IsReady() && GM()->IsInteriorPopulated() && Door->IsOpen() && GM()->GetExitDoor(), FString::Printf(TEXT("Doors (%s): %s is loaded, filled and open within ten seconds"), Job.Name, *In->GetPlaceName()));
			if (j == 0)
			{
				Check(Door->HasModel() && GM()->GetExitDoor() && GM()->GetExitDoor()->HasModel(), TEXT("Doors: both doors wear the steel door model"));
				Check(Door->GetShutter() > 0.95f, FString::Printf(TEXT("Doors: the shutter rolls up when the hero stands in front of an open door (%.2f)"), Door->GetShutter()));
				Check(GM()->GetExitDoor()->GetShutter() < 0.05f, TEXT("Doors: a door nobody is near keeps its shutter down"));
			}
			Check(In->IsBare() == Job.bBare || Job.bBare, FString::Printf(TEXT("Doors (%s): the inside is %s"), Job.Name, In->IsBare() ? TEXT("plain rooms (the map is not on this computer)") : TEXT("the map from the settings")));
			if (Job.bBare) { Check(In->IsBare(), TEXT("Doors: with the map packs missing, plain rooms are built instead")); }
			int32 Groups = 0, Villains = 0, Outside = 0;
			for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : GM()->GetInteriorGroups())
			{
				if (!Group.IsValid()) { continue; }
				++Groups;
				for (APWEnemyCharacter* V : AliveMembers(Group.Get())) { ++Villains; Outside += In->Contains(V->GetActorLocation()) ? 0 : 1; }
			}
			Check(Groups >= 2 && Villains >= 2 * Groups && Outside == 0 && In->GetNumReachable() >= 10,
				FString::Printf(TEXT("Doors (%s): villains wait inside in groups (%d groups, %d villains, %d out of place, %d pieces of floor to walk on)"), Job.Name, Groups, Villains, Outside, In->GetNumReachable()));
			H->BreakFree(5.f);
			TeleportHero(Door->GetStandPoint());
			GM()->TryInteract(H);
			const APWCityLook* Look = APWCityLook::Get(this);
			Check(GM()->IsHeroInside() && In->Contains(H->GetActorLocation()) && FVector::Dist(H->GetActorLocation(), In->GetEntry()) < 400.f, FString::Printf(TEXT("Doors (%s): E at the door puts the hero inside, at the way in"), Job.Name));
			if (const IConsoleVariable* Tracing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing")))
			{
				// Two cities at once are too much to trace light through on a big picture: under the open sky the lighter way is used.
				Check(In->IsLightTracing() == In->IsOpenAir() && (!In->IsOpenAir() || Tracing->GetInt() == 0),
					FString::Printf(TEXT("Doors (%s): bounced light is worked out the lighter way only under the open sky (%s, %d of the map's own mirrors off)"), Job.Name, In->IsLightTracing() ? TEXT("lighter") : TEXT("as in the city"), In->GetNumCapturesOff()));
			}
			if (j == 0)
			{
				Check(In->GetFillLight() > 0.f, TEXT("Doors: in a place with unlit rooms a soft light goes with the hero"));
			}
			if (Job.bBare)
			{
				Check(In->GetFillLight() == 0.f, TEXT("Doors: the plain rooms have lamps of their own and need no such light"));
			}
			else
			{
				Check(In->IsMoodOn(), FString::Printf(TEXT("Doors (%s): inside, the picture takes on the mood of the place"), Job.Name));
				Check(In->GetKeyLight() > 0.f, FString::Printf(TEXT("Doors (%s): a light for people only is on, so nobody is a black shape in a lit room"), Job.Name));
				if (Job.Map == 1) { Check(In->IsHazeOn() && In->GetNumDressing() > 0, FString::Printf(TEXT("Doors (%s): the Undercroft has haze in its air and our lamps and benches in its bare rooms (%d)"), Job.Name, In->GetNumDressing())); }
				if (Job.Map == 2) { Check(!In->IsHazeOn(), TEXT("Doors: under the open sky the city's own fog is left alone")); }
			}
			if (In->IsOpenAir())
			{
				Check(Look && !Look->IsIndoors() && H->GetActorLocation().Z > 20000.f, FString::Printf(TEXT("Doors (%s): a place under an open sky hangs high above the city and keeps the city's sun"), Job.Name));
			}
			else
			{
				Check(Look && Look->IsIndoors() && Look->GetNumOutdoorPieces() > 0, FString::Printf(TEXT("Doors (%s): the city's sun, sky and fog are off while the hero is inside"), Job.Name));
			}
			AActor* Marker = GM()->GetObjectiveActor();
			Check(Marker && In->Contains(Marker->GetActorLocation()) && Marker != GM()->GetExitDoor(), FString::Printf(TEXT("Doors (%s): inside, the marker points at what the hero came for"), Job.Name));
			if (j == 0)
			{
				APlayerController* PC = GetWorld()->GetFirstPlayerController();
				const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
				Check(HUD && HUD->IsPlaceCardShown() && HUD->GetPlaceCardTitle() == TEXT("UNDERCROFT"), FString::Printf(TEXT("Doors: the name of the place is shown across the screen on arriving (%s)"), HUD ? *HUD->GetPlaceCardTitle() : TEXT("no display")));
			}
			H->AddDamageResistance(0.95f, 30.f);
		});
		Add(TEXT("Doors: look round"), 2.5f, [this, j]()
		{
			if (!GM() || !GM()->IsHeroInside()) { return; }
			Shot(DoorJobs[j].Picture);
			const APWMissionDoor* Out = GM()->GetExitDoor();
			const APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr)
			{
				Note(FString::Printf(TEXT("%d villains near enough for a name have none shown, being behind a wall"), HUD->GetNumPlatesBehindWalls()));
			}
			if (Out && Hero() && PC && PC->PlayerCameraManager)
			{
				const FTransform T = Hero()->GetActorTransform();
				Note(FString::Printf(TEXT("the way out is at %s from the hero (ahead, right, up), facing %.0f off the hero's heading; the camera is at %s, %.0f cm from the door"),
					*T.InverseTransformPosition(Out->GetActorLocation()).ToCompactString(), FRotator::NormalizeAxis(Out->GetActorRotation().Yaw - Hero()->GetActorRotation().Yaw),
					*T.InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation()).ToCompactString(), FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Out->GetActorLocation() + FVector(0.f, 0.f, 150.f))));
			}
		});
		if (DoorJobs[j].Map == 2)
		{
			Add(TEXT("Doors: walk up to the dressing"), 1.0f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				APWInterior* In = GM() ? GM()->GetInterior() : nullptr;
				if (!H || !In || !GM()->IsHeroInside()) { return; }
				Check(In->GetNumDressing() >= 6, FString::Printf(TEXT("Doors: the bare walls of the place under the sky are dressed with our own banners, lamps and benches (%d)"), In->GetNumDressing()));
				float Tightest = TNumericLimits<float>::Max();
				for (const FVector& Piece : In->GetDressing())
				{
					for (const FPWInteriorSpot& Spot : In->GetFloor()) { if (Spot.Walk >= 0.f && !Spot.bHeroOnly) { Tightest = FMath::Min(Tightest, FVector::Dist2D(Spot.Location, Piece)); } }
				}
				Note(FString::Printf(TEXT("the nearest any villain's path comes to a piece of dressing is %.0f cm from its wall"), Tightest));
				// Stand back from the first banner (every third piece is one) and look at it.
				if (In->GetNumDressing() > 0)
				{
					const FVector Piece = In->GetDressing()[0];
					FVector Stand = In->GetEntry();
					float Best = TNumericLimits<float>::Max();
					for (const FPWInteriorSpot& Spot : In->GetFloor())
					{
						const float Off = FMath::Abs(FVector::Dist2D(Spot.Location, Piece) - 620.f);
						if (Spot.Walk >= 0.f && Off < Best) { Best = Off; Stand = Spot.Location; }
					}
					TeleportHero(Stand + FVector(0.f, 0.f, 100.f));
					if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(8.f, (Piece - Stand).Rotation().Yaw, 0.f)); }
				}
			});
			Add(TEXT("Doors: the dressing"), 0.3f, [this]()
			{
				if (GM() && GM()->IsHeroInside()) { Shot(TEXT("79b_door_dressing")); }
			});
		}
		if (DoorJobs[j].Kind == 1)
		{
			Add(TEXT("Doors: walk up to a case"), 0.8f, [this]()
			{
				APWPlayerCharacter* H = Hero();
				const TArray<TWeakObjectPtr<APWMissionObject>> Cases = GM() ? GM()->GetMissionObjects() : TArray<TWeakObjectPtr<APWMissionObject>>();
				if (!H || Cases.Num() == 0 || !Cases[0].IsValid() || !GM()->IsHeroInside()) { return; }
				TeleportHero(Cases[0]->GetActorLocation() + FVector(-150.f, 150.f, 50.f));
				if (AController* C = H->GetController()) { C->SetControlRotation(FRotator(-25.f, 0.f, 0.f)); }
			});
			Add(TEXT("Doors: a case"), 0.3f, [this]()
			{
				const TArray<TWeakObjectPtr<APWMissionObject>> Cases = GM() ? GM()->GetMissionObjects() : TArray<TWeakObjectPtr<APWMissionObject>>();
				if (Hero() && GM() && GM()->IsHeroInside() && Cases.Num() > 0 && Cases[0].IsValid() && Cases[0]->HasModel())
				{
					Check(Cases[0]->IsSolid() && FVector::Dist2D(Hero()->GetActorLocation(), Cases[0]->GetActorLocation()) > 60.f, FString::Printf(TEXT("A case is a thing in the way, and the hero stands beside it, not in it (%.0f cm off)"), FVector::Dist2D(Hero()->GetActorLocation(), Cases[0]->GetActorLocation())));
				}
				if (GM() && GM()->IsHeroInside() && LoadObject<USoundBase>(nullptr, TEXT("/Game/PW/Sounds/S_DoorThrough.S_DoorThrough"))) { Check(PWSound::GetNumPlayed(TEXT("DoorThrough")) > 0, FString::Printf(TEXT("Going through a mission door is heard (%d times so far; the shutter %d)"), PWSound::GetNumPlayed(TEXT("DoorThrough")), PWSound::GetNumPlayed(TEXT("Shutter")))); }
				if (GM() && GM()->IsHeroInside()) { Shot(TEXT("76b_door_case")); }
			});
		}
		Add(TEXT("Doors: inside"), 0.5f, [this, j]()
		{
			const FDoorJob& Job = DoorJobs[j];
			APWPlayerCharacter* H = Hero();
			APWInterior* In = GM() ? GM()->GetInterior() : nullptr;
			if (!H || !In || !GM()->IsHeroInside()) { return; }
			Check(In->Contains(H->GetActorLocation()) && !H->IsDead() && H->GetActorLocation().Z > In->GetEntry().Z - 100.f, FString::Printf(TEXT("Doors (%s): the hero stays inside, standing on the floor"), Job.Name));
			if (!Job.bBare) { Check(In->GetNumKeyLit() >= 2 && H->GetMesh() && H->GetMesh()->LightingChannels.bChannel1, FString::Printf(TEXT("Doors (%s): that light falls on the hero and on the villains (%d people so far)"), Job.Name, In->GetNumKeyLit())); }
			// Fight through to the back.
			for (const TWeakObjectPtr<APWEnemySpawnGroup>& Group : GM()->GetInteriorGroups())
			{
				if (!Group.IsValid() || Group.Get() == GM()->GetMissionGroup()) { continue; }
				for (APWEnemyCharacter* V : AliveMembers(Group.Get())) { UPWCombatLibrary::ApplyDamage(H, V, 100000000.f); }
			}
			if (Job.Kind == 0)
			{
				APWEnemySpawnGroup* Lair = GM()->GetMissionGroup();
				APWEnemyCharacter* Boss = Lair ? Lair->GetBoss() : nullptr;
				Check(Boss && Lair->IsIndoor() && In->Contains(Boss->GetActorLocation()), FString::Printf(TEXT("Doors (%s): the boss waits at the far end (%s)"), Job.Name, Boss ? *Boss->GetCharacterName().ToString() : TEXT("none")));
				if (Boss) { Note(FString::Printf(TEXT("the boss is %.0f m from the way in, in a straight line"), FVector::Dist(Boss->GetActorLocation(), In->GetEntry()) / 100.f)); }
				if (Boss)
				{
					// (A boss is sized to the room it waits in: its capsule, at the size it was given, stands clear of the ceiling.)
					const float Tall = Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() * 2.f;
					Check(FMath::IsNearlyEqual(Boss->GetActorScale3D().Z, Lair->IndoorBossScale, 0.01f) && (Tall * 1.25f <= Lair->IndoorBossClearance || Lair->IndoorBossScale <= 0.61f) && (!In->IsOpenAir() || Lair->IndoorBossClearance > 400.f),
						FString::Printf(TEXT("Doors (%s): the boss fits under the ceiling (%.0f cm tall at %.0f%% size, %.0f cm of room)"), Job.Name, Tall, Lair->IndoorBossScale * 100.f, FMath::Min(Lair->IndoorBossClearance, 9999.f)));
				}
				for (APWEnemyCharacter* V : AliveMembers(Lair)) { UPWCombatLibrary::ApplyDamage(H, V, 100000000.f); }
			}
			else if (Job.Kind == 1)
			{
				const TArray<TWeakObjectPtr<APWMissionObject>> Cases = GM()->GetMissionObjects();
				int32 InPlace = 0;
				for (const TWeakObjectPtr<APWMissionObject>& Case : Cases) { InPlace += (Case.IsValid() && In->Contains(Case->GetActorLocation())) ? 1 : 0; }
				Check(Cases.Num() >= 1 && InPlace == Cases.Num() && GM()->GetRecoverTarget() == Cases.Num(), FString::Printf(TEXT("Doors (%s): the cases to search are inside (%d)"), Job.Name, Cases.Num()));
				int32 Dressed = 0;
				for (const TWeakObjectPtr<APWMissionObject>& Case : Cases) { Dressed += (Case.IsValid() && Case->HasModel() && !Case->IsBomb()) ? 1 : 0; }
				Check(Dressed == Cases.Num(), FString::Printf(TEXT("Doors: the things to search are cases, our own model (%d of %d)"), Dressed, Cases.Num()));
				for (const TWeakObjectPtr<APWMissionObject>& Case : Cases) { if (Case.IsValid()) { GM()->OnObjectRecovered(Case.Get()); } }
			}
			else
			{
				APWHostage* Taken = GM()->GetHostage();
				Check(Taken && Taken->IsCaptive() && In->Contains(Taken->GetActorLocation()), FString::Printf(TEXT("Doors (%s): the hostage is held inside"), Job.Name));
				if (!Taken) { return; }
				Check(GM()->GetCaptorsLeft() == 0, FString::Printf(TEXT("Doors (%s): with the guards down nobody holds the hostage"), Job.Name));
				TeleportHero(Taken->GetActorLocation() + FVector(120.f, 0.f, -60.f));
				GM()->TryInteract(H);
				Check(Taken->IsFollowing(), FString::Printf(TEXT("Doors (%s): E frees the hostage"), Job.Name));
			}
			Check(GM()->GetObjectiveActor() == GM()->GetExitDoor() && GM()->GetExitDoor(), FString::Printf(TEXT("Doors (%s): with the job done inside, the marker points at the way out (%s)"), Job.Name, *GM()->GetMissionObjectiveText()));
			if (Job.Kind != 2) { Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact && GM()->GetMissionObjectiveText().StartsWith(TEXT("Leave by the door")), FString::Printf(TEXT("Doors (%s): the mission text says to leave by the door"), Job.Name)); }
			if (const APWMissionDoor* Out = GM()->GetExitDoor()) { TeleportHero(Out->GetStandPoint()); }
			GM()->TryInteract(H);
			const APWMissionDoor* Street = GM()->GetStreetDoor();
			const APWCityLook* Look = APWCityLook::Get(this);
			Check(!GM()->IsHeroInside() && Street && FVector::Dist(H->GetActorLocation(), Street->GetStandPoint()) < 400.f && Look && !Look->IsIndoors(),
				FString::Printf(TEXT("Doors (%s): E at the way out puts the hero back in the street by the door, under the city's sky"), Job.Name));
			if (const IConsoleVariable* Tracing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing")))
			{
				Check(Tracing->GetInt() != 0, FString::Printf(TEXT("Doors (%s): back in the street the city's own way of working out bounced light is back"), Job.Name));
			}
			if (Job.Kind == 2 && GM()->GetHostage())
			{
				Check(FVector::Dist(GM()->GetHostage()->GetActorLocation(), H->GetActorLocation()) < 600.f, FString::Printf(TEXT("Doors (%s): the hostage comes out through the door with the hero"), Job.Name));
			}
		});
		Add(TEXT("Doors: back to the captain"), 1.5f, [this, j]()
		{
			const FDoorJob& Job = DoorJobs[j];
			APWPlayerCharacter* H = Hero();
			APWContactNPC* Dask = GM() ? GM()->GetBreachContact() : nullptr;
			if (!H || !Dask || !GM()->IsMissionInside()) { return; }
			Check(!GM()->IsHeroInside() && H->GetActorLocation().Z > -2000.f && H->GetActorLocation().Z < 20000.f && !H->IsDead(), FString::Printf(TEXT("Doors (%s): the hero is still on the street a moment later"), Job.Name));
			H->BreakFree(5.f);
			TeleportHero(Dask->GetActorLocation() + Dask->GetActorForwardVector() * 180.f);
		});
		Add(TEXT("Doors: hand in"), DoorJobs[j].Kind == 2 ? 3.0f : 1.0f, [this, j]()
		{
			const FDoorJob& Job = DoorJobs[j];
			APWPlayerCharacter* H = Hero();
			APWContactNPC* Dask = GM() ? GM()->GetBreachContact() : nullptr;
			if (!H || !Dask || !GM()->IsMissionInside()) { return; }
			const int32 Before = GM()->GetDoorJobsDone();
			Check(GM()->GetMissionState() == EPWMissionState::ReturnToContact, FString::Printf(TEXT("Doors (%s): the job is ready to hand in (%s)"), Job.Name, *GM()->GetMissionObjectiveText()));
			H->BreakFree(5.f);
			TeleportHero(Dask->GetActorLocation() + Dask->GetActorForwardVector() * 180.f);
			GM()->TryInteract(H);
			int32 Left = 0;
			for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Left += It->IsIndoor() ? 1 : 0; }
			Check(GM()->GetMissionState() == EPWMissionState::Complete && GM()->GetDoorJobsDone() == Before + 1 && !GM()->GetInterior() && !GM()->GetStreetDoor() && !GM()->GetExitDoor() && Left == 0,
				FString::Printf(TEXT("Doors (%s): the captain pays out, and the inside and its doors are cleared away"), Job.Name));
			RefillHero();
		});
	}
	Add(TEXT("Doors: dropping a job"), 1.2f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		APWContactNPC* Dask = GM() ? GM()->GetBreachContact() : nullptr;
		if (!H || !Dask) { return; }
		TeleportHero(Dask->GetActorLocation() + Dask->GetActorForwardVector() * 180.f);
		GM()->ForceDoorKind = 0;
		GM()->ForceInterior = 1;
		APWInterior::bForceBare = false;
		GM()->TryInteract(H);
	});
	Add(TEXT("Doors: defeated inside"), 10.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APWMissionDoor* Door = GM() ? GM()->GetStreetDoor() : nullptr;
		if (!H || !Door || !GM()->IsInteriorPopulated()) { return; }
		TeleportHero(Door->GetStandPoint());
		GM()->TryInteract(H);
		Check(GM()->IsHeroInside(), TEXT("Doors: inside again for the last checks"));
		// What a defeat does: the hero is put back at the city's start point.
		TeleportHero(Door->GetStandPoint());
	});
	Add(TEXT("Doors: back on the street"), 1.0f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APWMissionDoor* Door = GM() ? GM()->GetStreetDoor() : nullptr;
		const APWCityLook* Look = APWCityLook::Get(this);
		if (!H || !Door || !GM()->GetInterior()) { return; }
		Check(!GM()->IsHeroInside() && Look && !Look->IsIndoors(), TEXT("Doors: a hero who is back in the city without using the door gets the city's sky back"));
		GM()->TryInteract(H);
		Check(GM()->IsHeroInside(), TEXT("Doors: the door still lets the hero back in to finish the job"));
		GM()->AbandonMission();
		int32 Left = 0;
		for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Left += It->IsIndoor() ? 1 : 0; }
		Check(!GM()->IsHeroInside() && !GM()->GetInterior() && Left == 0 && H->GetActorLocation().Z > -2000.f && Look && !Look->IsIndoors(), TEXT("Doors: dropping the job while inside puts the hero back on the street and clears the inside away"));
		GM()->ForceDoorKind = -1;
		GM()->ForceInterior = -1;
		RefillHero();
		{
			int32 Huddled = 0;
			for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It) { Huddled += It->GetNumFacingIn(); }
			Check(Huddled > 0, FString::Printf(TEXT("A gang stands in a huddle: those round its outside were put down facing in (%d villains)"), Huddled));
		}
		Check(APWContactNPC::GetTotalNotices() > 0, FString::Printf(TEXT("Contacts turn to a hero who walks up to them (%d times this run, %d with a greeting)"), APWContactNPC::GetTotalNotices(), APWContactNPC::GetTotalGreets()));
		if (!UPWAssetSettings::Get()->Contact.GreetAnim.IsNull() && UPWAssetSettings::Get()->Contact.GreetAnim.LoadSynchronous()) { Check(APWContactNPC::GetTotalGreets() > 0, TEXT("A contact with a greeting gives it")); }
		if (UPWAssetSettings::Get()->WatchContact.GreetAnim.LoadSynchronous())
		{
			// (Her greeting and gestures are fitted from another library by Tools/import_mixamo.py; they are not on every PC.)
			int32 WithGestures = 0, Played = 0;
			for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
			{
				if (It->GetNumIdleGestures() > 0) { ++WithGestures; Played += It->PlayIdleGesture() ? 1 : 0; }
			}
			Check(WithGestures > 0 && Played == WithGestures, FString::Printf(TEXT("A contact with waiting gestures plays one (%d of %d)"), Played, WithGestures));
		}
		else
		{
			Note(TEXT("the fitted greeting for the watch contact is not on this PC: she only turns to the hero"));
		}
		Check(APWEnemyAIController::GetTotalWatches() > 0, FString::Printf(TEXT("Villains turn to watch a hero who comes near but not near enough to fight (%d times this run)"), APWEnemyAIController::GetTotalWatches()));
	});
}

// ---------------------------------------------------------------------------
// Zones
// ---------------------------------------------------------------------------

void UPWSelfTestSubsystem::AddZoneChecks()
{
	Add(TEXT("Zones: the list and the city's stop"), 1.f, [this]()
	{
		UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(GetWorld());
		APWGameMode* Mode = GM();
		if (!Zones || !Mode) { Check(false, TEXT("Zones: the zone list exists")); return; }
		const FPWZoneDef* City = UPWZoneSubsystem::Find(UPWZoneSubsystem::CityId);
		const FPWZoneDef* Junction = UPWZoneSubsystem::Find(FName(TEXT("Junction")));
		Check(City && Junction && Junction->Builder && Mode->IsCityZone(), TEXT("Zones: the city and Kestrel Junction are on the list, and this is the city"));
		// Travel pictures: every zone on a line has a picture named for it, each is shown only when its file is on this
		// PC, and the card comes down again.
		{
			int32 Named = 0, Lines = 0, Found = 0, Wrong = 0;
			for (const FPWZoneDef& Def : UPWZoneSubsystem::All())
			{
				if (Def.bTestOnly) { continue; }
				++Lines;
				const TCHAR* File = UPWZoneSubsystem::ArtFileFor(Def.ZoneId);
				Named += File ? 1 : 0;
				const bool bOnDisk = File && FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("PW/UI/LoadingScreens/PNG") / File);
				const bool bShown = Zones->GetZoneArt(Def.ZoneId) != nullptr;
				Found += bShown ? 1 : 0;
				Wrong += bShown != bOnDisk ? 1 : 0;
			}
			Check(Named == Lines && Wrong == 0, FString::Printf(TEXT("Zones: all %d zones have a travel picture named (%d on this PC), and the plain card stands in for a missing one"), Lines, Found));
			Mode->HoldTravelCardForTest(UPWZoneSubsystem::CityId);
			FString Title;
			const bool bUp = Mode->GetTravelCover(Title) >= 1.f && Mode->GetTravelZone() == UPWZoneSubsystem::CityId;
			Mode->HoldTravelCardForTest(NAME_None);
			Check(bUp && Mode->GetTravelCover(Title) <= 0.f, TEXT("Zones: the travel card can be held up for a zone and comes down again"));
		}
		// A pack's level is left as it came unless its zone asks; Neo Meridian asks for a darker, paler night.
		if (const FPWZoneDef* Neon = UPWZoneSubsystem::Find(FName(TEXT("LumenRow"))))
		{
			Check(Neon->Exposure < 0.f && Neon->Colour < 1.f && Neon->HazeDim < 1.f && City->Exposure == 0.f && City->Colour == 1.f,
				FString::Printf(TEXT("Zones: Neo Meridian is toned down (%.1f stops, colour %.2f, haze %.2f) and the city is left alone"), Neon->Exposure, Neon->Colour, Neon->HazeDim));
		}
		// Every way out of every zone leads to a spot its far end promises.
		int32 Ways = 0, Sound = 0;
		TSet<FName> Ids;
		for (const FPWZoneDef& Def : UPWZoneSubsystem::All())
		{
			Ids.Add(Def.ZoneId);
			for (const FPWZoneConnection& Way : Def.Connections)
			{
				const FPWZoneDef* Far = UPWZoneSubsystem::Find(Way.ToZone);
				++Ways;
				Sound += (Far && Far->Arrivals.Contains(Way.ToAnchor) && Def.Arrivals.Contains(Way.FromAnchor) && Far->Arrivals.Contains(Far->SafeArrival)) ? 1 : 0;
			}
		}
		Check(Ways >= 2 && Sound == Ways && Ids.Num() == UPWZoneSubsystem::All().Num(), FString::Printf(TEXT("Zones: every zone has its own name and all %d ways between them lead somewhere (%d do)"), Ways, Sound));
		const FPWZoneAnchor* Station = Mode->FindZoneAnchor(UPWZoneSubsystem::CityStation);
		const APWTransitStop* Stop = Mode->FindStop(UPWZoneSubsystem::CityStation);
		FHitResult Ground;
		const bool bGround = Station && GetWorld()->LineTraceSingleByChannel(Ground, Station->Location + FVector(0, 0, 200), Station->Location - FVector(0, 0, 300), ECC_WorldStatic);
		Check(Station && Stop && bGround, FString::Printf(TEXT("Zones: the city has a stop on the line, standing on solid ground (%s)"), Station ? *Station->Location.ToCompactString() : TEXT("none")));
		Check(Stop && Stop->GetToZone() == FName(TEXT("Junction")) && Stop->GetDestinationName() == TEXT("Kestrel Junction"), TEXT("Zones: the city's stop leads to Kestrel Junction"));
		FString Why;
		Check(!Zones->Preflight(FName(TEXT("ProbeAbsent")), FName(TEXT("Nowhere")), Why) && Why.Contains(TEXT("not installed")), FString::Printf(TEXT("Zones: a zone whose pack is missing is refused before leaving (\"%s\")"), *Why));
		Check(!Zones->Preflight(FName(TEXT("Junction")), FName(TEXT("NoSuchStop")), Why) && !Zones->Preflight(FName(TEXT("Nowhere")), NAME_None, Why), TEXT("Zones: a stop or a zone that does not exist is refused before leaving"));
		FString Title;
		Check(!Mode->IsArriving() && !Mode->IsDeparting() && Mode->GetTravelCover(Title) == 0.f, TEXT("Zones: no travel card is up while the hero is simply in the city"));
		// A hero from before there were zones has none saved: that reads as the city.
		UPWSaveGame* Old = NewObject<UPWSaveGame>();
		Check(Old->ZoneId.IsNone() && Old->DoorSpot.IsZero(), TEXT("Zones: a save from before zones has no zone and no door"));
		const UPWSaveGame* Now = HeroState() ? HeroState()->MakeSnapshot() : nullptr;
		Check(Now && Now->ZoneId == UPWZoneSubsystem::CityId && Now->HeroLevel == HeroState()->GetHeroLevel() && Now->Powers.Num() == HeroState()->GetPowers().Num(),
			TEXT("Zones: the hero as carried between zones has their level, powers and the city as their zone"));
	});
}

// A look round whatever zone the game was started in (the level and ?zone= are given on the command line):
// arrival, each gang corner, the contact and the stop, with pictures and the frame rate at each.
// Pictures of a zone's gate to the junction from outside it: started straight in the zone, for looking at, not for passing.
void UPWSelfTestSubsystem::AddCardLookSteps()
{
	// The travel card of every zone that has a picture, held up and photographed.
	Add(TEXT("Card look: arrive"), 12.f, [this]() {});
	for (const FPWZoneDef& Def : UPWZoneSubsystem::All())
	{
		const FName Id = Def.ZoneId;
		if (!UPWZoneSubsystem::ArtFileFor(Id)) { continue; }
		Add(TEXT("Card look: held up"), 0.5f, [this, Id]() { if (GM()) { GM()->HoldTravelCardForTest(Id); } });
		Add(TEXT("Card look: seen"), 1.5f, [this, Id]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			Note(FString::Printf(TEXT("LOOK card %s: %s"), *Id.ToString(), Z && Z->GetZoneArt(Id) ? TEXT("its picture") : TEXT("no picture on this PC, the plain card")));
			Shot(*FString::Printf(TEXT("L_C_%s"), *Id.ToString()));
		});
	}
	Add(TEXT("Card look: down"), 1.f, [this]() { if (GM()) { GM()->HoldTravelCardForTest(NAME_None); } });
}

void UPWSelfTestSubsystem::AddNationFightSteps()
{
	Add(TEXT("Nation fight: arrive"), 14.f, [this]()
	{
		Check(GM() && !GM()->IsArriving() && Hero(), TEXT("the hero has arrived"));
	});
	Add(TEXT("Nation fight: the pair comes"), 3.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || !GM()) { return; }
		// Nobody else joins in: this is about these two.
		for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { if (It->GetTeamId() != H->GetTeamId()) { It->Destroy(); } }
		RefillHero();
		NationHealthBefore = H->GetHealth();
		NationArrowsBefore = APWProjectile::ModelsFlown;
		const FVector Ahead = H->GetActorLocation() + FRotator(0.f, H->GetControlRotation().Yaw, 0.f).Vector() * 1100.f;
		NationPair.Reset();
		const EPWFaction Side = bGhostProbe ? EPWFaction::GhostLegion : EPWFaction::FirstNation;
		const FString SideName = APWEnemyCharacter::GetFactionName(Side);
		const TCHAR* SideKind = bGhostProbe ? TEXT("GhostLegion") : TEXT("FirstNation");
		for (APWEnemyCharacter* Warrior : GM()->SpawnNationPair(Ahead, 1, 420.f, Side)) { NationPair.Add(Warrior); }
		Check(NationPair.Num() == 2, FString::Printf(TEXT("one who shoots and one who closes in, of the %s, stand before the hero (%d came)"), *SideName, NationPair.Num()));
		const UPWAssetSettings* Settings = UPWAssetSettings::Get();
		for (int32 i = 0; i < NationPair.Num(); ++i)
		{
			APWEnemyCharacter* V = NationPair[i].Get();
			if (!V) { continue; }
			int32 Pieces = 0, Cloth = 0;
			TArray<USceneComponent*> Kids;
			V->GetMesh()->GetChildrenComponents(true, Kids);
			for (const USceneComponent* Kid : Kids) { if (Kid->ComponentHasTag(TEXT("PWLookPiece"))) { ++Pieces; Cloth += Kid->GetClass()->GetName().Contains(TEXT("Cloth")) ? 1 : 0; } }
			const bool bHasLook = Settings->VillainLooks.IsValidIndex(V->GetVillainLook());
			Note(FString::Printf(TEXT("NATION %s: rank %s, look %d, model %s, %d pieces (%d cloth), %d attacks, %d flinches, %d falls, health %.0f, reach %.0f, capsule %.0f"),
				*V->GetCharacterName().ToString(), *V->GetRankName(), V->GetVillainLook(), *GetNameSafe(V->GetMesh()->GetSkeletalMeshAsset()), Pieces, Cloth,
				V->GetNumSimpleAttacks(), V->GetNumSimpleHits(), V->GetNumSimpleDeaths(), V->GetMaxHealth(), V->GetAttackRange(), V->GetSimpleCollisionHalfHeight()));
			Check(V->GetFaction() == Side && V->GetTeamId() != H->GetTeamId(), FString::Printf(TEXT("%s is of the %s and against the hero"), *V->GetCharacterName().ToString(), *SideName));
			if (bHasLook)
			{
				const FPWVillainLook& Look = Settings->VillainLooks[V->GetVillainLook()];
				// (A warrior is either built of separate pieces or, like the huntress, one whole body.)
				Check(Look.Kind.ToString().StartsWith(SideKind) && Pieces == Look.Visual.Parts.Num() + Look.Visual.Attachments.Num() && V->GetMesh()->GetSkeletalMeshAsset() && V->GetNumSimpleAttacks() > 0 && V->GetNumSimpleDeaths() > 0,
					FString::Printf(TEXT("%s wears a %s body of %d pieces with its own attacks and falls"), *V->GetCharacterName().ToString(), *SideName, Pieces));
				// What is held may move with the attack (the bowstring, the arrow in the fingers).
				int32 Wanted = 0, Moving = 0;
				for (const FPWAttachment& Thing : Look.Visual.Attachments) { Wanted += (Thing.Mesh.LoadSynchronous() && Thing.ActionAnim.LoadSynchronous()) ? 1 : 0; }
				for (USceneComponent* Kid : Kids) { const UPWHeldMesh* Held = Cast<UPWHeldMesh>(Kid); Moving += (Held && Held->HasAction()) ? 1 : 0; }
				Check(Wanted == Moving, FString::Printf(TEXT("%s holds %d things that move with the attack (%d written down)"), *V->GetCharacterName().ToString(), Moving, Wanted));
			}
			else
			{
				Note(TEXT("NATION (the character pack is not installed: the usual body stands in)"));
			}
		}
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-4.f, (Ahead - H->GetActorLocation()).Rotation().Yaw, 0.f)); }
	});
	// Seen from the hero's own camera, then from a camera beside each warrior in turn (0 the archer, 1 the axe).
	const auto Beside = [this](int32 Who, float Back, float Aside)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (!PC || !Hero() || !NationPair.IsValidIndex(Who) || !NationPair[Who].IsValid()) { return; }
		const FVector At = NationPair[Who]->GetActorLocation();
		const FVector ToHero = (Hero()->GetActorLocation() - At).GetSafeNormal2D();
		const FVector Eye = At + ToHero * Back + FVector(-ToHero.Y, ToHero.X, 0.f) * Aside + FVector(0.f, 0.f, 30.f);
		const FVector Aim = At + ToHero * 60.f + FVector(0.f, 0.f, 10.f);
		if (ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform((Aim - Eye).Rotation(), Eye)))
		{
			if (UCameraComponent* Lens = Cam->GetCameraComponent()) { Lens->SetConstraintAspectRatio(false); Lens->SetFieldOfView(55.f); }
			PC->SetViewTarget(Cam);
		}
	};
	Add(TEXT("Nation fight: picture"), 1.2f, [this]() { Shot(TEXT("N_1_come")); });
	Add(TEXT("Nation fight: camera"), 0.1f, [Beside]() { Beside(0, 330.f, 260.f); });
	Add(TEXT("Nation fight: picture"), 1.2f, [this]() { Shot(TEXT("N_2_archer")); });
	Add(TEXT("Nation fight: picture"), 0.9f, [this]() { Shot(TEXT("N_2_archer_b")); });
	Add(TEXT("Nation fight: picture"), 0.9f, [this]() { Shot(TEXT("N_2_archer_c")); });
	Add(TEXT("Nation fight: camera"), 0.1f, [Beside]() { Beside(1, 120.f, 420.f); });
	Add(TEXT("Nation fight: picture"), 1.0f, [this]() { Shot(TEXT("N_3_axe")); });
	Add(TEXT("Nation fight: picture"), 0.7f, [this]() { Shot(TEXT("N_3_axe_b")); });
	Add(TEXT("Nation fight: picture"), 0.7f, [this]() { Shot(TEXT("N_3_axe_c")); });
	Add(TEXT("Nation fight: picture"), 2.f, [this]() { Shot(TEXT("N_4_fight")); });
	Add(TEXT("Nation fight: they have fought"), 4.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!H || NationPair.Num() < 2 || !NationPair[0].IsValid() || !NationPair[1].IsValid()) { return; }
		const float Lost = NationHealthBefore - H->GetHealth();
		const int32 Arrows = APWProjectile::ModelsFlown - NationArrowsBefore;
		const float AxeAway = FVector::Dist2D(NationPair[1]->GetActorLocation(), H->GetActorLocation());
		const float BowAway = FVector::Dist2D(NationPair[0]->GetActorLocation(), H->GetActorLocation());
		Note(FString::Printf(TEXT("NATION after 13 s: hero lost %.0f health, %d arrows flew, the axe is %.0f away and the archer %.0f"), Lost, Arrows, AxeAway, BowAway));
		Check(Lost > 0.f, FString::Printf(TEXT("the First Nation pair hurt the hero (%.0f health)"), Lost));
		Check(AxeAway < 420.f, FString::Printf(TEXT("the axe walked up to the hero (%.0f away)"), AxeAway));
		Check(BowAway > 300.f, FString::Printf(TEXT("the archer kept her distance (%.0f away)"), BowAway));
		if (!bGhostProbe && UPWAssetSettings::Get()->VillainLooks.IsValidIndex(NationPair[0]->GetVillainLook()))
		{
			Check(Arrows > 0, FString::Printf(TEXT("the archer's shots fly as arrows (%d)"), Arrows));
		}
		// A flinch each, then the hero wins.
		for (const TWeakObjectPtr<APWEnemyCharacter>& V : NationPair) { UPWCombatLibrary::ApplyDamage(H, V.Get(), 5.f); }
	});
	Add(TEXT("Nation fight: flinch picture"), 0.35f, [this]() { Shot(TEXT("N_6_flinch")); });
	Add(TEXT("Nation fight: camera"), 0.1f, [Beside]() { Beside(0, 330.f, 260.f); });
	Add(TEXT("Nation fight: the hero wins"), 1.f, [this]()
	{
		for (const TWeakObjectPtr<APWEnemyCharacter>& V : NationPair) { if (V.IsValid() && Hero()) { UPWCombatLibrary::ApplyDamage(Hero(), V.Get(), 100000.f); } }
	});
	Add(TEXT("Nation fight: picture"), 0.8f, [this]() { Shot(TEXT("N_7_falling")); });
	Add(TEXT("Nation fight: camera"), 0.1f, [Beside]() { Beside(1, 150.f, 420.f); });
	Add(TEXT("Nation fight: down"), 2.5f, [this]()
	{
		int32 Down = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& V : NationPair) { Down += (!V.IsValid() || V->IsDead()) ? 1 : 0; }
		Check(Down == 2, FString::Printf(TEXT("both First Nation warriors can be defeated (%d of 2 down)"), Down));
		Shot(TEXT("N_8_down"));
	});
}

void UPWSelfTestSubsystem::AddGateLookSteps()
{
	Add(TEXT("Gate look: arrive"), 14.f, [this]()
	{
		Check(GM() && !GM()->IsArriving() && Hero(), FString::Printf(TEXT("the hero has arrived in %s"), GM() ? *GM()->GetZoneName() : TEXT("?")));
	});
	Add(TEXT("Gate look: settled"), 14.f, [this]()
	{
		APWGameMode* Mode = GM();
		const APWTransitStop* Gate = nullptr;
		for (const TWeakObjectPtr<APWTransitStop>& Stop : Mode ? Mode->GetTransitStops() : TArray<TWeakObjectPtr<APWTransitStop>>())
		{
			if (Stop.IsValid() && Stop->IsGate()) { Gate = Stop.Get(); break; }
		}
		Check(Gate != nullptr, TEXT("the zone has a gate to the junction"));
		if (!Gate || !Hero()) { return; }
		Note(FString::Printf(TEXT("LOOK gate in %s: %s, at %s"), *Mode->GetZoneName(), Gate->IsGrandGate() ? TEXT("full size") : TEXT("a smaller ring"), *Gate->GetActorLocation().ToCompactString()));
		// The hero stands on the dais, as on arriving, a little off its middle so the ring shows behind.
		const FVector Across = Gate->GetActorRotation().RotateVector(FVector(0.f, 1.f, 0.f));
		Hero()->AddDamageResistance(0.99f, 120.f);
		TeleportHero(Gate->GetActorLocation() - Across * 60.f + FVector(0.f, 0.f, 40.f));
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(10.f, Across.Rotation().Yaw + 20.f, 0.f)); }
	});
	Add(TEXT("Gate look: from the dais"), 2.f, [this]() { Shot(TEXT("L_G0_dais")); });
	// Then from outside: a camera of its own, pulled in front of anything between it and the gate.
	static const FVector Views[4] = { FVector(-300.f, -1400.f, 280.f), FVector(1300.f, -500.f, 320.f), FVector(-900.f, -2600.f, 650.f), FVector(-1500.f, 600.f, 380.f) };
	for (int32 i = 0; i < 4; ++i)
	{
		Add(TEXT("Gate look: camera"), 0.5f, [this, i]()
		{
			APWGameMode* Mode = GM();
			const APWTransitStop* Gate = nullptr;
			for (const TWeakObjectPtr<APWTransitStop>& Stop : Mode ? Mode->GetTransitStops() : TArray<TWeakObjectPtr<APWTransitStop>>())
			{
				if (Stop.IsValid() && Stop->IsGate()) { Gate = Stop.Get(); break; }
			}
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (!Gate || !PC) { return; }
			const FVector Aim = Gate->GetActorLocation() + Gate->GetActorRotation().RotateVector(FVector(0.f, 250.f, 0.f)) + FVector(0.f, 0.f, Gate->IsGrandGate() ? 620.f : 380.f);
			FVector Eye = Gate->GetActorLocation() + Gate->GetActorRotation().RotateVector(Views[i] * (Gate->IsGrandGate() ? 1.5f : 1.f));
			FHitResult Hit;
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(Gate);
			Params.AddIgnoredActor(Hero());
			if (GetWorld()->LineTraceSingleByChannel(Hit, Aim, Eye, ECC_Visibility, Params)) { Eye = Hit.ImpactPoint + (Aim - Eye).GetSafeNormal() * 80.f; }
			ACameraActor* Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform((Aim - Eye).Rotation(), Eye));
			if (Cam)
			{
				if (UCameraComponent* Lens = Cam->GetCameraComponent()) { Lens->SetConstraintAspectRatio(false); Lens->SetFieldOfView(80.f); }
				PC->SetViewTarget(Cam);
				Note(FString::Printf(TEXT("LOOK gate view %d from %.0f m"), i + 1, FVector::Dist(Eye, Aim) / 100.f));
			}
		});
		Add(TEXT("Gate look: seen"), 2.f, [this, i]() { Shot(FString::Printf(TEXT("L_G%d_outside"), i + 1)); });
	}
}

// ---------------------------------------------------------------------------
// The zone's film
// ---------------------------------------------------------------------------

void UPWSelfTestSubsystem::AddCrossingSteps()
{
	auto Stage = [this]() -> APWCrossing* { return GM() ? Cast<APWCrossing>(GM()->GetStoryStage()) : nullptr; };
	// Puts the hero where the story wants them next, as walking there would.
	auto Stand = [this, Stage]()
	{
		APWCrossing* Story = Stage();
		const FPWArcNode* Node = Story ? Story->GetArc().FindNode(Story->GetState().Node) : nullptr;
		if (Node) { TeleportHero(Story->GetSitePlace(Node->Anchor) + FVector(0.f, 0.f, 100.f)); }
	};
	// Takes one way out, as the number key would, then goes to where the next scene is.
	auto Take = [this, Stage, Stand](const TCHAR* Edge)
	{
		const FName EdgeId(Edge);
		Add(*FString::Printf(TEXT("Crossing: %s"), Edge), 0.45f, [this, Stage, Stand, EdgeId]()
		{
			APWCrossing* Story = Stage();
			if (!Story) { Check(false, TEXT("the story is running")); return; }
			Story->SkipLines();
			const FName From = Story->GetState().Node;
			if (!Story->ChooseEdge(EdgeId)) { Check(false, FString::Printf(TEXT("%s can be taken from %s (at its place: %d)"), *EdgeId.ToString(), *From.ToString(), Story->IsAtGoal() ? 1 : 0)); }
			Stand();
		});
	};

	Add(TEXT("Crossing: the landing"), 14.f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { Check(false, TEXT("Mercy's Reach has the Last Ferry landing and its story")); return; }
		H->SetMaxVitals(6000.f, H->GetMaxEndurance(), true);
		Check(Story->IsReady() && Story->GetLoadErrors().Num() == 0 && Story->GetNumSites() == 13, FString::Printf(TEXT("the landing stands with a site for every scene (%d sites, %s)"), Story->GetNumSites(), Story->GetLoadErrors().Num() > 0 ? *Story->GetLoadErrors()[0] : TEXT("no faults")));
		Note(FString::Printf(TEXT("CROSSING %d pieces from the packs stand at %s"), Story->GetNumPieces(), *Story->GetOrigin().ToCompactString()));
		Check(Story->GetNamed().Num() == 6, FString::Printf(TEXT("June, Felix, Cal, Bea, Longstrike and Dev are there (%d)"), Story->GetNamed().Num()));
		Check(!Story->IsStarted() && !Story->IsWreckShown(), TEXT("nothing has happened yet: no wreck on the ramp"));
		const FPWMasteryZone* Zone = UPWMasterySubsystem::Get(this) ? UPWMasterySubsystem::Get(this)->Find(FName(TEXT("Canyon"))) : nullptr;
		Check(Zone && !Zone->IsGateLive() && !Zone->Unbound.ContainsByPredicate([](const FString& Why) { return Why.Contains(TEXT("A01")); }), TEXT("Zone Mastery knows A01 can be played, and still holds the lock off for the stories that cannot"));
		TeleportHero(Story->GetOrigin() + FVector(-600.f, 2600.f, 500.f));
		if (AController* PC = H->GetController()) { PC->SetControlRotation(FRotator(-14.f, -84.f, 0.f)); }
	});
	Add(TEXT("Crossing: the landing, seen"), 1.5f, [this, Stage]()
	{
		Shot(TEXT("C_0_landing"));
		if (!Stage() || !Hero()) { return; }
		TeleportHero(Stage()->GetOrigin() + FVector(0.f, 3800.f, 3600.f));
		if (Hero()->GetController()) { Hero()->GetController()->SetControlRotation(FRotator(-38.f, -90.f, 0.f)); }
	});
	Add(TEXT("Crossing: the landing, from above"), 0.25f, [this, Stage, Stand]()
	{
		Shot(TEXT("C_0b_above"));
		Stand();
		if (Hero() && Hero()->GetController()) { Hero()->GetController()->SetControlRotation(FRotator(-8.f, -60.f, 0.f)); }
	});
	Add(TEXT("Crossing: June's offer"), 1.2f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { return; }
		Check(Story->IsOffering(H), TEXT("standing by the booth, the hero is offered a word with June"));
		Shot(TEXT("C_1_offer"));
		TArray<FString> Ways;
		Story->GetChoices(Ways);
		Check(Ways.Num() == 0, TEXT("the story does not begin by walking past"));
		H->OnInteractForTest();
		Check(Story->IsStarted(), TEXT("the use key begins it"));
	});
	Add(TEXT("Crossing: June speaks"), 1.5f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		FString Who, Words;
		Check(Story->GetCaption(Who, Words) && Who == TEXT("June Vale") && !Words.IsEmpty(), FString::Printf(TEXT("June speaks first, in words on the screen (%d letters)"), Words.Len()));
		Shot(TEXT("C_2_june"));
		Story->SkipLines();
	});
	Add(TEXT("Crossing: the offer's choices"), 0.5f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { return; }
		TArray<FString> Ways;
		Story->GetChoices(Ways);
		Check(Ways.Num() == 2, FString::Printf(TEXT("then the hero may take the watch or ask for a minute (%d choices)"), Ways.Num()));
		Shot(TEXT("C_3_choices"));
		// The second number key, as a player would press it: "Give me a minute."
		Check(GM()->StoryChoice(1) && Story->GetState().Node == FName(TEXT("later")), TEXT("a number key answers; asking for a minute costs nothing"));
	});
	Take(TEXT("MR_later_O1"));
	Add(TEXT("Crossing: the impact"), 3.f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->GetState().Node == FName(TEXT("impact")) && Story->IsInScene() && Story->IsWreckShown(), TEXT("the empty ferry hits the landing, as a scene with its own camera"));
		Check(Story->GetSecondsLeft() < 0.f, TEXT("no clock runs during the first mission"));
		Shot(TEXT("C_4_impact"));
	});
	Add(TEXT("Crossing: the impact, second shot"), 5.f, [this]() { Shot(TEXT("C_5_impact2")); });
	Take(TEXT("MR_impact_O1"));
	Take(TEXT("MR_near_O1"));
	Add(TEXT("Crossing: the compare"), 0.6f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Story->SkipLines();
		Check(Story->GetState().Evidence.Contains(FName(TEXT("EV01"))) && Story->GetState().Get(TEXT("nearWeld")) == TEXT("yes"), TEXT("recording the weld files the first evidence"));
	});
	Add(TEXT("Crossing: the compare, seen"), 0.4f, [this]() { Shot(TEXT("C_6_compare")); });
	// The wrong answer first: the story corrects it and loses nothing.
	Take(TEXT("MR_far_O2"));
	Take(TEXT("MR_paint_O1"));
	Take(TEXT("MR_match_O1"));
	Take(TEXT("MR_desk_O1"));
	Add(TEXT("Crossing: the clock"), 2.5f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		if (!Story || !PS) { return; }
		Story->SkipLines();
		Check(Story->GetState().Completed.Contains(FName(TEXT("M001"))) && PS->GetStoryFacts().FindRef(FName(TEXT("MR_A01_node"))) == TEXT("signal"), TEXT("the first mission is done and the hero's place is in the saved record"));
		Check(Story->GetState().Get(TEXT("clock")) == TEXT("timed") && Story->GetSecondsLeft() > 600.f && Story->GetSecondsLeft() <= 660.f, FString::Printf(TEXT("taking the dock call starts eleven minutes (%.0f s left)"), Story->GetSecondsLeft()));
	});
	Add(TEXT("Crossing: the clock runs"), 2.f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->IsClockRunning() && Story->GetSecondsLeft() < 659.f, FString::Printf(TEXT("it runs while the hero has the controls (%.1f s left)"), Story->GetSecondsLeft()));
		Shot(TEXT("C_7_clock"));
	});
	Take(TEXT("MR_signal_O1"));
	Take(TEXT("MR_split_O1"));
	Take(TEXT("MR_brace_O1"));
	Take(TEXT("MR_brace2_O1"));
	Add(TEXT("Crossing: six o'clock"), 4.f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->GetState().Get(TEXT("ramp")) == TEXT("braced") && Story->GetState().Get(TEXT("hold")) == TEXT("player") && Story->GetSecondsLeft() < 0.f, TEXT("bracing the ramp in time settles the dock, and the clock is over"));
		Check(!Story->IsWreckShown(), TEXT("when the minute turns, the boat that hit the landing is gone"));
		Shot(TEXT("C_8_six"));
	});
	Take(TEXT("MR_braced_O1"));
	Take(TEXT("MR_dent_O1"));
	Take(TEXT("MR_cold_O1"));
	Take(TEXT("MR_food_O1"));
	Take(TEXT("MR_food2_O1"));
	Take(TEXT("MR_pieces_O1"));
	Take(TEXT("MR_invoice_O1"));
	Take(TEXT("MR_counter_O1"));
	Take(TEXT("MR_regular_O1"));
	Take(TEXT("MR_cups_O1"));
	Take(TEXT("MR_speak_O1"));
	Take(TEXT("MR_hook_O1"));
	Take(TEXT("MR_pilot_O1"));
	Take(TEXT("MR_tool_O1"));
	Add(TEXT("Crossing: where the pilot waits"), 0.5f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Story->SkipLines();
		TArray<FString> Ways;
		Story->GetChoices(Ways);
		Check(Ways.Num() == 1 && Ways[0].Contains(TEXT("ramp")), FString::Printf(TEXT("with the ramp saved, the pilot is met at the ramp and nowhere else (%s)"), Ways.Num() > 0 ? *Ways[0] : TEXT("no way offered")));
		Check(Story->GetState().Get(TEXT("priority")) == TEXT("food") && Story->GetState().Get(TEXT("coldFavor")) == TEXT("yes") && Story->GetState().Get(TEXT("witness")) == TEXT("yes"), TEXT("the choices at the ice plant and the diner are remembered"));
	});
	Take(TEXT("MR_where_O1"));
	Add(TEXT("Crossing: Longstrike"), 0.8f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		const TWeakObjectPtr<APWPedestrian>* Pilot = Story->GetNamed().Find(TEXT("Longstrike"));
		Check(Pilot && Pilot->IsValid() && !(*Pilot)->IsHidden() && FVector::Dist2D((*Pilot)->GetActorLocation(), Story->GetSitePlace(FName(TEXT("Ramp")))) < 600.f, TEXT("Longstrike is at the shore winch"));
		Shot(TEXT("C_9_pilot"));
	});
	Take(TEXT("MR_onRamp_O1"));
	Take(TEXT("MR_click_O2"));
	Take(TEXT("MR_listen_O1"));
	Take(TEXT("MR_truth_O1"));
	Take(TEXT("MR_crew_O1"));
	// Asking for a clip is refused, and the story goes on.
	Take(TEXT("MR_terms_O2"));
	Take(TEXT("MR_noTape_O1"));
	Take(TEXT("MR_consent_O1"));
	Take(TEXT("MR_studio_O1"));
	Take(TEXT("MR_proof_O1"));
	Take(TEXT("MR_decision_O1"));
	Take(TEXT("MR_air_O1"));
	Take(TEXT("MR_close_O1"));
	Add(TEXT("Crossing: the last scene"), 0.6f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->GetState().Node == FName(TEXT("end")) && !Story->IsDone() && Story->GetState().Get(TEXT("warningMode")) == TEXT("public") && Story->GetState().Get(TEXT("publicNotice")) == TEXT("yes") && Story->GetState().Get(TEXT("consent")) == TEXT("yes"),
			FString::Printf(TEXT("the warning went out in public with the witness's consent (at %s)"), *Story->GetState().Node.ToString()));
	});
	Take(TEXT("MR_end_O1"));
	Add(TEXT("Crossing: finished"), 0.8f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
		const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Canyon"))) : nullptr;
		if (!Story || !PS || !Zone) { return; }
		Check(Story->IsDone() && Story->GetState().Completed.Num() == 6 && Story->GetState().Get(TEXT("arcComplete")) == TEXT("yes"), FString::Printf(TEXT("The Last Crossing is finished, all six missions (%d)"), Story->GetState().Completed.Num()));
		Check(Story->GetState().Evidence.Num() == 9, FString::Printf(TEXT("all nine pieces of evidence are in the case file (%d)"), Story->GetState().Evidence.Num()));
		Check(Story->GetScenesPlayed() >= 10, FString::Printf(TEXT("its scenes were staged with their own camera (%d of 12 on this way through)"), Story->GetScenesPlayed()));
		Check(PS->GetStoryFacts().FindRef(FName(TEXT("MR_A01_node"))).Equals(TEXT("END"), ESearchCase::CaseSensitive) && PS->GetStoryFacts().FindRef(FName(TEXT("MR_A01_is.ramp"))) == TEXT("braced"), TEXT("the finished arc and its outcome are in the saved hero"));
		const FPWMasteryView Seen = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
		Check(PS->GetMastery().Receipts.Contains(FName(TEXT("ZM.Canyon.Arc.A01"))) && Seen.Have[EPWSeal::Protector] == 1 && Seen.Have[EPWSeal::Historian] == 1 && !Seen.bAvailable,
			FString::Printf(TEXT("Zone Mastery counts it: Protector %d/%d, and its chapter of the timeline restored (%d/%d)"), Seen.Have[EPWSeal::Protector], Seen.Need[EPWSeal::Protector], Seen.Have[EPWSeal::Historian], Seen.Need[EPWSeal::Historian]));
		// And a hero who comes back finds it as they left it.
		FPWArcState Back;
		Check(Story->GetArc().Read(TEXT("MR_A01_"), PS->GetStoryFacts(), Back) && Back.IsDone() && Back.Completed.Num() == 6 && Back.Evidence.Num() == 9, TEXT("read back from the save, the arc is done with nothing lost"));
		Note(FString::Printf(TEXT("CROSSING %d saves, %d background lines said"), Story->GetSaves(), Story->GetAsidesPlayed()));
		H->SetJournalOpen(true);
		H->SetJournalPage(2);
	});
	Add(TEXT("Crossing: the case file"), 0.8f, [this]() { Shot(TEXT("C_10_casefile")); });
	Add(TEXT("Crossing: June's Field File"), 0.6f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { return; }
		H->SetJournalOpen(false);
		TeleportHero(Story->GetSitePlace(FName(TEXT("Booth"))) + FVector(0.f, 0.f, 100.f));
	});
	Add(TEXT("Crossing: June's Field File opens"), 1.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!GM() || !H) { return; }
		H->SetCurrentTarget(nullptr);
		GM()->InspectTarget(H);
		Check(GM()->GetReading().bOpen && GM()->GetReading().Title == TEXT("June Vale"), FString::Printf(TEXT("I beside June opens her Field File (%s)"), *GM()->GetReading().Title));
	});
	Add(TEXT("Crossing: June's Field File counts"), 1.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		if (!GM() || !PS) { return; }
		Check(PS->GetMastery().Receipts.Contains(FName(TEXT("ZM.Canyon.File.N001"))) && PS->GetMastery().Receipts.Contains(FName(TEXT("FF.N001.1"))) && GM()->GetReading().Record == FName(TEXT("N001")) && GM()->GetReading().Under.Contains(TEXT("Resident")),
			TEXT("and it counts as Field File N001: her written record, with June shown as a resident"));
		Shot(TEXT("C_11_file"));
	});
	Add(TEXT("Crossing: card put away"), 0.3f, [this]() { if (GM()) { GM()->CloseReading(); } });

	Add(TEXT("Crossing: Longstrike's Field File"), 0.6f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story || !GM()) { return; }
		// A name finds a record only in the zone it is written for; a file with no zone is never matched by name.
		Check(GM()->FindFieldRecord(NAME_None, TEXT("Stoneguard")) && !GM()->FindFieldRecord(NAME_None, TEXT("Medic")) && !GM()->FindFieldRecord(NAME_None, TEXT("The Director")),
			TEXT("a FIRST NATION name is known in Mercy's Reach; nobody is taken for a BLACK WARRANT file by name alone"));
		TeleportHero(Story->GetSitePlace(FName(TEXT("Ramp"))) + FVector(0.f, 0.f, 100.f));
	});
	Add(TEXT("Crossing: Longstrike's Field File opens"), 1.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		if (!GM() || !H) { return; }
		H->SetCurrentTarget(nullptr);
		GM()->InspectTarget(H);
		const FPWReading& Card = GM()->GetReading();
		Check(Card.bOpen && Card.Title == TEXT("Longstrike") && Card.Record == FName(TEXT("W09")) && Card.Id == FName(TEXT("W09")) && Card.Level == 1 && Card.Under.Contains(TEXT("FN-12")),
			FString::Printf(TEXT("I beside Longstrike opens collectible file FN-12 at its first level (%s, level %d)"), *Card.Title, Card.Level));
		Check(Card.Under.Contains(TEXT("Resident")) && !Card.Under.Contains(TEXT("Hostile")) && Card.Intel.IsEmpty() && Card.Sealed.IsEmpty() && Card.Signed.IsEmpty() && Card.Body.Contains(TEXT("ferry ramp")),
			TEXT("it says how he stands to the hero now, and nothing of the levels above"));
	});
	Add(TEXT("Crossing: Longstrike's Field File counts"), 1.f, [this]()
	{
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		if (!GM() || !PS) { return; }
		const TSet<FName>& Have = PS->GetMastery().Receipts;
		Check(Have.Contains(FName(TEXT("ZM.Canyon.File.W09"))) && Have.Contains(FName(TEXT("FF.W09.1"))) && !Have.Contains(FName(TEXT("FF.FN-12.1"))), TEXT("one Longstrike discovery: Zone Mastery's W09, and the same id for the collectible"));
		Shot(TEXT("C_13_longstrike"));
	});
	Add(TEXT("Crossing: card put away"), 0.3f, [this]() { if (GM()) { GM()->CloseReading(); } });
	// (For the pictures only: the evidence for the higher levels is not in the game yet, so the test hands it over.)
	for (int32 Upto = 3; Upto <= 4; ++Upto)
	{
		Add(TEXT("Crossing: Longstrike's file, further"), 0.6f, [this, Upto]()
		{
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
			const FPWFieldRecord* Pilot = Files ? Files->FindByCanonical(FName(TEXT("W09"))) : nullptr;
			if (!GM() || !PS || !Pilot) { return; }
			FPWMasteryState Ledger = PS->GetMastery();
			for (int32 Level = 2; Level <= Upto; ++Level) { UPWFieldFileSubsystem::Grant(Ledger.Receipts, *Pilot, Level); }
			PS->SetMastery(Ledger);
			H->SetCurrentTarget(nullptr);
			GM()->InspectTarget(H);
			const FPWReading& Card = GM()->GetReading();
			if (Upto == 3) { Check(Card.Level == 3 && Card.Body.Contains(TEXT("dead motor")) && Card.Sealed.IsEmpty() && Card.Signed.IsEmpty(), FString::Printf(TEXT("with the second and third records the card reads at level three, and no further (level %d)"), Card.Level)); }
			else { Check(Card.Level == 5 && !Card.Sealed.IsEmpty() && Card.Signed.Contains(TEXT("Longstrike")) && Card.Under.Contains(TEXT("Resident")), FString::Printf(TEXT("with all four the file is complete and signed, still saying how he stands now (level %d)"), Card.Level)); }
		});
		Add(TEXT("Crossing: Longstrike's file, further, seen"), 1.2f, [this, Upto]()
		{
			Shot(Upto == 3 ? TEXT("C_15_level3") : TEXT("C_16_complete"));
		});
		Add(TEXT("Crossing: card put away"), 0.3f, [this]() { if (GM()) { GM()->CloseReading(); } });
	}
	Add(TEXT("Crossing: the Field Files page opens"), 0.4f, [this]()
	{
		if (!Hero()) { return; }
		Hero()->SetJournalOpen(true);
		Hero()->SetJournalPage(3);
	});
	Add(TEXT("Crossing: the Field Files page"), 0.8f, [this]()
	{
		Shot(TEXT("C_14_files"));
	});
	Add(TEXT("Crossing: on to the zone files"), 0.4f, [this]() { if (Hero()) { Hero()->SetJournalPage(4); } });
	Add(TEXT("Crossing: the zone files page"), 0.8f, [this]()
	{
		Shot(TEXT("C_15_zone_files"));
	});
	{
		// The Intelligence seal by the desk alone: somebody never met is read from their public copy, the last file is
		// held until its own story is finished, and the tenth reading seals the row. (The stories are marked finished for the test, and put back after.)
		TSharedRef<FPWMasteryState> Kept = MakeShared<FPWMasteryState>();
		// (Explorer and Historian as they stood at nine of ten: walking to the desk may itself be a district's first visit.)
		TSharedRef<FIntPoint> Others = MakeShared<FIntPoint>(0, 0);
		Add(TEXT("Crossing: to a recovery desk"), 0.6f, [this, Kept]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Canyon"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			H->SetJournalOpen(false);
			Mode->CloseReading();
			*Kept = PS->GetMastery();
			int32 Desks = 0;
			for (const TWeakObjectPtr<APWPlaque>& Each : Mode->GetPlaques())
			{
				if (Each.IsValid() && Each->IsDesk()) { ++Desks; TeleportHero(Each->GetFootLocation() + FVector(-150.f, 0.f, 100.f)); }
			}
			Check(Desks == 2 && Zone->Desks.Num() == 2, FString::Printf(TEXT("Canyon has its two recovery desks (%d)"), Desks));
			// Every story before the last finished, and every file read but two: one to read here, and the last story's.
			FPWMasteryState Ledger = PS->GetMastery();
			for (const TCHAR* Arc : { TEXT("A02"), TEXT("A03"), TEXT("A04"), TEXT("A05") }) { Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), FName(Arc))); }
			for (const FPWMasteryFile& File : Zone->Files)
			{
				if (File.Id != FName(TEXT("N008")) && File.Id != FName(TEXT("W01"))) { Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), File.Id)); }
			}
			Ledger.Receipts.Remove(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), FName(TEXT("N008"))));
			Ledger.Receipts.Remove(FName(TEXT("FF.N008.1")));
			PS->SetMastery(Ledger);
		});
		Add(TEXT("Crossing: the desk's public copy"), 1.2f, [this]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			if (!Mode || !H) { return; }
			const APWPlaque* Near = Mode->FindPlaqueInReach(H);
			H->OnInteractForTest();
			const FPWReading& Card = Mode->GetReading();
			Check(Near && Near->IsDesk() && Card.bOpen && Card.bFile && Card.Title == TEXT("Felix Park") && Card.Record == FName(TEXT("N008")) && Card.Level == 1 && Card.Rows.Num() > 0 && Card.Under.Contains(TEXT("Public archive copy")),
				FString::Printf(TEXT("somebody never met is read from the desk's public copy, in the writer's words and with nobody marked hostile (%s)"), *Card.Title));
		});
		Add(TEXT("Crossing: nine of ten"), 1.f, [this, Others]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Canyon"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			Shot(TEXT("C_16_desk_copy"));
			const TSet<FName>& Have = PS->GetMastery().Receipts;
			const FPWMasteryView Nine = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
			*Others = FIntPoint(Nine.Have[EPWSeal::Explorer], Nine.Have[EPWSeal::Historian]);
			Check(Have.Contains(FName(TEXT("ZM.Canyon.File.N008"))) && Have.Contains(FName(TEXT("FF.N008.1"))) && Nine.Have[EPWSeal::Intelligence] == 9 && !Nine.bSeal[EPWSeal::Intelligence],
				FString::Printf(TEXT("the copy counts once it was really shown: Intelligence %d of %d, and no seal at nine"), Nine.Have[EPWSeal::Intelligence], Nine.Need[EPWSeal::Intelligence]));
			// The last file belongs to a story not yet finished: the desk keeps it back.
			Mode->CloseReading();
			const int32 Had = Have.Num();
			H->OnInteractForTest();
			Check(!Mode->GetReading().bOpen && PS->GetMastery().Receipts.Num() == Had, TEXT("the last file is kept back until its own story is finished (W01, after A06)"));
			FPWMasteryState Ledger = PS->GetMastery();
			Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), FName(TEXT("A06"))));
			PS->SetMastery(Ledger);
			H->OnInteractForTest();
			Check(Mode->GetReading().bOpen && Mode->GetReading().Title == TEXT("Iron Eagle") && Mode->GetReading().Record == FName(TEXT("W01")), FString::Printf(TEXT("and is handed out once it is (%s)"), *Mode->GetReading().Title));
		});
		Add(TEXT("Crossing: ten of ten"), 1.f, [this, Kept, Others]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Canyon"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			const FPWMasteryView Ten = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
			// (A chapter of the timeline comes from a finished story and from nothing else: the ones held are the stories' own.)
			int32 Owed = 0;
			for (const FPWMasteryHistory& Chapter : Zone->History) { Owed += PS->GetMastery().Receipts.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), Chapter.Arc)) ? 1 : 0; }
			Check(Ten.Have[EPWSeal::Intelligence] == 10 && Ten.bSeal[EPWSeal::Intelligence] && Ten.Have[EPWSeal::Explorer] == Others->X && Ten.Have[EPWSeal::Historian] == Owed && !Ten.bAvailable,
				FString::Printf(TEXT("the tenth reading earns the Intelligence seal, and no reading added to exploring or history (Intelligence %d of %d; Explorer %d then %d, Historian %d for %d stories' chapters)"), Ten.Have[EPWSeal::Intelligence], Ten.Need[EPWSeal::Intelligence], Others->X, Ten.Have[EPWSeal::Explorer], Ten.Have[EPWSeal::Historian], Owed));
			Mode->CloseReading();
			// (What the test marked finished is taken back; what the hero really read at the desk is kept.)
			FPWMasteryState Back = *Kept;
			Back.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), FName(TEXT("N008"))));
			Back.Receipts.Add(FName(TEXT("FF.N008.1")));
			PS->SetMastery(Back);
		});
	}
	Add(TEXT("Crossing: journal shut"), 0.3f, [this]() { if (Hero()) { Hero()->SetJournalOpen(false); } });

	// A second hero's worth: the clock runs out with nothing done.
	Add(TEXT("Crossing: again, from nothing"), 0.6f, [this, Stage, Stand]()
	{
		APWCrossing* Story = Stage();
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { return; }
		Story->ResetForTest();
		Stand();
		Check(!Story->IsStarted() && !Story->IsWreckShown(), TEXT("(for the test) the story is put back to its beginning"));
		// Beside the mechanic, whom the story does not bring the hero to until its third mission.
		const FVector Cal = Story->GetNamedPlace(TEXT("Cal Ortiz"));
		Check(!Cal.IsZero() && !Story->HasReached(FName(TEXT("M003"))) && Story->HasReached(FName(TEXT("M001"))), TEXT("the mechanic is on the landing, two missions before the story introduces him"));
		TeleportHero(Cal + FVector(120.f, 0.f, 60.f));
	});
	Add(TEXT("Crossing: somebody not yet introduced"), 0.8f, [this, Stand]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		if (!Mode || !PS) { return; }
		H->SetCurrentTarget(nullptr);
		Mode->InspectTarget(H);
		const FPWReading Card = Mode->GetReading();
		Check(Card.bOpen && Card.Title == TEXT("Unidentified contact") && !Card.bCounts && Card.Record.IsNone() && Card.Id.IsNone() && !Card.Body.Contains(TEXT("Cal")) && !PS->GetMastery().Receipts.Contains(FName(TEXT("ZM.Canyon.File.N002"))),
			FString::Printf(TEXT("I beside somebody the story has not introduced yet shows an unnamed contact and earns nothing (%s)"), *Card.Title));
		Mode->CloseReading();
		Stand();
	});
	Add(TEXT("Crossing: again, begun"), 0.8f, [this, Stage]()
	{
		if (Hero()) { Hero()->OnInteractForTest(); }
		Check(Stage() && Stage()->IsStarted(), TEXT("and begun again"));
	});
	Take(TEXT("MR_offer_O1"));
	Take(TEXT("MR_impact_O1"));
	Take(TEXT("MR_near_O2"));
	Take(TEXT("MR_nearHelp_O1"));
	Take(TEXT("MR_far_O3"));
	Take(TEXT("MR_describe_O1"));
	Take(TEXT("MR_match_O1"));
	Take(TEXT("MR_desk_O1"));
	Add(TEXT("Crossing: seconds left"), 0.8f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Story->SkipLines();
		Story->SetRemainingForTest(900);
	});
	Add(TEXT("Crossing: too late"), 2.f, [this, Stage, Stand]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->GetState().Node == FName(TEXT("late")) && Story->GetState().Get(TEXT("hold")) == TEXT("june") && Story->GetSecondsLeft() < 0.f,
			FString::Printf(TEXT("when the clock runs out June takes the desk, and the story goes on (at %s, hold %s)"), *Story->GetState().Node.ToString(), *Story->GetState().Get(TEXT("hold"))));
		Stand();
	});
	Take(TEXT("MR_late_O1"));
	Take(TEXT("MR_timeout_O1"));
	Add(TEXT("Crossing: the ramp is shut"), 0.8f, [this, Stage]()
	{
		APWCrossing* Story = Stage();
		if (!Story) { return; }
		Check(Story->GetState().Get(TEXT("ramp")) == TEXT("timeout") && Story->IsRampShut() && Story->GetSitePlace(FName(TEXT("Meeting"))).Equals(Story->GetSitePlace(FName(TEXT("Depot")))),
			TEXT("the ramp is shut behind a barrier, and the pilot will be met at the bus shelter instead"));
		Shot(TEXT("C_12_shut"));
	});
}

void UPWSelfTestSubsystem::AddArchiveSteps()
{
	// Uses a thing of the story as a player would: stands at it and presses the use key.
	auto Use = [this](const TCHAR* PropId) -> bool
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		APWArchive* Story = Mode ? Mode->GetArchive() : nullptr;
		if (!Story || !H) { return false; }
		for (const FPWStoryProp& Prop : Story->GetProps())
		{
			if (Prop.Id == FName(PropId))
			{
				TeleportHero(Prop.Where + FVector(0.f, 0.f, 100.f));
				const bool bOffered = Story->FindPropInRange(H) == &Prop;
				H->OnInteractForTest();
				return bOffered;
			}
		}
		return false;
	};
	auto At = [this]() -> FString
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		return Story ? Story->GetNode().ToString() : FString(TEXT("no archive"));
	};
	auto Look = [this](const FVector& Local, float Yaw)
	{
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		APWPlayerCharacter* H = Hero();
		if (!Story || !H) { return; }
		TeleportHero(Story->GetRoomPoint(Local) + FVector(0.f, 0.f, 100.f));
		if (AController* PC = H->GetController()) { PC->SetControlRotation(FRotator(-6.f, Yaw, 0.f)); }
	};

	Add(TEXT("Mastery: the district, a plaque and the desk"), 14.f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
		const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
		if (!Mode || !H || !PS || !Zone) { Check(false, TEXT("Zone Mastery is running on Xenolith")); return; }
		// (This run is about the stories, not about surviving them: a level 1 hero among level 15 guards needs the room.)
		H->SetMaxVitals(6000.f, H->GetMaxEndurance(), true);
		int32 Stones = 0, Desks = 0;
		for (const TWeakObjectPtr<APWPlaque>& Each : Mode->GetPlaques()) { if (Each.IsValid()) { (Each->IsDesk() ? Desks : Stones)++; } }
		Check(Stones == 12 && Desks == 2, FString::Printf(TEXT("a plaque stands in each of Xenolith's twelve districts, and a recovery desk at each of its two sites (%d, %d)"), Stones, Desks));
		int32 Bound = 0;
		for (const FPWMasteryPlace& Place : Zone->Places) { Bound += Place.Anchor.IsEmpty() ? 0 : 1; }
		Check(Bound == 12, FString::Printf(TEXT("all twelve districts of the manifest are built neighbourhoods (%d)"), Bound));
		const TSet<FName>& Have = PS->GetMastery().Receipts;
		const bool bGate = Have.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Visit"), FName(TEXT("N01")))), bPrints = Have.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Visit"), FName(TEXT("N02"))));
		int32 Visits = 0;
		for (const FPWMasteryPlace& Place : Zone->Places) { Visits += Have.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Visit"), Place.District)) ? 1 : 0; }
		Check((bGate || bPrints) && Visits <= 2 && Have.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Opened"))), FString::Printf(TEXT("arriving ticks only the district the hero stands in, and opens the field log (%d visited)"), Visits));
		Note(FString::Printf(TEXT("MASTERY gate live: %s; first reason held off: %s"), Zone->IsGateLive() ? TEXT("yes") : TEXT("no"), Zone->Unbound.Num() > 0 ? *Zone->Unbound[0] : TEXT("none")));
		// Walk up to a plaque without reading it: nothing.
		for (const TWeakObjectPtr<APWPlaque>& Each : Mode->GetPlaques())
		{
			if (Each.IsValid() && !Each->IsDesk() && Each->GetPlaque() == FName(TEXT("P01")))
			{
				TeleportHero(Each->GetFootLocation() + FVector(-150.f, 0.f, 100.f));
				if (AController* PC = H->GetController()) { PC->SetControlRotation(FRotator(-10.f, 0.f, 0.f)); }
			}
		}
	});
	Add(TEXT("Mastery: read the plaque"), 1.5f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		if (!Mode || !H || !PS) { return; }
		const FName Read(TEXT("ZM.Xenolith.Read.P01"));
		const APWPlaque* Near = Mode->FindPlaqueInReach(H);
		Check(Near && Near->GetPlaque() == FName(TEXT("P01")) && !PS->GetMastery().Receipts.Contains(Read), TEXT("standing at a plaque offers it, and earns nothing until it is read"));
		Shot(TEXT("M_0_plaque"));
		H->OnInteractForTest();
		Check(Mode->GetReading().bOpen && !Mode->GetReading().Body.IsEmpty(), TEXT("E opens the plaque's text"));
	});
	Add(TEXT("Mastery: the reading counts once"), 1.2f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
		const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
		if (!Mode || !H || !PS || !Zone) { return; }
		Check(PS->GetMastery().Receipts.Contains(FName(TEXT("ZM.Xenolith.Read.P01"))), TEXT("the plaque counts once its text has really been on the screen"));
		Shot(TEXT("M_1_reading"));
		const int32 Had = UPWMasterySubsystem::View(*Zone, PS->GetMastery()).Have[EPWSeal::Explorer];
		H->OnInteractForTest();
		Check(!Mode->GetReading().bOpen, TEXT("E again puts the plaque away"));
		H->OnInteractForTest();
		Check(Mode->GetReading().bOpen && UPWMasterySubsystem::View(*Zone, PS->GetMastery()).Have[EPWSeal::Explorer] == Had, TEXT("reading it again is free and earns nothing more"));
		H->OnInteractForTest();
		// The desk, before any story is finished, has nothing to hand out and ticks nothing.
		for (const TWeakObjectPtr<APWPlaque>& Each : Mode->GetPlaques())
		{
			if (Each.IsValid() && Each->IsDesk()) { TeleportHero(Each->GetFootLocation() + FVector(-150.f, 0.f, 100.f)); }
		}
	});
	Add(TEXT("Mastery: the desk and the journal"), 1.5f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
		const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
		if (!Mode || !H || !PS || !Zone) { return; }
		const int32 Had = PS->GetMastery().Receipts.Num();
		const APWPlaque* Near = Mode->FindPlaqueInReach(H);
		H->OnInteractForTest();
		Check(Near && Near->IsDesk() && !Mode->GetReading().bOpen && PS->GetMastery().Receipts.Num() == Had, TEXT("the recovery desk hands out nothing before a story is finished"));
		// I with nobody selected and nobody near says so, and earns nothing.
		H->SetCurrentTarget(nullptr);
		Mode->InspectTarget(H);
		Check(!Mode->GetReading().bOpen || !Mode->GetReading().bCounts || Mode->GetReading().Title == TEXT("Evi"), TEXT("I with nobody selected opens no file that counts"));
		Mode->CloseReading();
		const FPWMasteryView Seen = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
		Check(Seen.Percent > 0 && Seen.Percent < 100 && !Seen.bAvailable && !Seen.Next.IsEmpty(), FString::Printf(TEXT("the journal has the zone at %d%%, with something to do next (%s)"), Seen.Percent, *Seen.Next));
		H->SetJournalOpen(true);
		H->SetJournalPage(1);
	});
	Add(TEXT("Mastery: the journal page"), 0.8f, [this]()
	{
		Shot(TEXT("M_2_journal"));
	});
	Add(TEXT("Mastery: the journal shut"), 0.6f, [this]()
	{
		if (Hero()) { Hero()->SetJournalOpen(false); }
	});
	Add(TEXT("Mastery: Evi's file"), 0.6f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		if (!Mode || !H) { return; }
		TeleportHero(Mode->GetArchiveQuay() + FVector(0.f, 0.f, 100.f));
	});
	Add(TEXT("Mastery: Evi's file opens"), 1.2f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		if (!Mode || !H) { return; }
		H->SetCurrentTarget(nullptr);
		Mode->InspectTarget(H);
		Check(Mode->GetReading().bOpen && Mode->GetReading().bFile && Mode->GetReading().Title == TEXT("Evi"), TEXT("I beside Evi opens her Field File"));
	});
	Add(TEXT("Mastery: Evi's file counts"), 1.f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
		if (!Mode || !PS) { return; }
		Check(PS->GetMastery().Receipts.Contains(FName(TEXT("ZM.Xenolith.File.X04"))) && PS->GetMastery().Receipts.Contains(FName(TEXT("FF.X04.1"))) && Mode->GetReading().Record == FName(TEXT("X04")),
			TEXT("her file counts as Field File X04, from a real view of it, and it is her written record that was shown"));
		Shot(TEXT("M_3_file"));
	});
	Add(TEXT("Mastery: Evi's card put away"), 0.3f, [this]() { if (GM()) { GM()->CloseReading(); } });
	{
		// The Intelligence seal by the desk alone: somebody never met is read from their public copy, the last file is
		// held until its own story is finished, and the tenth reading seals the row. (The stories are marked finished for the test, and put back after.)
		TSharedRef<FPWMasteryState> Kept = MakeShared<FPWMasteryState>();
		// (Explorer and Historian as they stood at nine of ten: walking to the desk may itself be a district's first visit.)
		TSharedRef<FIntPoint> Others = MakeShared<FIntPoint>(0, 0);
		Add(TEXT("Mastery: to a recovery desk"), 0.6f, [this, Kept]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			H->SetJournalOpen(false);
			Mode->CloseReading();
			*Kept = PS->GetMastery();
			int32 Desks = 0;
			for (const TWeakObjectPtr<APWPlaque>& Each : Mode->GetPlaques())
			{
				if (Each.IsValid() && Each->IsDesk()) { ++Desks; TeleportHero(Each->GetFootLocation() + FVector(-150.f, 0.f, 100.f)); }
			}
			Check(Desks == 2 && Zone->Desks.Num() == 2, FString::Printf(TEXT("Xenolith has its two recovery desks (%d)"), Desks));
			// Every story before the last finished, and every file read but two: one to read here, and the last story's.
			FPWMasteryState Ledger = PS->GetMastery();
			for (const TCHAR* Arc : { TEXT("X1"), TEXT("X2"), TEXT("X3") }) { Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), FName(Arc))); }
			for (const FPWMasteryFile& File : Zone->Files)
			{
				if (File.Id != FName(TEXT("X03")) && File.Id != FName(TEXT("X01"))) { Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), File.Id)); }
			}
			Ledger.Receipts.Remove(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), FName(TEXT("X03"))));
			Ledger.Receipts.Remove(FName(TEXT("FF.X03.1")));
			PS->SetMastery(Ledger);
		});
		Add(TEXT("Mastery: the desk's public copy"), 1.2f, [this]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			if (!Mode || !H) { return; }
			const APWPlaque* Near = Mode->FindPlaqueInReach(H);
			H->OnInteractForTest();
			const FPWReading& Card = Mode->GetReading();
			Check(Near && Near->IsDesk() && Card.bOpen && Card.bFile && Card.Title == TEXT("Dr. Juno Pell") && Card.Record == FName(TEXT("X03")) && Card.Level == 1 && Card.Rows.Num() > 0 && Card.Under.Contains(TEXT("Public archive copy")),
				FString::Printf(TEXT("somebody never met is read from the desk's public copy, in the writer's words and with nobody marked hostile (%s)"), *Card.Title));
		});
		Add(TEXT("Mastery: nine of ten"), 1.f, [this, Others]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			Shot(TEXT("M_4_desk_copy"));
			const TSet<FName>& Have = PS->GetMastery().Receipts;
			const FPWMasteryView Nine = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
			*Others = FIntPoint(Nine.Have[EPWSeal::Explorer], Nine.Have[EPWSeal::Historian]);
			Check(Have.Contains(FName(TEXT("ZM.Xenolith.File.X03"))) && Have.Contains(FName(TEXT("FF.X03.1"))) && Nine.Have[EPWSeal::Intelligence] == 9 && !Nine.bSeal[EPWSeal::Intelligence],
				FString::Printf(TEXT("the copy counts once it was really shown: Intelligence %d of %d, and no seal at nine"), Nine.Have[EPWSeal::Intelligence], Nine.Need[EPWSeal::Intelligence]));
			// The last file belongs to a story not yet finished: the desk keeps it back.
			Mode->CloseReading();
			const int32 Had = Have.Num();
			H->OnInteractForTest();
			Check(!Mode->GetReading().bOpen && PS->GetMastery().Receipts.Num() == Had, TEXT("the last file is kept back until its own story is finished (X01, after X4)"));
			FPWMasteryState Ledger = PS->GetMastery();
			Ledger.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), FName(TEXT("X4"))));
			PS->SetMastery(Ledger);
			H->OnInteractForTest();
			Check(Mode->GetReading().bOpen && Mode->GetReading().Title == TEXT("Siv of the Long Stair") && Mode->GetReading().Record == FName(TEXT("X01")), FString::Printf(TEXT("and is handed out once it is (%s)"), *Mode->GetReading().Title));
		});
		Add(TEXT("Mastery: ten of ten"), 1.f, [this, Kept, Others]()
		{
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			APWPlayerState* PS = H ? H->GetPlayerState<APWPlayerState>() : nullptr;
			const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
			const FPWMasteryZone* Zone = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
			if (!Mode || !PS || !Zone) { return; }
			const FPWMasteryView Ten = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
			// (A chapter of the timeline comes from a finished story and from nothing else: the ones held are the stories' own.)
			int32 Owed = 0;
			for (const FPWMasteryHistory& Chapter : Zone->History) { Owed += PS->GetMastery().Receipts.Contains(UPWMasterySubsystem::Key(Zone->Zone, TEXT("Arc"), Chapter.Arc)) ? 1 : 0; }
			Check(Ten.Have[EPWSeal::Intelligence] == 10 && Ten.bSeal[EPWSeal::Intelligence] && Ten.Have[EPWSeal::Explorer] == Others->X && Ten.Have[EPWSeal::Historian] == Owed && !Ten.bAvailable,
				FString::Printf(TEXT("the tenth reading earns the Intelligence seal, and no reading added to exploring or history (Intelligence %d of %d; Explorer %d then %d, Historian %d for %d stories' chapters)"), Ten.Have[EPWSeal::Intelligence], Ten.Need[EPWSeal::Intelligence], Others->X, Ten.Have[EPWSeal::Explorer], Ten.Have[EPWSeal::Historian], Owed));
			Mode->CloseReading();
			// (What the test marked finished is taken back; what the hero really read at the desk is kept.)
			FPWMasteryState Back = *Kept;
			Back.Receipts.Add(UPWMasterySubsystem::Key(Zone->Zone, TEXT("File"), FName(TEXT("X03"))));
			Back.Receipts.Add(FName(TEXT("FF.X03.1")));
			PS->SetMastery(Back);
		});
	}
	Add(TEXT("Mastery: Evi's file shut"), 0.6f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		if (!Mode || !H) { return; }
		Mode->InspectTarget(H);
		Check(!Mode->GetReading().bOpen, TEXT("I again closes the file"));
		FString Why;
		Check(Mode->CanStartSignature(Why), TEXT("with the lock not in force, the way aboard the Archive is as it was"));
	});

	Add(TEXT("Archive: to the quay"), 16.f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		Check(Mode && Mode->HasArchiveQuay(), TEXT("Xenolith has a quay by the gate where Evi waits with the empty bed"));
		if (!Mode || !H) { return; }
		Check(!Mode->GetArchive(), TEXT("nothing of the Archive is built until the hero asks to board"));
		TeleportHero(Mode->GetArchiveQuay() + FVector(0.f, 0.f, 100.f));
	});
	Add(TEXT("Archive: quay seen"), 2.f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		Check(Mode && H && Mode->IsAtArchiveQuay(H), TEXT("standing on the quay, the hero is offered the ride up"));
		Shot(TEXT("A_0_quay"));
		if (H) { H->OnInteractForTest(); }
	});
	Add(TEXT("Archive: boarding"), 3.f, [this, At]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		FString Who, Words;
		Check(Story && Story->IsBoarding() && At() == TEXT("IA101"), FString::Printf(TEXT("the use key starts the boarding and the story at its first node (%s)"), *At()));
		const bool bSpoken = Story && Story->GetCaption(Who, Words);
		Check(bSpoken && Who == TEXT("Evi"), FString::Printf(TEXT("Evi speaks first, in words on the screen (%s: %s)"), *Who, *Words));
		Shot(TEXT("A_0_evi"));
	});
	Add(TEXT("Archive: aboard"), 26.f, [this, At]()
	{
		const APWGameMode* Mode = GM();
		const APWArchive* Story = Mode ? Mode->GetArchive() : nullptr;
		const APWPlayerCharacter* H = Hero();
		Check(Story && Story->IsReady() && Story->IsHeroInside() && H && Story->Contains(H->GetActorLocation()), TEXT("the hero is taken aboard once the rooms are ready and Evi has spoken"));
		Check(At() == TEXT("IA102"), FString::Printf(TEXT("arriving starts the cradle rescue (%s)"), *At()));
		Check(Story && Story->GetNumPeople() >= 4 && Story->GetNumLamps() == 24 && Story->GetProps().Num() >= 18,
			FString::Printf(TEXT("customs and the gallery bend are built: %d people, %d windows in the rain case, %d things to use"), Story ? Story->GetNumPeople() : 0, Story ? Story->GetNumLamps() : 0, Story ? Story->GetProps().Num() : 0));
		Check(Story && Story->GetNumReachable() >= 20, FString::Printf(TEXT("its floor can be walked (%d spots found from the way in)"), Story ? Story->GetNumReachable() : 0));
		Note(FString::Printf(TEXT("ARCHIVE frame rate at the way in %.0f"), 1.f / FMath::Max(0.001f, GetWorld()->GetDeltaSeconds())));
		Shot(TEXT("A_1_customs"));
	});
	Add(TEXT("Archive: catch the rail"), 3.f, [this, Use, At]()
	{
		const bool bOffered = Use(TEXT("Rail"));
		const APWArchive* Story = GM()->GetArchive();
		Check(bOffered && At() == TEXT("IA104") && Story && Story->GetFact(TEXT("XEN.IA.rescue")) == TEXT("Hand"), FString::Printf(TEXT("catching the white rail saves Bo by hand (%s, rescue %s)"), *At(), Story ? *Story->GetFact(TEXT("XEN.IA.rescue")) : TEXT("?")));
	});
	Add(TEXT("Archive: rail picture"), 1.5f, [this]() { Shot(TEXT("A_2_rail")); });
	Add(TEXT("Archive: strap"), 1.f, [this, Use, At]()
	{
		Use(TEXT("Strap"));
		const APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.rescue")) : nullptr;
		Check(At() == TEXT("IA106") && Story && Story->GetCommits() == 1 && Saved && *Saved == TEXT("Hand"), FString::Printf(TEXT("the first checkpoint puts the rescue in the saved hero (%s, %d commits)"), *At(), Story ? Story->GetCommits() : 0));
	});
	Add(TEXT("Archive: case"), 1.f, [this, Use, At]()
	{
		Use(TEXT("Case"));
		Check(At() == TEXT("IA107"), FString::Printf(TEXT("the case goes to Iri, who offers two ways through (%s)"), *At()));
		const APWArchive* Story = GM()->GetArchive();
		Check(Story && !Story->GetCrew(), TEXT("nobody is hostile before the hero chooses"));
	});
	Add(TEXT("Archive: bench"), 1.5f, [this, Use, At]()
	{
		const bool bOffered = Use(TEXT("Bench"));
		const APWArchive* Story = GM()->GetArchive();
		Check(bOffered && At() == TEXT("IA108") && Story && Story->GetFact(TEXT("XEN.IA.entry")) == TEXT("Bench"), FString::Printf(TEXT("choosing the bench starts its defence (%s)"), *At()));
	});
	Add(TEXT("Archive: patrol"), 4.f, [this, Look]()
	{
		const APWArchive* Story = GM()->GetArchive();
		Check(Story && Story->GetCrew() && Story->GetCrew()->GetMembers().Num() > 0, FString::Printf(TEXT("a patrol comes for the bench (%d of them)"), Story && Story->GetCrew() ? Story->GetCrew()->GetMembers().Num() : 0));
		Look(FVector(6900.f, 2100.f, 0.f), 215.f);
	});
	Add(TEXT("Archive: patrol picture"), 1.5f, [this]() { Shot(TEXT("A_3_bench")); });
	Add(TEXT("Archive: hinges"), 1.f, [this, Use, At]()
	{
		Use(TEXT("HingeLeft"));
		Check(At() == TEXT("IA108"), TEXT("one hinge is not enough"));
		Use(TEXT("HingeRight"));
		Check(At() == TEXT("IA110"), FString::Printf(TEXT("both hinges locked: the patrol stands down without a blow, and the Keeper comes (%s)"), *At()));
	});
	Add(TEXT("Archive: keeper"), 4.f, [this, Look]()
	{
		const APWArchive* Story = GM()->GetArchive();
		const APWEnemyCharacter* Boss = Story && Story->GetCrew() ? Story->GetCrew()->GetBoss() : nullptr;
		Check(Boss != nullptr, TEXT("the Keeper of Measures is on the pit rim with its crew"));
		Look(FVector(5300.f, -600.f, 0.f), 215.f);
	});
	Add(TEXT("Archive: keeper picture"), 1.5f, [this]() { Shot(TEXT("A_4_keeper")); });
	Add(TEXT("Archive: pans"), 1.f, [this, Use, At]()
	{
		Use(TEXT("PanOne"));
		Use(TEXT("PanTwo"));
		const APWArchive* Story = GM()->GetArchive();
		Check(At() == TEXT("IA111") && Story && Story->GetCommits() == 2, FString::Printf(TEXT("both pans braced stops the Keeper; the pass is stamped and saved (%s)"), *At()));
	});
	Add(TEXT("Archive: through the collar"), 2.f, [this, Look, At]()
	{
		Look(FVector(10100.f, 0.f, 0.f), 60.f);
	});
	Add(TEXT("Archive: the bend"), 2.f, [this, Look, At]()
	{
		Check(At() == TEXT("IA201"), FString::Printf(TEXT("walking through the open collar starts the gallery (%s)"), *At()));
		Shot(TEXT("A_5_elbow"));
		Look(FVector(12300.f, -900.f, 0.f), -50.f);
	});
	Add(TEXT("Archive: the rain case"), 2.5f, [this, At]()
	{
		const APWArchive* Story = GM()->GetArchive();
		Check(At() == TEXT("IA202"), FString::Printf(TEXT("reaching the rail starts the watching (%s)"), *At()));
		// Half way through the sweep, with nothing covered: the first twelve are out, bar the chair's window.
		Check(Story && Story->GetCovered() < 0 && Story->GetReply(15.5f * 0.3f) == TEXT("000000000000010111111111"), FString::Printf(TEXT("the windows go out in order, and the chair's window never does (%s)"), Story ? *Story->GetReply(15.5f * 0.3f) : TEXT("")));
		Shot(TEXT("A_6_rain"));
	});
	Add(TEXT("Archive: cover a lamp"), 1.f, [this, Use, At]()
	{
		const bool bOffered = Use(TEXT("Shutter2"));
		const APWArchive* Story = GM()->GetArchive();
		const FString Reply = Story ? Story->GetReply(12.5f * 0.3f) : FString();
		Check(bOffered && At() == TEXT("IA203") && Story && Story->GetCovered() == 11 && Reply == TEXT("000000000001111111111111"),
			FString::Printf(TEXT("covering the middle lamp changes the answer: its window is skipped (%s, covered %d)"), *Reply, Story ? Story->GetCovered() : -2));
		Check(Story && Story->GetReply(14.5f * 0.3f).Mid(12, 1) == TEXT("1") && Story->GetReply(15.5f * 0.3f).Mid(12, 1) == TEXT("0"), TEXT("and the window after it is put out twice"));
		Use(TEXT("Shutter1"));
		Check(Story && Story->GetCovered() == 9 && Story->GetReply(12.5f * 0.3f) != Reply, TEXT("covering a different lamp gets a different answer"));
	});
	Add(TEXT("Archive: the household answers"), 22.f, [this, At]()
	{
		const APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(At() == TEXT("IA205") && Story && Story->GetCommits() == 3 && Saved && *Saved == TEXT("IA205"), FString::Printf(TEXT("Peli answers, and the proof is saved as checkpoint CP2A (%s)"), *At()));
		Shot(TEXT("A_7_reply"));
	});
	Add(TEXT("Archive: lift out"), 1.f, [this, Use]()
	{
		const bool bOffered = Use(TEXT("LiftGallery"));
		const APWGameMode* Mode = GM();
		const APWPlayerCharacter* H = Hero();
		Check(bOffered && Mode && H && Mode->GetArchive() && !Mode->GetArchive()->IsHeroInside() && FVector::Dist2D(H->GetActorLocation(), Mode->GetArchiveQuay()) < 300.f, TEXT("the freight lift puts the hero back on the quay"));
	});
	Add(TEXT("Archive: come back as a saved hero"), 2.f, [this]()
	{
		// As if the game had been closed: the rooms are gone, and only the save knows where the story stood.
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		if (!Mode || !H) { return; }
		Mode->CloseInterior();
		Check(!Mode->GetArchive(), TEXT("the Archive can be thrown away between visits"));
		TeleportHero(Mode->GetArchiveQuay() + FVector(0.f, 0.f, 100.f));
		H->OnInteractForTest();
	});
	Add(TEXT("Archive: resumed"), 12.f, [this, At]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		Check(Story && Story->IsHeroInside() && At() != TEXT("IA101") && Story->GetFact(TEXT("XEN.IA.rescue")) == TEXT("Hand") && Story->GetFact(TEXT("XEN.IA.entry")) == TEXT("Bench"),
			FString::Printf(TEXT("a hero who comes back is taken straight in at the last checkpoint with their choices kept (%s)"), *At()));
	});
	Add(TEXT("Archive: the other choices"), 1.f, [this, At]()
	{
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (!Story) { return; }
		Story->GoTo(TEXT("IA102"));
		Story->Fire(TEXT("late"));
		Check(At() == TEXT("IA105") && Story->GetFact(TEXT("XEN.IA.rescue")) == TEXT("Cut"), FString::Printf(TEXT("a hero who only watches: Evi cuts the strap, and Bo still lives (%s)"), *At()));
		Story->Fire(TEXT("use:Winch"));
		Story->Fire(TEXT("use:Case"));
		Story->Fire(TEXT("use:Register"));
		Check(At() == TEXT("IA109") && Story->GetFact(TEXT("XEN.IA.entry")) == TEXT("Register") && !Story->GetCrew(), FString::Printf(TEXT("the register way has no fight at the bench (%s)"), *At()));
		Story->Fire(TEXT("use:Manifest"));
		Check(At() == TEXT("IA110"), FString::Printf(TEXT("and leads to the Keeper all the same (%s)"), *At()));
		Story->GoTo(TEXT("IA202"));
		Story->Fire(TEXT("use:Compare"));
		Check(At() == TEXT("IA204") && Story->GetFact(TEXT("XEN.IA.response")) == TEXT("Guided") && Story->GetCovered() >= 0, FString::Printf(TEXT("Iri can show the two patterns instead (%s)"), *At()));
	});
	Add(TEXT("Archive: the dates"), 1.f, [this, Use, At, Look]()
	{
		// (The earlier steps threw the rooms away and came back; the story is put where a player would be.)
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (!Story) { return; }
		Story->GoTo(TEXT("IA102"));
		Story->Fire(TEXT("use:Rail"));
		Story->Fire(TEXT("use:Strap"));
		Story->Fire(TEXT("use:Case"));
		Story->Fire(TEXT("use:Bench"));
		Story->GoTo(TEXT("IA205"));
		const bool bOffered = Use(TEXT("Dates"));
		Check(bOffered && At() == TEXT("IA206") && !Story->IsGateOpen(), FString::Printf(TEXT("the roof tiles can be read, and the gate ahead is shut (%s)"), *At()));
		Look(FVector(17500.f, 600.f, 100.f), 0.f);
	});
	Add(TEXT("Archive: gallery picture"), 1.5f, [this]() { Shot(TEXT("A_8_gallery")); });
	Add(TEXT("Archive: to the gate"), 1.f, [this]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (Story) { TeleportHero(Story->GetRoomPoint(FVector(20300.f, 0.f, 110.f))); }
	});
	Add(TEXT("Archive: surrender"), 8.f, [this, At]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		Check(At() == TEXT("IA208") && Story && Story->IsGateOpen() && !Story->GetCrew(), FString::Printf(TEXT("a hero who came by the bench finds the patrol's staffs down and the gate propped (%s)"), *At()));
		Shot(TEXT("A_9_gate"));
		if (Story) { TeleportHero(Story->GetRoomPoint(FVector(25060.f, 0.f, 110.f))); }
	});
	Add(TEXT("Archive: on the table"), 1.5f, [this, At]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(At() == TEXT("IA210") && Saved && *Saved == TEXT("IA210"), FString::Printf(TEXT("stepping onto the Fold Table saves checkpoint CP2B before the crossing (%s)"), *At()));
		Shot(TEXT("A_10_table"));
	});
	Add(TEXT("Archive: Lume"), 16.f, [this, At, Look]()
	{
		const APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		const FVector Corner = APWArchive::GetLumeCorner();
		const FVector Local = Story && Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) - Corner : FVector::ZeroVector;
		Check(At() == TEXT("IA301") && Story && Story->IsHeroInside() && Local.X > 0.f && Local.X < 1400.f && FMath::Abs(Local.Y) < 1100.f, FString::Printf(TEXT("the table carries the hero into the blue cup at Lume, the same size as ever (%s, %s)"), *At(), *Local.ToCompactString()));
		Check(Story && Story->GetNumLumeWindows() == Story->GetNumLamps(), FString::Printf(TEXT("the rain case's %d windows are a house front here"), Story ? Story->GetNumLumeWindows() : 0));
		Shot(TEXT("A_11_lume_cup"));
		Look(Corner + FVector(6000.f, 900.f, 100.f), -90.f);
	});
	Add(TEXT("Archive: the street"), 13.f, [this, At]()
	{
		Check(At() == TEXT("IA304"), FString::Printf(TEXT("stepping onto the dry gutter brings Tavi and Peli's plan for the water (%s)"), *At()));
		Shot(TEXT("A_12_lume_street"));
	});
	Add(TEXT("Archive: gates"), 1.5f, [this, Use, At]()
	{
		const bool bSteps = Use(TEXT("GateSteps"));
		Check(bSteps && At() == TEXT("IA304"), TEXT("one gutter gate is not enough"));
	});
	Add(TEXT("Archive: roof gate"), 1.f, [this, Use, At]()
	{
		const bool bRoof = Use(TEXT("GateRoof"));
		const APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(bRoof && At() == TEXT("IA305") && Saved && *Saved == TEXT("IA305"), FString::Printf(TEXT("both gates route the water, and CP3A is saved (%s)"), *At()));
	});
	Add(TEXT("Archive: petitions"), 1.f, [this, Use, At]()
	{
		const bool bRead = Use(TEXT("Petitions"));
		Check(bRead && At() == TEXT("IA306"), FString::Printf(TEXT("reading the petitions leads to the meeting (%s)"), *At()));
	});
	Add(TEXT("Archive: the vote"), 1.5f, [this, Use, At]()
	{
		Shot(TEXT("A_13_plaza"));
		const bool bKept = Use(TEXT("School"));
		const APWArchive* Story = GM()->GetArchive();
		Check(bKept && At() == TEXT("IA308") && Story && Story->GetFact(TEXT("XEN.IA.record")) == TEXT("School"), FString::Printf(TEXT("the roll can be kept with the teacher (%s)"), *At()));
		if (Story) { TeleportHero(Story->GetRoomPoint(APWArchive::GetLumeCorner() + FVector(14600.f, 0.f, 110.f))); }
	});
	Add(TEXT("Archive: the lever"), 3.f, [this, At]()
	{
		const APWArchive* Story = GM()->GetArchive();
		Check(At() == TEXT("IA309") && Story && Story->GetCrew() && Story->GetCrew()->GetMembers().Num() > 0, FString::Printf(TEXT("a crew comes for the lever monument (%s, %d strong)"), *At(), Story && Story->GetCrew() ? Story->GetCrew()->GetMembers().Num() : 0));
		Shot(TEXT("A_14_lever"));
	});
	Add(TEXT("Archive: anchors"), 1.5f, [this, Use, At]()
	{
		const bool bOne = Use(TEXT("AnchorOne"));
		const bool bStill = At() == TEXT("IA309");
		const bool bTwo = Use(TEXT("AnchorTwo"));
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		const FString* Record = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.record")) : nullptr;
		Check(bOne && bStill && bTwo && At() == TEXT("IA310") && Saved && *Saved == TEXT("IA310") && Record && *Record == TEXT("School"),
			FString::Printf(TEXT("both anchors pulled frees the lever with nobody beaten, and CP3B saves the vote (%s)"), *At()));
	});
	Add(TEXT("Archive: back through the cup"), 2.f, [this, Use, At]()
	{
		const bool bCup = Use(TEXT("Cup"));
		const APWArchive* Story = GM()->GetArchive();
		const FVector Local = Story && Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) : FVector::ZeroVector;
		Check(bCup && At() == TEXT("IA400") && FMath::Abs(Local.X - 24760.f) < 400.f && FMath::Abs(Local.Y) < 400.f, FString::Printf(TEXT("the cup puts the hero back on the Fold Table in the gallery (%s, %s)"), *At(), *Local.ToCompactString()));
	});
	Add(TEXT("Archive: the register way at the gate"), 1.f, [this, At]()
	{
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (!Story) { return; }
		Story->GoTo(TEXT("IA102"));
		Story->Fire(TEXT("use:Rail"));
		Story->Fire(TEXT("use:Strap"));
		Story->Fire(TEXT("use:Case"));
		Story->Fire(TEXT("use:Register"));
		Story->GoTo(TEXT("IA207"));
		Story->Fire(TEXT("auto"));
		Check(At() == TEXT("IA209") && !Story->IsGateOpen() && Story->GetCrew(), FString::Printf(TEXT("a hero who came by the register finds the lane shut and a patrol at it (%s)"), *At()));
		Story->Fire(TEXT("use:PostOne"));
		Story->Fire(TEXT("use:PostTwo"));
		Check(At() == TEXT("IA209") && Story->IsGateOpen(), TEXT("pulling both corner posts opens it without a fight"));
		Story->GoTo(TEXT("IA306"));
		Story->Fire(TEXT("use:Totals"));
		Check(At() == TEXT("IA307") && Story->GetFact(TEXT("XEN.IA.record")) == TEXT("Totals"), FString::Printf(TEXT("or the totals can be posted at the gallery (%s)"), *At()));
	});
	Add(TEXT("Archive: the garden door"), 1.f, [this, Use, At]()
	{
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (!Story) { return; }
		Story->GoTo(TEXT("IA400"));
		const bool bDoor = Use(TEXT("GardenDoor"));
		const FVector Local = Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) - APWArchive::GetGardenCorner() : FVector::ZeroVector;
		Check(bDoor && At() == TEXT("IA401") && Local.X > 0.f && Local.X < 1500.f && FMath::Abs(Local.Y) < 1500.f, FString::Printf(TEXT("the garden door beside the table leads to Nesh's boot wash (%s, %s)"), *At(), *Local.ToCompactString()));
		Check(Story->GetIslandLift() < 1.f, TEXT("the island in the pool is only an island so far"));
	});
	Add(TEXT("Archive: garden picture"), 1.5f, [this, Use, At]()
	{
		Shot(TEXT("A_15_garden"));
		APWArchive* Story = GM()->GetArchive();
		const bool bBands = Use(TEXT("Bands"));
		Check(bBands && At() == TEXT("IA402"), FString::Printf(TEXT("comparing the bands sends the hero after the ripples (%s)"), *At()));
		TeleportHero(Story->GetRoomPoint(APWArchive::GetGardenCorner() + FVector(5000.f, 500.f, 110.f)));
	});
	Add(TEXT("Archive: the calf"), 6.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		Check(At() == TEXT("IA403") && Story->GetIslandLift() > 200.f, FString::Printf(TEXT("near the calf, the island stands up: it is an animal (%s, risen %.0f cm)"), *At(), Story->GetIslandLift()));
		Shot(TEXT("A_16_island"));
		const bool bWalk = Use(TEXT("Walk"));
		const bool bEarly = Use(TEXT("Shade3"));
		const bool bOne = Use(TEXT("Shade1"));
		const bool bTwo = Use(TEXT("Shade2"));
		Check(bWalk && !bEarly && bOne && bTwo && At() == TEXT("IA404") && Story->GetFact(TEXT("XEN.IA.garden")) == TEXT("Walk"), FString::Printf(TEXT("the calf is led one patch of shade at a time, in order (%s)"), *At()));
	});
	Add(TEXT("Archive: the far keeper"), 4.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		Check(Story->GetCalfPlace().X > 5500.f, FString::Printf(TEXT("and she has followed on her own feet (at %.0f)"), Story->GetCalfPlace().X));
		const bool bThree = Use(TEXT("Shade3"));
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(bThree && At() == TEXT("IA406") && Saved && *Saved == TEXT("IA406"), FString::Printf(TEXT("the third patch brings her to the keeper, and CP4A is saved (%s)"), *At()));
	});
	Add(TEXT("Archive: the Orchard Warden"), 15.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		const APWEnemySpawnGroup* Crew = Story->GetCrew();
		Check(At() == TEXT("IA407") && Crew && Crew->GetBoss(), FString::Printf(TEXT("the first seed wakes the pruning frame: the Orchard Warden is on the floor (%s)"), *At()));
		Shot(TEXT("A_17_warden"));
		const bool bOne = Use(TEXT("SluiceOne"));
		const bool bTwo = Use(TEXT("SluiceTwo"));
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(bOne && bTwo && At() == TEXT("IA408") && Saved && *Saved == TEXT("IA408"), FString::Printf(TEXT("both sluices open stalls it with nothing broken, and CP4B is saved (%s)"), *At()));
	});
	Add(TEXT("Archive: to records"), 1.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		const bool bTaken = Use(TEXT("Receiver"));
		const FVector Local = Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) - APWArchive::GetAcquisitionsCorner() : FVector::ZeroVector;
		Check(bTaken && At() == TEXT("IA501") && Local.X > 0.f && Local.X < 1200.f && FMath::Abs(Local.Y) < 700.f, FString::Printf(TEXT("the receiver is wheeled into the acquisitions corridor (%s, %s)"), *At(), *Local.ToCompactString()));
	});
	Add(TEXT("Archive: the hearing entrance"), 17.f, [this, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		Check(At() == TEXT("IA502") && Story->IsAuditOpen() && !Story->GetCrew(), FString::Printf(TEXT("a hero who came by the register is waved through the side window (%s)"), *At()));
		Shot(TEXT("A_18_corridor"));
		TeleportHero(Story->GetRoomPoint(APWArchive::GetAcquisitionsCorner() + FVector(5600.f, 300.f, 110.f)));
	});
	Add(TEXT("Archive: the mock street"), 2.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(At() == TEXT("IA504") && Saved && *Saved == TEXT("IA504"), FString::Printf(TEXT("crossing onto the mock street saves CP5A (%s)"), *At()));
		Shot(TEXT("A_19_street"));
		const bool bRecord = Use(TEXT("Record"));
		const bool bBox = Use(TEXT("Box"));
		const bool bHold = Use(TEXT("Hold"));
		Check(bRecord && bBox && bHold && At() == TEXT("IA509") && Story->GetFact(TEXT("XEN.IA.earth")) == TEXT("Hold"), FString::Printf(TEXT("the record is compared, the empty box marked and the reservation frozen under seal (%s)"), *At()));
	});
	Add(TEXT("Archive: Ada answers"), 15.f, [this, Use, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		const FString* Earth = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.earth")) : nullptr;
		Check(At() == TEXT("IA510") && Saved && *Saved == TEXT("IA510") && Earth && *Earth == TEXT("Hold"), FString::Printf(TEXT("CP5B saves the objection with the passenger's answer (%s)"), *At()));
		const bool bLock = Use(TEXT("Lock"));
		const FVector Local = Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) - APWArchive::GetEngineCorner() : FVector::ZeroVector;
		Check(bLock && At() == TEXT("IA601") && Local.X > 0.f && Local.X < 1500.f && FMath::Abs(Local.Y) < 1500.f, FString::Printf(TEXT("the inspection lock leads down to the transfer engine (%s, %s)"), *At(), *Local.ToCompactString()));
	});
	Add(TEXT("Archive: engine picture"), 1.5f, [this, Use, At]()
	{
		Shot(TEXT("A_20_engine"));
		APWArchive* Story = GM()->GetArchive();
		const bool bJaws = Use(TEXT("Jaws"));
		const bool bWitness = Use(TEXT("Witness"));
		Check(bJaws && bWitness && At() == TEXT("IA603") && !Story->GetCrew(), FString::Printf(TEXT("Kett An is heard out, and nothing attacks before the test begins (%s)"), *At()));
		const bool bBegin = Use(TEXT("Begin"));
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(bBegin && At() == TEXT("IA605") && Story->GetCrew() && Saved && *Saved == TEXT("IA605"), FString::Printf(TEXT("beginning the test brings the custody frame down and saves CP6A (%s)"), *At()));
	});
	Add(TEXT("Archive: the custody frame"), 2.f, [this, Use, At]()
	{
		Shot(TEXT("A_21_frame"));
		APWArchive* Story = GM()->GetArchive();
		Check(Story->GetCrew() && Story->GetCrew()->GetBoss(), TEXT("the frame is a boss of its own; Kett An is not on the floor"));
		const bool bPins = Use(TEXT("PinOne")) && At() == TEXT("IA605") && Use(TEXT("PinTwo"));
		Check(bPins && At() == TEXT("IA606") && Story->GetCrew(), FString::Printf(TEXT("phase one: two pins unlock the jaws, and the frame is still up (%s)"), *At()));
		const bool bEven = Use(TEXT("Culture")) && At() == TEXT("IA606") && Use(TEXT("Release6"));
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		Check(bEven && At() == TEXT("IA607") && Saved && *Saved == TEXT("IA607"), FString::Printf(TEXT("phase two: the culture and a deliberate stop even the gauges, and CP6B is saved (%s)"), *At()));
		const bool bYield = Use(TEXT("Yield"));
		Check(bYield && At() == TEXT("IA608") && !Story->GetCrew(), FString::Printf(TEXT("phase three: stepping out of the square gives Ada the handle, and the fight is over with nobody beaten (%s)"), *At()));
		const bool bBlind = Use(TEXT("Blind"));
		const bool bSchool = Use(TEXT("DemoSchool"));
		Check(bBlind && bSchool && At() == TEXT("IA610") && Story->GetFact(TEXT("XEN.IA.privacy")) == TEXT("true") && Story->GetFact(TEXT("XEN.IA.demo")) == TEXT("School"), FString::Printf(TEXT("the blind is closed for her and the rig goes to the school (%s)"), *At()));
		const bool bRelease = Use(TEXT("Release"));
		const FVector Local = Hero() ? Story->GetActorTransform().InverseTransformPosition(Hero()->GetActorLocation()) : FVector::ZeroVector;
		Check(bRelease && At() == TEXT("IA612") && Local.X > 0.f && Local.X < 9600.f && FMath::Abs(Local.Y) < 2400.f, FString::Printf(TEXT("the portable release comes back to customs with the hero (%s, %s)"), *At(), *Local.ToCompactString()));
	});
	Add(TEXT("Archive: the return cargo"), 24.f, [this, At]()
	{
		APWArchive* Story = GM()->GetArchive();
		const APWPlayerState* PS = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr;
		const FString* Saved = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.node")) : nullptr;
		const FString* Complete = PS ? PS->GetStoryFacts().Find(TEXT("XEN.IA.complete")) : nullptr;
		Check(At() == TEXT("IADONE") && Saved && *Saved == TEXT("IADONE") && Complete && *Complete == TEXT("1"), FString::Printf(TEXT("the last words are said and the finished story is in the saved hero (%s)"), *At()));
		Shot(TEXT("A_22_home"));
	});
	Add(TEXT("Archive: the other ways through the last three"), 1.f, [this, At]()
	{
		APWArchive* Story = GM() ? GM()->GetArchive() : nullptr;
		if (!Story) { return; }
		Story->GoTo(TEXT("IA403"));
		Story->Fire(TEXT("use:Pool"));
		Check(At() == TEXT("IA405") && Story->GetCrew() && Story->GetFact(TEXT("XEN.IA.garden")) == TEXT("Pool"), FString::Printf(TEXT("the trough way has a crew at the sluice (%s)"), *At()));
		Story->Fire(TEXT("use:Permit"));
		Check(At() == TEXT("IA406"), FString::Printf(TEXT("and the permit sends them off (%s)"), *At()));
		Story->GoTo(TEXT("IA107"));
		Story->Fire(TEXT("use:Bench"));
		Story->GoTo(TEXT("IA501"));
		Story->Fire(TEXT("auto"));
		Check(At() == TEXT("IA503") && !Story->IsAuditOpen() && Story->GetCrew(), FString::Printf(TEXT("a hero who came by the bench finds the audit aisle shut and held (%s)"), *At()));
		Story->Fire(TEXT("use:Hatch"));
		Check(At() == TEXT("IA503") && Story->IsAuditOpen(), TEXT("Iri's appeal through the hatch opens it"));
		Story->GoTo(TEXT("IA504"));
		Story->Fire(TEXT("use:Kett"));
		Story->Fire(TEXT("use:Box"));
		Story->Fire(TEXT("use:Notice"));
		Check(At() == TEXT("IA508") && Story->GetFact(TEXT("XEN.IA.earth")) == TEXT("Notice"), FString::Printf(TEXT("Kett An can read it out, and the order can be posted for review instead (%s)"), *At()));
		Story->GoTo(TEXT("IA602"));
		Story->Fire(TEXT("use:Failed"));
		Check(At() == TEXT("IA604"), FString::Printf(TEXT("the failed test can be shown instead of a witness (%s)"), *At()));
		Story->GoTo(TEXT("IA608"));
		Story->Fire(TEXT("use:Attendant"));
		Story->Fire(TEXT("use:DemoDock"));
		Check(At() == TEXT("IA611") && Story->GetFact(TEXT("XEN.IA.privacy")) == TEXT("false") && Story->GetFact(TEXT("XEN.IA.demo")) == TEXT("Dock"), FString::Printf(TEXT("the attendant can close the blind, and the rig can go to the dock (%s)"), *At()));
		Check(APWArchive::GetNumNodes() >= 60, FString::Printf(TEXT("all six missions are in the script: %d nodes, %d spoken lines"), APWArchive::GetNumNodes(), APWArchive::GetNumLines()));
	});
}

void UPWSelfTestSubsystem::AddZoneFlySteps()
{
	Add(TEXT("Zone film: start"), 30.f, [this]()
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		APlayerController* PC = H ? Cast<APlayerController>(H->GetController()) : nullptr;
		if (!Mode || !PC) { Finish(); return; }
		// The viewpoints to pass, in the order asked for (-PWFlyOrder=15,1,16) or as they are numbered.
		FString Order;
		FParse::Value(FCommandLine::Get(), TEXT("PWFlyOrder="), Order, false);
		TArray<FString> Numbers;
		Order.ParseIntoArray(Numbers, TEXT(","));
		for (int32 i = 1; Order.IsEmpty() && i <= 60 && Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("View%d"), i))); ++i)
		{
			Numbers.Add(FString::FromInt(i));
		}
		TArray<FVector> Way;
		Way.Add(H->GetActorLocation());
		for (const FString& Number : Numbers)
		{
			// (A place of its own can stand in the list too, as x:y.)
			FString X, Y;
			if (Number.Split(TEXT(":"), &X, &Y)) { Way.Add(FVector(FCString::Atof(*X), FCString::Atof(*Y), 0.f)); }
			else if (const FPWZoneAnchor* View = Mode->FindZoneAnchor(FName(*(TEXT("View") + Number)))) { Way.Add(View->Location); }
		}
		if (Way.Num() < 3) { Note(TEXT("FILM no viewpoints to fly between")); Finish(); return; }
		// A smooth line through them, a point every two metres.
		TArray<FVector2D> Line;
		for (int32 i = 0; i + 1 < Way.Num(); ++i)
		{
			const FVector A = Way[i], B = Way[i + 1];
			const FVector TA = (B - Way[FMath::Max(i - 1, 0)]) * 0.5f, TB = (Way[FMath::Min(i + 2, Way.Num() - 1)] - A) * 0.5f;
			const int32 Count = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(A, B) / 200.f));
			for (int32 k = 0; k < Count; ++k) { Line.Add(FVector2D(FMath::CubicInterp(A, TA, B, TB, float(k) / Count))); }
		}
		// What is under a spot: the ground (the landscape, or failing that whatever is lowest) and the top of what stands on it.
		FCollisionObjectQueryParams Static;
		Static.AddObjectTypesToQuery(ECC_WorldStatic);
		auto Under = [this, &Static](const FVector2D& At, float& Ground, float& Top)
		{
			TArray<FHitResult> Hits;
			GetWorld()->LineTraceMultiByObjectType(Hits, FVector(At.X, At.Y, 60000.f), FVector(At.X, At.Y, -6000.f), Static, FCollisionQueryParams(NAME_None, false));
			if (Hits.Num() == 0) { return false; }
			Top = Hits[0].ImpactPoint.Z;
			Ground = Hits.Last().ImpactPoint.Z;
			for (const FHitResult& Hit : Hits)
			{
				if (Hit.GetActor() && Hit.GetActor()->GetClass()->GetName().StartsWith(TEXT("Landscape"))) { Ground = Hit.ImpactPoint.Z; break; }
			}
			return true;
		};
		// Whether a camera nine metres up could pass there (under an arch is as good as open sky).
		// (How high it flies: well over the heads of things, so it seldom has to step aside, which is what keeps it steady.)
		float Height = 2500.f;
		FParse::Value(FCommandLine::Get(), TEXT("PWFlyHigh="), Height);
		auto Open = [this, &Static, &Under, Height](const FVector2D& At, float Up = -1.f)
		{
			float Ground = 0.f, Top = 0.f;
			if (!Under(At, Ground, Top)) { return false; }
			return !GetWorld()->OverlapAnyTestByObjectType(FVector(At.X, At.Y, Ground + (Up < 0.f ? Height : Up)), FQuat::Identity, Static, FCollisionShape::MakeSphere(550.f), FCollisionQueryParams(NAME_None, false));
		};
		// (-PWFlyMap: what stands where, a letter a ten-metre square, north at the top, for planning a flight.)
		if (FParse::Param(FCommandLine::Get(), TEXT("PWFlyMap")))
		{
			for (float Y = 25000.f; Y >= -40000.f; Y -= 1000.f)
			{
				FString Row;
				for (float X = -25000.f; X <= 50000.f; X += 1000.f)
				{
					float Ground = 0.f, Top = 0.f;
					TArray<FHitResult> Hits;
					GetWorld()->LineTraceMultiByObjectType(Hits, FVector(X, Y, 60000.f), FVector(X, Y, -6000.f), Static, FCollisionQueryParams(NAME_None, false));
					bool bDune = false;
					for (const FHitResult& Hit : Hits) { bDune |= Hit.GetActor() && Hit.GetActor()->GetClass()->GetName().StartsWith(TEXT("Landscape")); }
					Under(FVector2D(X, Y), Ground, Top);
					Row += Hits.Num() == 0 ? TEXT(" ") : !bDune ? TEXT("M") : Top > Ground + 3000.f ? TEXT("#") : Top > Ground + 600.f ? TEXT("o") : TEXT(".");
				}
				Note(FString::Printf(TEXT("MAP %6.0f %s"), Y, *Row));
			}
		}
		static const FVector2D Round[] = { FVector2D(0.f, 0.f), FVector2D(450.f, 0.f), FVector2D(-450.f, 0.f), FVector2D(0.f, 450.f), FVector2D(0.f, -450.f) };
		// Step aside from anything tall, as little as will do, and not far from the step before.
		TArray<float> Aside;
		Aside.SetNumZeroed(Line.Num());
		auto Across = [&Line](int32 i)
		{
			const FVector2D Along = (Line[FMath::Min(i + 1, Line.Num() - 1)] - Line[FMath::Max(i - 1, 0)]).GetSafeNormal();
			return FVector2D(-Along.Y, Along.X);
		};
		for (int32 i = 0; i < Line.Num(); ++i)
		{
			const float Before = i > 0 ? Aside[i - 1] : 0.f;
			float Best = Before, BestCost = 1.e9f;
			for (int32 k = -15; k <= 15; ++k)
			{
				const float Try = k * 400.f;
				const float Cost = FMath::Abs(Try - Before) + 0.3f * FMath::Abs(Try);
				if (Cost >= BestCost) { continue; }
				if (Open(Line[i] + Across(i) * Try)) { Best = Try; BestCost = Cost; }
			}
			Aside[i] = Best;
		}
		auto Smooth = [](TArray<float>& Values, int32 Reach)
		{
			TArray<float> Was = Values;
			for (int32 i = 0; i < Values.Num(); ++i)
			{
				float Sum = 0.f;
				int32 Count = 0;
				for (int32 k = FMath::Max(0, i - Reach); k <= FMath::Min(Values.Num() - 1, i + Reach); ++k) { Sum += Was[k]; ++Count; }
				Values[i] = Sum / Count;
			}
		};
		Smooth(Aside, 30);
		Smooth(Aside, 30);
		Smooth(Aside, 30);
		// How high: nine metres over the ground, and over anything the smoothing has brought the line back across.
		TArray<float> High;
		High.SetNumZeroed(Line.Num());
		float LastGround = H->GetActorLocation().Z;
		for (int32 i = 0; i < Line.Num(); ++i)
		{
			Line[i] += Across(i) * Aside[i];
			float Ground = LastGround, Top = LastGround, Tallest = -1.e9f;
			if (Under(Line[i], Ground, Top)) { LastGround = Ground; }
			for (const FVector2D& Off : Round)
			{
				float G = 0.f, T = 0.f;
				if (Under(Line[i] + Off, G, T)) { Tallest = FMath::Max(Tallest, T); }
			}
			// (Where the smoothed line still meets something, it goes over by the least that clears it.)
			High[i] = FMath::Max(LastGround + Height, Tallest + 400.f);
			for (const float Up : { Height, Height + 1000.f, Height + 2500.f, Height + 4500.f, Height + 7000.f })
			{
				if (Open(Line[i], Up)) { High[i] = LastGround + Up; break; }
			}
		}
		TArray<float> Raised = High;
		for (int32 i = 0; i < High.Num(); ++i)
		{
			for (int32 k = FMath::Max(0, i - 25); k <= FMath::Min(High.Num() - 1, i + 25); ++k) { Raised[i] = FMath::Max(Raised[i], High[k]); }
		}
		Smooth(Raised, 45);
		Smooth(Raised, 45);
		Smooth(Raised, 45);
		FlyPath.Reset();
		for (int32 i = 0; i < Line.Num(); ++i) { FlyPath.Add(FVector(Line[i].X, Line[i].Y, Raised[i])); }
		// The hero rides along unseen (the camps near them wake as they would for a player) and nothing is drawn over the picture.
		H->AddDamageResistance(1.f, 3600.f);
		H->SetActorHiddenInGame(true);
		H->SetActorEnableCollision(false);
		H->GetCharacterMovement()->DisableMovement();
		if (PC->MyHUD) { PC->MyHUD->bShowHUD = false; }
		FlyCamera = GetWorld()->SpawnActor<ACameraActor>(FlyPath[0], FRotator::ZeroRotator);
		FlyCamera->GetCameraComponent()->SetFieldOfView(80.f);
		FlyCamera->GetCameraComponent()->bConstrainAspectRatio = false;
		PC->SetViewTarget(FlyCamera.Get());
		FlyTurn = FRotator(-14.f, (FlyPath[FMath::Min(60, FlyPath.Num() - 1)] - FlyPath[0]).Rotation().Yaw, 0.f);
		FlyFrame = 0;
		bFlying = true;
		Note(FString::Printf(TEXT("FILM a line of %d m through %d viewpoints"), FlyPath.Num() * 2, Way.Num() - 1));
	});
}

void UPWSelfTestSubsystem::FlyTick()
{
	// Fifteen metres a second at thirty pictures a second: a quarter of a point of the line each frame.
	float PerFrame = 0.25f;
	FParse::Value(FCommandLine::Get(), TEXT("PWFlyStep="), PerFrame);
	const float At = FlyFrame * PerFrame;
	const int32 i = FMath::FloorToInt32(At);
	APWPlayerCharacter* H = Hero();
	if (!FlyCamera.IsValid() || i + 62 >= FlyPath.Num())
	{
		bFlying = false;
		Note(FString::Printf(TEXT("FILM %d frames"), FlyFrame));
		Finish();
		return;
	}
	const FVector Here = FMath::Lerp(FlyPath[i], FlyPath[i + 1], At - i);
	// It looks a long way down the line and turns slowly, with its tilt fixed: a steady picture, not a lively one.
	const FVector Ahead = FMath::Lerp(FlyPath[i + 60], FlyPath[i + 61], At - i);
	FlyTurn = FMath::RInterpTo(FlyTurn, FRotator(-14.f, (Ahead - Here).Rotation().Yaw, 0.f), 1.f / 30.f, 1.2f);
	FlyCamera->SetActorLocationAndRotation(Here, FlyTurn);
	if (H) { H->SetActorLocation(Here + FVector(0.f, 0.f, 1500.f), false, nullptr, ETeleportType::TeleportPhysics); }
	FScreenshotRequest::RequestScreenshot(OutDir / TEXT("fly") / FString::Printf(TEXT("f%05d.png"), FlyFrame), false, false);
	++FlyFrame;
}

void UPWSelfTestSubsystem::AddZoneLookSteps()
{
	Add(TEXT("Zone look: arrive"), 14.f, [this]()
	{
		APWGameMode* Mode = GM();
		Check(Mode && !Mode->IsCityZone() && !Mode->IsArriving() && Hero(), FString::Printf(TEXT("the hero has arrived in %s"), Mode ? *Mode->GetZoneName() : TEXT("?")));
		if (Hero()) { Note(FString::Printf(TEXT("LOOK arrival at %s"), *Hero()->GetActorLocation().ToCompactString())); }
		Shot(TEXT("L_0_arrival"));
	});
	Add(TEXT("Zone look: settled"), 45.f, [this]()
	{
		APWGameMode* Mode = GM();
		if (!Mode) { return; }
		extern ENGINE_API float GAverageFPS;
		const FPWZoneDef* Def = UPWZoneSubsystem::Find(Mode->GetZoneId());
		Check(Mode->IsZoneSettled(), TEXT("the zone's gangs and contacts are out"));
		Check(Def && Mode->GetZoneGangs().Num() >= Def->AutoGangs, FString::Printf(TEXT("every gang corner asked for was found (%d of %d, %d villains)"), Mode->GetZoneGangs().Num(), Def ? Def->AutoGangs : 0, Mode->CountZoneVillains()));
		Check(Mode->GetZoneContact() != nullptr, TEXT("the zone has its contact"));
		Check(Mode->GetTransitStops().Num() >= 1, TEXT("and a stop on the line back"));
		if (const APWZoneCanyon* Canyon = Cast<APWZoneCanyon>(Mode->GetZoneBuilder()))
		{
			// Mercy's Reach's own country, laid out on the level's floor.
			int32 Levelled = 0, Hoods = 0, Resting = 0, Awake = 0, HighEnough = 0;
			for (const FPWZoneAnchor& Spot : Mode->GetZoneAnchors())
			{
				Levelled += Spot.Kind == EPWAnchorKind::GangSpot && Spot.Level > 0 ? 1 : 0;
				Hoods += Spot.Kind == EPWAnchorKind::Landmark && Spot.Tag == FName(TEXT("Hood")) ? 1 : 0;
			}
			for (const TWeakObjectPtr<APWEnemySpawnGroup>& Gang : Mode->GetZoneGangs())
			{
				if (!Gang.IsValid()) { continue; }
				const bool bFar = !Hero() || FVector::Dist(Gang->GetActorLocation(), Hero()->GetActorLocation()) > 40000.f;
				Resting += Gang->IsResting() ? 1 : 0;
				Awake += !bFar && !Gang->IsResting() ? 1 : 0;
				for (const TWeakObjectPtr<APWEnemyCharacter>& E : Gang->GetMembers())
				{
					HighEnough += E.IsValid() && E->GetCharacterLevel() >= 20 ? 1 : 0;
				}
			}
			Check(Canyon->GetRockCount() >= 300 && Canyon->GetPlantCount() >= 300, FString::Printf(TEXT("the canyon's own country is laid out (%d rocks, %d plants)"), Canyon->GetRockCount(), Canyon->GetPlantCount()));
			Check(Canyon->GetTrailStoneCount() >= 1000 && Canyon->GetCairnCount() >= 6, FString::Printf(TEXT("trails of stones run between its neighbourhoods (%d stones, %d cairns)"), Canyon->GetTrailStoneCount(), Canyon->GetCairnCount()));
			Check(Levelled >= 10 && Hoods >= 6, FString::Printf(TEXT("with %d camps of a set level in %d neighbourhoods"), Levelled, Hoods));
			// (Built from three more packs, and none of it there without them: the country then stands as rock and scrub.)
			const bool bCampPack = FPackageName::DoesPackageExist(TEXT("/Game/Cave_Camp/Meshes/Props_02/SM_tent_01"));
			const bool bTownPack = FPackageName::DoesPackageExist(TEXT("/Game/Forest_village/Meshes/Kit/SM_round_house02"));
			Check(Canyon->GetPlantCount() >= 6000 && Canyon->GetMountainCount() >= 20, FString::Printf(TEXT("the country is covered in scrub and walled by far cliffs (%d plants, %d far cliffs)"), Canyon->GetPlantCount(), Canyon->GetMountainCount()));
			Check(!bCampPack || Canyon->GetTentCount() >= 30, FString::Printf(TEXT("its camps have tents (%d tents, camp pack %s)"), Canyon->GetTentCount(), bCampPack ? TEXT("in") : TEXT("missing")));
			Check(!bTownPack || Canyon->GetHouseCount() >= 6, FString::Printf(TEXT("and the town by the gate has houses (%d houses, village pack %s; %d mills, %d pools)"), Canyon->GetHouseCount(), bTownPack ? TEXT("in") : TEXT("missing"), Canyon->GetMillCount(), Canyon->GetPoolCount()));
			Check(HighEnough >= 40, FString::Printf(TEXT("whose villains are of the neighbourhood's level (%d of level 20 or more)"), HighEnough));
			Check(Resting >= 8, FString::Printf(TEXT("and the camps far from the hero stand at rest (%d at rest, %d near and awake)"), Resting, Awake));
			const FPWZoneAnchor* Hood = Mode->FindZoneAnchor(Mode->GetCurrentHood());
			// The twelve districts Zone Mastery names, each one built and each with its plaque.
			{
				const UPWMasterySubsystem* Rules = UPWMasterySubsystem::Get(this);
				const FPWMasteryZone* Reach = Rules ? Rules->Find(FName(TEXT("Canyon"))) : nullptr;
				int32 Bound = 0, Unbuilt = 0, LowCamp = 99, HighCamp = 0;
				for (const FPWMasteryPlace& Place : Reach ? Reach->Places : TArray<FPWMasteryPlace>()) { Bound += Place.Anchor.IsEmpty() ? 0 : 1; }
				for (const FString& Why : Reach ? Reach->Unbound : TArray<FString>()) { Unbuilt += Why.StartsWith(TEXT("district ")) ? 1 : 0; }
				for (const FPWZoneAnchor& Spot : Mode->GetZoneAnchors())
				{
					if (Spot.Kind == EPWAnchorKind::GangSpot && Spot.Level > 0) { LowCamp = FMath::Min(LowCamp, Spot.Level); HighCamp = FMath::Max(HighCamp, Spot.Level); }
				}
				Check(Hoods == 12 && Bound == 12 && Unbuilt == 0, FString::Printf(TEXT("Mercy's Reach has all twelve of its districts, by the names Zone Mastery knows (%d neighbourhoods, %d bound, %d not built)"), Hoods, Bound, Unbuilt));
				Check(Levelled >= 20 && LowCamp >= 18 && LowCamp <= 20 && HighCamp >= 34 && HighCamp <= 38, FString::Printf(TEXT("their camps run from the near country's level to the far country's (%d camps, level %d to %d)"), Levelled, LowCamp, HighCamp));
				const bool bBayPack = FPackageName::DoesPackageExist(TEXT("/Game/Waterfront_Baywalk/Meshes/Small_house/SM_small_house"));
				Check(!bBayPack || Canyon->GetDistrictPieceCount() >= 400, FString::Printf(TEXT("and the districts are built (%d pieces, %d sheets of water, %d parked cars, %d dam; waterfront pack %s)"),
					Canyon->GetDistrictPieceCount(), Canyon->GetPoolCount(), Canyon->GetParkedCarCount(), Canyon->GetDamCount(), bBayPack ? TEXT("in") : TEXT("missing")));
				Check(!APWZoneCanyon::IsBuiltOn(9000.f, -31000.f, 0.f) && APWZoneCanyon::IsBuiltOn(46000.f, -75000.f, 0.f), TEXT("loose rock keeps off the built ground, and the town by the gate is as it was"));
				Check(!bBayPack || Canyon->GetHomesteadCount() >= 120, FString::Printf(TEXT("and the country between the districts is lived in (%d farms, groves, camps, ruins and gardens)"), Canyon->GetHomesteadCount()));
			}
			Check(Hood && Hood->Label == TEXT("Thornwind Canyon") && Mode->GetZoneName() == TEXT("Mercy's Reach"), FString::Printf(TEXT("the hero arrives in Thornwind Canyon, in Mercy's Reach (%s, %s)"), Hood ? *Hood->Label : TEXT("none"), *Mode->GetZoneName()));
		}
		if (const APWZoneXenolith* Star = Cast<APWZoneXenolith>(Mode->GetZoneBuilder()))
		{
			// Xenolith's own country, laid out on the dunes round the megastructure.
			int32 Levelled = 0, Hoods = 0, Lowest = 99, Highest = 0;
			for (const FPWZoneAnchor& Spot : Mode->GetZoneAnchors())
			{
				const bool bCamp = Spot.Kind == EPWAnchorKind::GangSpot && Spot.Level > 0;
				Levelled += bCamp ? 1 : 0;
				if (bCamp) { Lowest = FMath::Min(Lowest, Spot.Level); Highest = FMath::Max(Highest, Spot.Level); }
				Hoods += Spot.Kind == EPWAnchorKind::Landmark && Spot.Tag == FName(TEXT("Hood")) ? 1 : 0;
			}
			Check(Star->GetMonolithCount() >= 60 && Star->GetRuinCount() >= 200 && Star->GetBoulderCount() >= 500, FString::Printf(TEXT("the alien country is laid out (%d monoliths, %d ruins, %d boulders, %d machines, %d beams)"),
				Star->GetMonolithCount(), Star->GetRuinCount(), Star->GetBoulderCount(), Star->GetMachineCount(), Star->GetBeamCount()));
			Check(Levelled >= 12 && Hoods == 12 && Def && Lowest == Def->MinLevel && Highest == Def->MaxLevel && Mode->FindZoneAnchor(FName(TEXT("A01"))) && Mode->FindZoneAnchor(FName(TEXT("A06"))),
				FString::Printf(TEXT("with %d camps of a set level (%d to %d) in %d neighbourhoods"), Levelled, Lowest, Highest, Hoods));
			// (From three more packs, and none of it there without them: the country then stands as bare stone.)
			const bool bLifePack = FPackageName::DoesPackageExist(TEXT("/Game/Alien_Biomass/Meshes/Alien_organism/SM_alien_organism_07"));
			const bool bGearPack = FPackageName::DoesPackageExist(TEXT("/Game/Sci_Fi_Grassland/Meshes/Container/SM_large_container"));
			Check(!bLifePack || Star->GetGrowthCount() >= 400, FString::Printf(TEXT("alien growths cover it (%d growths, biomass pack %s)"), Star->GetGrowthCount(), bLifePack ? TEXT("in") : TEXT("missing")));
			Check(!bGearPack || (Star->GetOutpostCount() >= 10 && Star->GetPoolCount() >= 5), FString::Printf(TEXT("a survey outpost stands by the gate and The Glass Shore has water (%d pieces, %d pools, gear pack %s)"),
				Star->GetOutpostCount(), Star->GetPoolCount(), bGearPack ? TEXT("in") : TEXT("missing")));
			const bool bPlantPack = FPackageName::DoesPackageExist(TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_02")) && FPackageName::DoesPackageExist(TEXT("/Game/Abandonned_Brutalist/Meshes/Grass/SM_plant_ground"));
			Check(!bPlantPack || (Star->GetPlantCount() >= 2000 && Star->GetOrchardCount() >= 30), FString::Printf(TEXT("blue lichen, violet fans and a white orchard grow there (%d plants, %d trees, plant packs %s)"),
				Star->GetPlantCount(), Star->GetOrchardCount(), bPlantPack ? TEXT("in") : TEXT("missing")));
			const FPWZoneAnchor* Hood = Mode->FindZoneAnchor(Mode->GetCurrentHood());
			Check(Hood && (Hood->Label == TEXT("Lander Gate") || Hood->Label == TEXT("Six Prints")), FString::Printf(TEXT("the hero arrives at Lander Gate, on Xenolith (%s)"), Hood ? *Hood->Label : TEXT("none")));
		}
		Note(FString::Printf(TEXT("LOOK frame rate at arrival %.0f"), GAverageFPS));
		for (const FPWZoneAnchor& Spot : Mode->GetZoneAnchors())
		{
			Note(FString::Printf(TEXT("LOOK spot %s kind %d at %s %s"), *Spot.AnchorId.ToString(), static_cast<int32>(Spot.Kind), *Spot.Location.ToCompactString(), *Spot.Label));
		}
		if (Hero()) { Hero()->AddDamageResistance(0.95f, 200.f); }
		Shot(TEXT("L_1_settled"));
	});
	// Moving about close to where heroes arrive, then well away from it: the frame rate at each.
	for (int32 Far = 0; Far < 2; ++Far)
	{
		for (int32 k = 0; k < 16; ++k)
		{
			Add(TEXT("Zone look: moving about"), 0.25f, [this, k, Far]()
			{
				APWGameMode* Mode = GM();
				const FPWZoneDef* Def = Mode ? UPWZoneSubsystem::Find(Mode->GetZoneId()) : nullptr;
				const FPWZoneAnchor* Spot = (Mode && Def) ? Mode->FindZoneAnchor(Mode->GetZoneId() == FName(TEXT("Junction")) ? FName(TEXT("Platform")) : Def->SafeArrival) : nullptr;
				if (!Spot || !Hero()) { return; }
				const FVector Want = Spot->Location + Spot->Facing.RotateVector(FVector(Far ? 4500.f : 500.f, 0.f, 0.f)) + FRotator(0.f, k * 45.f, 0.f).RotateVector(FVector(250.f, 0.f, 0.f));
				FHitResult Ground;
				if (GetWorld()->LineTraceSingleByChannel(Ground, Want + FVector(0.f, 0.f, 800.f), Want - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic)) { TeleportHero(Ground.ImpactPoint + FVector(0.f, 0.f, 20.f)); }
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-8.f, k * 45.f, 0.f)); }
			});
		}
		Add(TEXT("Zone look: moving about, counted"), 0.3f, [this, Far]()
		{
			extern ENGINE_API float GAverageFPS;
			const APWPlayerState* PS = HeroState();
			Note(FString::Printf(TEXT("LOOK frame rate moving about %s the arrival spot: %.0f (hero level %d, %d powers)"), Far ? TEXT("45 m from") : TEXT("near"), GAverageFPS, PS ? PS->GetHeroLevel() : 0, PS ? PS->GetPowers().Num() : 0));
			Check(GAverageFPS > 45.f, FString::Printf(TEXT("the frame rate holds moving about %s the arrival spot (%.0f)"), Far ? TEXT("away from") : TEXT("near"), GAverageFPS));
			Shot(Far ? TEXT("L_1_far") : TEXT("L_1_near"));
		});
	}
	for (int32 i = 0; i < 5; ++i)
	{
		Add(TEXT("Zone look: to a corner"), 0.5f, [this, i]()
		{
			APWGameMode* Mode = GM();
			const FPWZoneAnchor* Spot = Mode ? Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("Corner%d"), i + 1))) : nullptr;
			if (!Spot || !Hero()) { return; }
			// A few steps back from the corner, on whatever ground is there.
			FVector Back = Spot->Facing.Vector() * 600.f;
			FVector Stand = Spot->Location + FVector(0.f, 0.f, 60.f);
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByChannel(Ground, Spot->Location + Back + FVector(0.f, 0.f, 600.f), Spot->Location + Back - FVector(0.f, 0.f, 1500.f), ECC_WorldStatic)) { Stand = Ground.ImpactPoint + FVector(0.f, 0.f, 20.f); }
			else { Back = Spot->Facing.Vector(); }
			TeleportHero(Stand);
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-8.f, (-Back).Rotation().Yaw, 0.f)); }
		});
		Add(TEXT("Zone look: the corner"), 3.f, [this, i]()
		{
			APWGameMode* Mode = GM();
			if (!Mode || !Hero() || !Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("Corner%d"), i + 1)))) { return; }
			extern ENGINE_API float GAverageFPS;
			Note(FString::Printf(TEXT("LOOK corner %d frame rate %.0f, hero at height %.0f"), i + 1, GAverageFPS, Hero()->GetActorLocation().Z));
			// (Solid ground close under the feet: a hero knocked off them for a moment by the camp is still on ground.)
			FHitResult Floor;
			const FVector Feet = Hero()->GetActorLocation() - FVector(0.f, 0.f, Hero()->GetSimpleCollisionHalfHeight());
			const bool bFloor = GetWorld()->LineTraceSingleByChannel(Floor, Feet + FVector(0.f, 0.f, 50.f), Feet - FVector(0.f, 0.f, 250.f), ECC_Visibility, FCollisionQueryParams(NAME_None, false, Hero()));
			Check(!Hero()->IsDead() && bFloor, FString::Printf(TEXT("corner %d has ground to stand on"), i + 1));
			Shot(FString::Printf(TEXT("L_2_corner%d"), i + 1));
		});
	}
	// A zone with country laid out by code marks places to look at it from.
	// (-PWViewFrom=18 looks from the nineteenth on: a zone can mark more views than one run photographs.)
	int32 ViewFrom = 0;
	FParse::Value(FCommandLine::Get(), TEXT("PWViewFrom="), ViewFrom);
	for (int32 i = ViewFrom; i < ViewFrom + 18; ++i)
	{
		Add(TEXT("Zone look: to a view"), 0.4f, [this, i]()
		{
			APWGameMode* Mode = GM();
			const FPWZoneAnchor* Spot = Mode ? Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("View%d"), i + 1))) : nullptr;
			if (!Spot || !Hero()) { return; }
			TeleportHero(Spot->Location + FVector(0.f, 0.f, 60.f));
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				PC->SetControlRotation(FRotator(4.f, Spot->Facing.Yaw, 0.f));
				// (-PWViewHigh=2000 looks down on the place from that far up and as far back, to judge how it is laid out.)
				float High = 0.f;
				if (FParse::Value(FCommandLine::Get(), TEXT("PWViewHigh="), High) && High > 0.f)
				{
					const FRotator Look(-28.f, Spot->Facing.Yaw, 0.f);
					FActorSpawnParameters How;
					How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
					if (ACameraActor* Eye = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Look, Spot->Location + FVector(0.f, 0.f, High) - Look.Vector() * High * 0.6f), How))
					{
						Eye->GetCameraComponent()->SetConstraintAspectRatio(false);
						Eye->SetLifeSpan(3.5f);
						PC->SetViewTarget(Eye);
					}
				}
			}
		});
		Add(TEXT("Zone look: the view"), 2.5f, [this, i]()
		{
			APWGameMode* Mode = GM();
			if (!Mode || !Hero() || !Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("View%d"), i + 1)))) { return; }
			extern ENGINE_API float GAverageFPS;
			Note(FString::Printf(TEXT("LOOK view %d frame rate %.0f, neighbourhood %s"), i + 1, GAverageFPS, *Mode->GetCurrentHood().ToString()));
			Shot(FString::Printf(TEXT("L_3_view%d"), i + 1));
		});
	}
	// In the First Nation's country the one a hunt is after is one of theirs, at a boss's size.
	Add(TEXT("Zone look: the war chief"), 0.5f, [this]()
	{
		APWGameMode* Mode = GM();
		if (!Mode || !Hero() || !Cast<APWZoneCanyon>(Mode->GetZoneBuilder())) { return; }
		const FPWZoneAnchor* Gate = Mode->FindZoneAnchor(FName(TEXT("Arrive")));
		if (!Gate) { return; }
		TeleportHero(Gate->Location + FVector(0.f, -1500.f, 60.f));
		const FVector Where = Gate->Location + FVector(0.f, -2100.f, 240.f);
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(2.f, -90.f, 0.f)); }
		const FTransform At(FRotator(0.f, 90.f, 0.f), Where);
		APWEnemyCharacter* Chief = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Chief) { return; }
		Chief->SetupEnemy(EPWEnemyRank::Boss, 20, nullptr, FText::FromString(TEXT("Warchief Hale Ironroot")), EPWFaction::FirstNation);
		Chief->FinishSpawning(At);
		Chief->SpawnDefaultController();
		const UPWAssetSettings* Settings = GetDefault<UPWAssetSettings>();
		const bool bOwn = Settings->VillainLooks.IsValidIndex(Chief->GetVillainLook()) && Settings->VillainLooks[Chief->GetVillainLook()].Kind == FName(TEXT("FirstNationBoss"));
		Check(bOwn && Chief->GetFaction() == EPWFaction::FirstNation, FString::Printf(TEXT("a hunt's boss in the canyon is a First Nation war chief (%s, %.0f health)"), *Chief->GetCharacterName().ToString(), Chief->GetMaxHealth()));
		TestBoss = Chief;
	});
	Add(TEXT("Zone look: the war chief, seen"), 2.5f, [this]()
	{
		if (!TestBoss.IsValid()) { return; }
		Shot(TEXT("L_4_warchief"));
	});
	Add(TEXT("Zone look: the war chief, gone"), 0.3f, [this]()
	{
		if (TestBoss.IsValid()) { TestBoss->Destroy(); }
	});
	Add(TEXT("Zone look: to the contact"), 0.5f, [this]()
	{
		APWGameMode* Mode = GM();
		const APWContactNPC* Contact = Mode ? Mode->GetZoneContact() : nullptr;
		if (!Contact || !Hero()) { return; }
		TeleportHero(Contact->GetActorLocation() + Contact->GetActorForwardVector() * 320.f - FVector(0.f, 0.f, 60.f));
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-4.f, (-Contact->GetActorForwardVector()).Rotation().Yaw, 0.f)); }
	});
	Add(TEXT("Zone look: the contact"), 2.f, [this]() { Shot(TEXT("L_3_contact")); });
	Add(TEXT("Zone look: a job"), 1.f, [this]()
	{
		APWGameMode* Mode = GM();
		const APWContactNPC* Contact = Mode ? Mode->GetZoneContact() : nullptr;
		if (!Contact || !Hero()) { return; }
		TeleportHero(Contact->GetActorLocation() + Contact->GetActorForwardVector() * 170.f - FVector(0.f, 0.f, 60.f));
	});
	Add(TEXT("Zone look: the job"), 1.2f, [this]()
	{
		APWGameMode* Mode = GM();
		if (!Mode || !Hero() || !Mode->GetZoneContact()) { return; }
		Mode->TryInteract(Hero());
		Check(Mode->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("the contact has a job to give (%s)"), *Mode->GetMissionObjectiveText()));
		Mode->AbandonMission();
		Hero()->EndTalk();
	});
	// A fight at each corner, with the whole gang coming on and the hero's powers going off: the frame rate through it.
	for (int32 i = 0; i < 4; ++i)
	{
		Add(TEXT("Zone look: into a fight"), 0.5f, [this, i]()
		{
			APWGameMode* Mode = GM();
			const FPWZoneAnchor* Spot = Mode ? Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("Corner%d"), i + 1))) : nullptr;
			if (!Spot || !Hero()) { return; }
			Hero()->AddDamageResistance(0.99f, 40.f);
			TeleportHero(Spot->Location + FVector(0.f, 0.f, 60.f));
			for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
			{
				if (It->IsDead() || FVector::Dist(It->GetActorLocation(), Spot->Location) > 3000.f) { continue; }
				if (APWEnemyAIController* AI = Cast<APWEnemyAIController>(It->GetController())) { AI->Aggro(Hero(), true); }
			}
		});
		for (int32 k = 0; k < 6; ++k)
		{
			Add(TEXT("Zone look: fighting"), 1.5f, [this, i, k]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero() || !Mode->FindZoneAnchor(FName(*FString::Printf(TEXT("Corner%d"), i + 1)))) { return; }
				extern ENGINE_API float GAverageFPS;
				APWEnemyCharacter* Nearest = nullptr;
				int32 Fighting = 0;
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
				{
					if (It->IsDead()) { continue; }
					const APWEnemyAIController* AI = Cast<APWEnemyAIController>(It->GetController());
					Fighting += AI && AI->GetCombatTarget() ? 1 : 0;
					if (!Nearest || FVector::DistSquared(It->GetActorLocation(), Hero()->GetActorLocation()) < FVector::DistSquared(Nearest->GetActorLocation(), Hero()->GetActorLocation())) { Nearest = *It; }
				}
				RefillHero();
				Hero()->SetCurrentTarget(Nearest);
				Hero()->UsePowerSlot(k % 4);
				Note(FString::Printf(TEXT("LOOK fight at corner %d, moment %d: frame rate %.0f with %d fighting"), i + 1, k + 1, GAverageFPS, Fighting));
				if (k == 5)
				{
					Check(GAverageFPS > 45.f, FString::Printf(TEXT("the frame rate holds in a fight at corner %d (%.0f, %d fighting)"), i + 1, GAverageFPS, Fighting));
					Shot(FString::Printf(TEXT("L_5_fight%d"), i + 1));
				}
			});
		}
	}
	Add(TEXT("Zone look: to the stop"), 0.6f, [this]()
	{
		APWGameMode* Mode = GM();
		const FPWZoneAnchor* Spot = Mode ? Mode->FindZoneAnchor(FName(TEXT("Arrive"))) : nullptr;
		if (Spot && Hero()) { TeleportHero(Spot->Location + FVector(0.f, 0.f, 30.f)); }
	});
	Add(TEXT("Zone look: the stop"), 1.5f, [this]()
	{
		APWGameMode* Mode = GM();
		Check(Mode && Hero() && Mode->FindStopInRange(Hero()) != nullptr, TEXT("standing where they arrived, the hero is offered the line back"));
		Shot(TEXT("L_4_stop"));
	});
	Add(TEXT("Zone look: done"), 0.6f, [this]() {});
}

void UPWSelfTestSubsystem::AddZoneProbeSteps()
{
	UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(GetWorld());
	const int32 Stage = Zones ? Zones->ProbeStage : 0;
	const FName Junction(TEXT("Junction"));
	const FName Platform(TEXT("Platform"));
	auto Stats = [this]()
	{
		const APWPlayerState* PS = HeroState();
		return PS ? FString::Printf(TEXT("level %d, influence %d, %d powers"), PS->GetHeroLevel(), PS->GetInfluence(), PS->GetPowers().Num()) : FString();
	};
	auto Board = [this](FName StopId, int32 NextStage)
	{
		APWGameMode* Mode = GM();
		APWPlayerCharacter* H = Hero();
		const APWTransitStop* Stop = Mode ? Mode->FindStop(StopId) : nullptr;
		Check(Stop && H && Mode->FindStopInRange(H) == Stop, TEXT("standing at the stop, the hero is offered the line"));
		Shot(FString::Printf(TEXT("Z_%d_at_the_stop"), NextStage));
		if (UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld())) { Z->ProbeStage = NextStage; }
		if (Mode && H) { Mode->TryInteract(H); }
		Check(Mode && Mode->IsDeparting(), TEXT("pressing E at the stop starts the trip"));
	};
	auto GoToStop = [this](FName StopId)
	{
		const APWTransitStop* Stop = GM() ? GM()->FindStop(StopId) : nullptr;
		if (Stop) { TeleportHero(Stop->GetActorLocation() + Stop->GetActorRotation().RotateVector(FVector(0.f, -150.f, 0.f))); }
	};

	if (Stage == 0)
	{
		Add(TEXT("Zone probe: the city"), 8.f, [this, Stats, GoToStop]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			APWGameMode* Mode = GM();
			if (!Z || !Mode || !HeroState()) { Check(false, TEXT("the zone list exists")); return; }
			if (Mode) { Mode->CancelEvents(); }
			Check(Mode->IsCityZone() && Z->Zone == UPWZoneSubsystem::CityId, TEXT("a hero with no zone saved starts in the city"));
			HeroState()->AddInfluence(321);
			Z->ProbeNote = Stats();
			Note(FString::Printf(TEXT("ZONES setting out with %s, saving %s"), *Z->ProbeNote, APWPlayerState::IsSavingEnabled() ? TEXT("on") : TEXT("off")));
			Check(!Mode->TravelTo(Hero(), FName(TEXT("ProbeAbsent")), FName(TEXT("Nowhere"))) && !Mode->IsDeparting(), TEXT("a zone whose pack is missing is refused and the hero stays put"));
			GoToStop(UPWZoneSubsystem::CityStation);
		});
		Add(TEXT("Zone probe: boarding in the city"), 1.5f, [this, Board]() { Board(UPWZoneSubsystem::CityStation, 1); });
		return;
	}
	if (Stage == 1 || Stage == 2)
	{
		Add(TEXT("Zone probe: Kestrel Junction"), 3.f, [this, Stats, Stage, Junction, Platform]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			APWGameMode* Mode = GM();
			APWPlayerCharacter* H = Hero();
			if (!Z || !Mode || !H) { Check(false, TEXT("arrived")); return; }
			const FPWZoneAnchor* Spot = Mode->FindZoneAnchor(Platform);
			const float Off = Spot ? FVector::Dist2D(H->GetActorLocation(), Spot->Location) : -1.f;
			Check(Mode->GetZoneId() == Junction && Z->Zone == Junction && Z->Anchor == Platform, Stage == 1 ? TEXT("the line from the city ends at Kestrel Junction") : TEXT("a hero saved at the junction is sent back there when the game starts"));
			Check(Spot && Off >= 0.f && Off < 150.f && Mode->GetArrivalFallbacks() == 0, FString::Printf(TEXT("the hero stands at the platform (%.0f cm off)"), Off));
			Check(H->GetCharacterMovement()->IsMovingOnGround() && !Mode->IsArriving(), TEXT("on solid ground, with control back"));
			Check(Stats() == Z->ProbeNote, FString::Printf(TEXT("level, influence and powers came along (%s)"), *Stats()));
			if (Stage == 1) { Check(Z->LastStation == UPWZoneSubsystem::CityStation, TEXT("the stop last used is remembered apart from where the hero is")); }
			Shot(FString::Printf(TEXT("Z_%d_junction_platform"), Stage));
		});
		if (Stage == 1)
		{
			// The junction is a safe place: nobody to fight, nobody handing out fights, and travellers coming and going.
			Add(TEXT("Zone probe: a safe place"), 10.f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { Check(false, TEXT("at the junction")); return; }
				extern ENGINE_API float GAverageFPS;
				int32 Villains = 0;
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { ++Villains; }
				Check(Mode->IsZoneSettled() && Mode->GetZoneGangs().Num() == 0 && Villains == 0, FString::Printf(TEXT("the junction has no gangs: a hero is safe there (%d villains)"), Villains));
				Check(!Mode->GetZoneContact() && !Mode->GetBreachContact(), TEXT("and nobody there hands out a fight"));
				const APWZoneCrowd* Crowd = Mode->GetZoneCrowd();
				Check(Crowd != nullptr && Crowd->GetNumPlaces() >= 8, FString::Printf(TEXT("it has places for people to gather (%d)"), Crowd ? Crowd->GetNumPlaces() : 0));
				if (Crowd && UPWAssetSettings::Get()->CityLife.People.Num() > 0)
				{
					Check(Crowd->GetNumPeople() >= 24, FString::Printf(TEXT("a crowd of travellers is out (%d people)"), Crowd->GetNumPeople()));
					Check(Crowd->GetNumWalking() >= 3 && Crowd->GetDistanceWalked() > 1000.f, FString::Printf(TEXT("some of them are on their way somewhere (%d walking, %.0f m walked between them)"), Crowd->GetNumWalking(), Crowd->GetDistanceWalked() / 100.f));
				}
				else
				{
					Note(TEXT("no sidewalk people are set up: the junction is only quieter"));
				}
				Note(FString::Printf(TEXT("ZONES crowd: frame rate %.0f at the platform"), GAverageFPS));
				const bool bHall = Mode->GetZoneBuilder() && Mode->GetZoneBuilder()->GetPortalCount() > 0;
				TeleportHero(bHall ? FVector(-600.f, 0.f, 260.f) : FVector(-3000.f, 0.f, 150.f));
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-2.f, bHall ? 180.f : 0.f, 0.f)); }
			});
			Add(TEXT("Zone probe: the crowd, seen"), 2.5f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				Shot(TEXT("Z_1_junction_crowd"));
				const bool bHall = Mode->GetZoneBuilder() && Mode->GetZoneBuilder()->GetPortalCount() > 0;
				TeleportHero(bHall ? FVector(2500.f, 0.f, 260.f) : FVector(-600.f, 0.f, 150.f));
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-2.f, bHall ? 20.f : 180.f, 0.f)); }
			});
			Add(TEXT("Zone probe: the crowd, seen again"), 12.f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				extern ENGINE_API float GAverageFPS;
				Shot(TEXT("Z_1_junction_crowd2"));
				const APWZoneCrowd* Crowd = Mode->GetZoneCrowd();
				if (Crowd && Crowd->GetNumPeople() > 0)
				{
					Check(GAverageFPS > 45.f, FString::Printf(TEXT("the frame rate holds among the crowd (%.0f)"), GAverageFPS));
					Check(Mode->GetTransitStops().Num() == 0 || Crowd->GetTrips() >= 1, FString::Printf(TEXT("travellers leave and arrive by the lines (%d so far)"), Crowd->GetTrips()));
				}
				Check(Mode->GetMissionObjectiveText().Contains(TEXT("safe place")), FString::Printf(TEXT("and the hero is told to take a line out for work (%s)"), *Mode->GetMissionObjectiveText()));
			});
			// The two who stand there have no fights to give: each says which line has work, and the way is marked.
			Add(TEXT("Zone probe: to the stationmaster, who gives no fights"), 0.5f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				const TArray<TWeakObjectPtr<APWContactNPC>>& Who = Mode->GetReferrers();
				Check(Who.Num() == 2 && Who[0].IsValid() && Who[1].IsValid() && Who[0]->bReferral && Who[1]->bReferral, FString::Printf(TEXT("two people at the junction know where the work is (%d)"), Who.Num()));
				Check(Who.Num() == 2 && Who[0].IsValid() && Who[0]->GetContactName().ToString() == TEXT("Stationmaster Odile Varn") && Who[1].IsValid() && Who[1]->GetContactName().ToString() == TEXT("Sergeant Ilse Brandt"), TEXT("the Stationmaster and the Sergeant are back"));
				Check(Mode->GetObjectiveActor() == (Who.Num() > 0 ? Who[0].Get() : nullptr), TEXT("with no word yet, the marker points at the Stationmaster"));
				if (Who.Num() > 0 && Who[0].IsValid()) { TeleportHero(Who[0]->GetActorLocation() + Who[0]->GetActorForwardVector() * 170.f - FVector(0.f, 0.f, 94.f)); }
			});
			Add(TEXT("Zone probe: the stationmaster's word"), 1.2f, [this]()
			{
				APWGameMode* Mode = GM();
				UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
				if (!Mode || !Hero() || !Z || Mode->GetReferrers().Num() < 2) { return; }
				Mode->TryInteract(Hero());
				const FPWZoneDef* To = UPWZoneSubsystem::Find(Z->LeadZone);
				const APWTransitStop* Way = Cast<APWTransitStop>(Mode->GetObjectiveActor());
				int32 Villains = 0;
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It) { ++Villains; }
				Check(Mode->GetMissionState() == EPWMissionState::NotStarted && Villains == 0, TEXT("she gives no job and no fight"));
				Check(To && !To->bSafe && !Z->bLeadBreach, FString::Printf(TEXT("she names a place with work (%s)"), To ? *To->DisplayName : TEXT("none")));
				Check(To && Way && Way->GetToZone() == Z->LeadZone, TEXT("and the marker points at the line there"));
				Check(To && Mode->GetMissionObjectiveText().Contains(To->DisplayName), FString::Printf(TEXT("the hero is told which line to take (%s)"), *Mode->GetMissionObjectiveText()));
				Shot(TEXT("Z_1_junction_master"));
			});
			Add(TEXT("Zone probe: to the sergeant"), 1.f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero() || Mode->GetReferrers().Num() < 2 || !Mode->GetReferrers()[1].IsValid()) { return; }
				Hero()->EndTalk();
				const APWContactNPC* Sergeant = Mode->GetReferrers()[1].Get();
				TeleportHero(Sergeant->GetActorLocation() + Sergeant->GetActorForwardVector() * 170.f - FVector(0.f, 0.f, 94.f));
			});
			Add(TEXT("Zone probe: the sergeant's word"), 1.2f, [this]()
			{
				APWGameMode* Mode = GM();
				UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
				if (!Mode || !Hero() || !Z || Mode->GetReferrers().Num() < 2) { return; }
				Mode->TryInteract(Hero());
				const APWTransitStop* Way = Cast<APWTransitStop>(Mode->GetObjectiveActor());
				Check(Mode->GetMissionState() == EPWMissionState::NotStarted && Z->LeadZone == UPWZoneSubsystem::CityId && Z->bLeadBreach, TEXT("the Sergeant sends a hero to the city's breach unit, and gives no job herself"));
				Check(Way && Way->GetToZone() == UPWZoneSubsystem::CityId && Mode->GetMissionObjectiveText().Contains(TEXT("Captain Oriel Dask")), FString::Printf(TEXT("the city line is marked (%s)"), *Mode->GetMissionObjectiveText()));
				Hero()->EndTalk();
			});
			// From here on the test fills the junction's corners and contact spots as any other zone's are filled, so that
			// zone jobs and doors are tried even on a machine with no pack. The game never does this.
			Add(TEXT("Zone probe: filled for the test"), 0.5f, [this]() { if (GM()) { GM()->OpenSafeZoneForTest(); } });
			Add(TEXT("Zone probe: the yard"), 6.f, [this]()
			{
				APWGameMode* Mode = GM();
				Check(Mode && Mode->GetZoneGangs().Num() == 3 && Mode->CountZoneVillains() >= 9, FString::Printf(TEXT("filled for the test as any other zone is, three gangs hold its corners (%d villains)"), Mode ? Mode->CountZoneVillains() : 0));
				// The stationmaster's jobs are the same kinds as the city's, played against the yard's own gangs.
				APWContactNPC* Master = Mode ? Mode->GetZoneContact() : nullptr;
				Check(Master && Master->GetContactName().ToString() == TEXT("Stationmaster Odile Varn"), TEXT("the junction has a contact of its own"));
				if (Master) { TeleportHero(Master->GetActorLocation() + Master->GetActorForwardVector() * 170.f - FVector(0.f, 0.f, 94.f)); }
			});
			Add(TEXT("Zone probe: the stationmaster"), 1.2f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero() || !Mode->GetZoneContact()) { return; }
				Mode->TryInteract(Hero());
				Shot(TEXT("Z_1_junction_contact"));
				Check(Mode->GetMissionState() == EPWMissionState::Active, FString::Printf(TEXT("she has a job to give (%s)"), *Mode->GetMissionObjectiveText()));
				Check(!Mode->TravelTo(Hero(), UPWZoneSubsystem::CityId, UPWZoneSubsystem::CityStation) && !Mode->IsDeparting(), TEXT("a hero with a job in hand is told to finish it before travelling"));
				Hero()->EndTalk();
			});
			// Walking about between the two contacts, who turn to watch: the frame rate has to hold up while they do.
			for (int32 k = 0; k < 14; ++k)
			{
				Add(TEXT("Zone probe: round the contacts"), 0.25f, [this, k]()
				{
					const APWContactNPC* Master = GM() ? GM()->GetZoneContact() : nullptr;
					if (!Master || !Hero()) { return; }
					TeleportHero(Master->GetActorLocation() + FRotator(0.f, k * 40.f, 0.f).RotateVector(FVector(420.f, 0.f, 0.f)) - FVector(0.f, 0.f, 94.f));
				});
			}
			Add(TEXT("Zone probe: round the contacts, counted"), 0.3f, [this]()
			{
				extern ENGINE_API float GAverageFPS;
				Check(GAverageFPS > 45.f, FString::Printf(TEXT("the frame rate holds while the contacts turn to watch the hero (%.0f)"), GAverageFPS));
			});
			// The job itself: among the crew it sends the hero after, with all of them coming on.
			Add(TEXT("Zone probe: to the crew"), 0.4f, [this]()
			{
				APWGameMode* Mode = GM();
				const APWEnemySpawnGroup* Crew = Mode ? Mode->GetMissionGroup() : nullptr;
				if (!Crew || !Hero()) { Note(TEXT("the job is not a hunt: no fight measured")); return; }
				Hero()->AddDamageResistance(0.99f, 40.f);
				TeleportHero(Crew->GetActorLocation() + FVector(-380.f, 0.f, 0.f));
				for (const TWeakObjectPtr<APWEnemyCharacter>& V : Crew->GetMembers())
				{
					if (APWEnemyAIController* AI = V.IsValid() ? Cast<APWEnemyAIController>(V->GetController()) : nullptr) { AI->Aggro(Hero(), true); }
				}
			});
			Add(TEXT("Zone probe: the fight"), 9.f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				extern ENGINE_API float GAverageFPS;
				int32 Near = 0, Fighting = 0;
				for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
				{
					if (It->IsDead()) { continue; }
					Near += FVector::Dist(It->GetActorLocation(), Hero()->GetActorLocation()) < 2000.f ? 1 : 0;
					const APWEnemyAIController* AI = Cast<APWEnemyAIController>(It->GetController());
					Fighting += AI && AI->GetCombatTarget() ? 1 : 0;
				}
				Shot(TEXT("Z_1_junction_fight"));
				Note(FString::Printf(TEXT("ZONES fight: %d villains within 20 m, %d fighting, frame rate %.0f"), Near, Fighting, GAverageFPS));
				if (Mode->GetMissionGroup()) { Check(GAverageFPS > 45.f, FString::Printf(TEXT("the frame rate holds in a fight with the job's crew (%.0f, %d fighting)"), GAverageFPS, Fighting)); }
				Mode->AbandonMission();
				Check(Mode->GetMissionState() == EPWMissionState::NotStarted, TEXT("and the hero may travel again once the job is dropped"));
			});
			// A job behind a door, taken in this zone: in by its door and out by the same one.
			Add(TEXT("Zone probe: walk up to the sergeant"), 0.6f, [this]()
			{
				APWContactNPC* Sergeant = GM() ? GM()->GetBreachContact() : nullptr;
				Check(Sergeant && Sergeant->bBreachContact, TEXT("the junction has a contact whose jobs are behind a door"));
				if (Sergeant) { TeleportHero(Sergeant->GetActorLocation() + Sergeant->GetActorForwardVector() * 170.f - FVector(0.f, 0.f, 94.f)); }
			});
			Add(TEXT("Zone probe: the sergeant's job"), 1.2f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero() || !Mode->GetBreachContact()) { return; }
				if (HeroState() && HeroState()->GetHeroLevel() < Mode->GetBreachContact()->MinLevel) { Mode->GetBreachContact()->MinLevel = 1; }
				Mode->ForceDoorKind = 0;
				Mode->TryInteract(Hero());
				Hero()->EndTalk();
				const APWMissionDoor* Door = Mode->GetStreetDoor();
				const FPWZoneDef* Def = UPWZoneSubsystem::Find(Mode->GetZoneId());
				Check(Mode->IsMissionInside() && Door && Def && Def->Bounds.IsInsideXY(Door->GetActorLocation()), FString::Printf(TEXT("the job is behind a door that stands in the yard (%s)"), Door ? *Door->GetActorLocation().ToCompactString() : TEXT("none")));
				RefillHero();
				Hero()->AddDamageResistance(0.95f, 60.f);
			});
			Add(TEXT("Zone probe: through the door"), 25.f, [this, Junction]()
			{
				APWGameMode* Mode = GM();
				UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
				if (!Mode || !Hero() || !Z) { return; }
				Check(Mode->IsInteriorPopulated(), TEXT("the inside is loaded and its villains are standing ready"));
				const bool bIn = Mode->EnterInterior(Hero());
				Check(bIn && Mode->IsHeroInside() && Z->DoorZone == Junction && !Z->DoorSpot.IsZero(), TEXT("going in remembers which zone and which door"));
			});
			Add(TEXT("Zone probe: inside"), 3.5f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				Shot(TEXT("Z_1_junction_inside"));
			});
			// (A picture is taken on the next frame: leaving goes in a step of its own.)
			Add(TEXT("Zone probe: out again"), 0.6f, [this]()
			{
				APWGameMode* Mode = GM();
				if (!Mode || !Hero()) { return; }
				const APWCityLook* Look = APWCityLook::Get(this);
				Check(Look && Look->IsIndoors(), TEXT("behind the door the zone's sun, sky and haze are put away"));
				Check(Mode->IsHeroInside() && FMath::Abs(Hero()->GetActorLocation().Z) > 3000.f, FString::Printf(TEXT("the zone's edge leaves a hero behind a door alone (at height %.0f)"), Hero()->GetActorLocation().Z));
				const APWMissionDoor* Door = Mode->GetStreetDoor();
				const FVector Stand = Door ? Door->GetStandPoint() : FVector::ZeroVector;
				Mode->LeaveInterior(Hero());
				const UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
				Check(Door && FVector::Dist2D(Hero()->GetActorLocation(), Stand) < 150.f && Z && Z->DoorZone.IsNone(), TEXT("coming out puts the hero at that same door, and the door is forgotten"));
				Mode->AbandonMission();
			});
			Add(TEXT("Zone probe: the yard, looked at"), 0.6f, [this]()
			{
				extern ENGINE_API float GAverageFPS;
				Note(FString::Printf(TEXT("ZONES junction frame rate %.0f"), GAverageFPS));
				TeleportHero(FVector(-3000.f, 0.f, 0.f));
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-6.f, 0.f, 0.f)); }
			});
			Add(TEXT("Zone probe: the yard, seen"), 1.2f, [this]() { Shot(TEXT("Z_1_junction_yard")); });
			// The junction is dressed: brick, track, wagons, a station and a town behind the walls.
			Add(TEXT("Zone probe: what the yard is made of"), 0.3f, [this]()
			{
				const APWZoneBuilder* Built = GM() ? GM()->GetZoneBuilder() : nullptr;
				const bool bOurs = FPackageName::DoesPackageExist(TEXT("/Game/PW/Zones/M_PW_ZoneSurface"));
				// The round hall is a few very large pieces of its kit; the yard and the terminal are many small ones.
				const bool bHall = UPWZoneSubsystem::HasPack(TEXT("/Game/Sun_Temple_Kit"));
				Check(Built && Built->GetPieceCount() > (bHall ? 60 : 250), FString::Printf(TEXT("the junction is a dressed place, not a few boxes (%d shapes)"), Built ? Built->GetPieceCount() : 0));
				Check(Built && Built->HasSurface() == bOurs, bOurs ? TEXT("its shapes wear our own brick, steel and timber") : TEXT("without our surface material it is flat paint, and still stands"));
				FHitResult Hit;
				const bool bKit = bHall || UPWZoneSubsystem::HasPack(TEXT("/Game/ModularSciFiEnv_I"));
				Check(Built && Built->IsUnderRoof() == bKit, bKit ? TEXT("with the sun temple or modular sci-fi kit here the junction is under a roof") : TEXT("without either kit the junction is the open goods yard"));
				Check(Built && (Built->GetPortalCount() > 0) == bHall, bHall ? TEXT("with the sun temple kit here the lines out are portals") : TEXT("without the sun temple kit there are no portals"));
				if (Built && Built->GetPortalCount() > 0)
				{
					// The round hall: a lit ring for every line that can be ridden, a dome overhead, a wall behind the
					// rings, and a great hall through the door that villains can walk the length of.
					int32 Lines = 0;
					const FPWZoneDef* Def = UPWZoneSubsystem::Find(FName(TEXT("Junction")));
					for (int32 i = 0; Def && i < Def->Connections.Num(); ++i)
					{
						const FPWZoneDef* To = UPWZoneSubsystem::Find(Def->Connections[i].ToZone);
						bool bThere = To != nullptr;
						for (int32 k = 0; To && bThere && k < To->RequiredPacks.Num(); ++k) { bThere = UPWZoneSubsystem::HasPack(To->RequiredPacks[k]); }
						Lines += bThere ? 1 : 0;
					}
					Check(Built->GetPortalCount() == Lines, FString::Printf(TEXT("every line that can be ridden has its lit ring (%d rings, %d lines)"), Built->GetPortalCount(), Lines));
					Check(Built->GetArrivalLightCount() == Lines, FString::Printf(TEXT("and a disc of light under a beam where a hero arrives by it (%d)"), Built->GetArrivalLightCount()));
					Check(FPackageName::DoesPackageExist(TEXT("/Game/PW/Zones/M_PW_Portal")), TEXT("the portals have our own turning energy to wear"));
					const bool bDome = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-2136.f, 1500.f, 400.f), FVector(-2136.f, 1500.f, 6000.f), ECC_Visibility);
					Check(bDome && Hit.ImpactPoint.Z > 1500.f && Hit.ImpactPoint.Z < 3300.f, FString::Printf(TEXT("the round hall has its dome overhead (at %.0f)"), Hit.ImpactPoint.Z));
					const bool bRound = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-3600.f, 0.f, 1500.f), FVector(-9000.f, 0.f, 1500.f), ECC_Visibility);
					Check(bRound && Hit.ImpactPoint.X > -6200.f, FString::Printf(TEXT("and a wall behind the rings (at %.0f)"), Hit.ImpactPoint.X));
					const bool bFloor = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-3336.f, 0.f, 900.f), FVector(-3336.f, 0.f, -600.f), ECC_Visibility);
					Check(bFloor && Hit.ImpactPoint.Z > -50.f && Hit.ImpactPoint.Z < 400.f, FString::Printf(TEXT("the kit's own floor can be stood on (at %.0f)"), Hit.ImpactPoint.Z));
					int32 Reached = 0;
					UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
					for (const FVector& Wing : { FVector(4000.f, -3600.f, 0.f), FVector(4000.f, 3600.f, 0.f), FVector(5000.f, 0.f, 0.f) })
					{
						const UNavigationPath* Route = Nav ? UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), FVector(-1136.f, 0.f, 150.f), Wing) : nullptr;
						Reached += Route && Route->IsValid() && !Route->IsPartial() ? 1 : 0;
					}
					Check(Reached == 3, FString::Printf(TEXT("all three parts of the great hall can be walked to from the round hall (%d of 3)"), Reached));
				}
				else if (Built && Built->IsUnderRoof())
				{
					// Indoors: a roof over the hall, a wall round it, a floor in each wing, and nothing to walk on outside.
					const bool bRoof = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-3000.f, 0.f, 200.f), FVector(-3000.f, 0.f, 3000.f), ECC_Visibility);
					Check(bRoof && Hit.ImpactPoint.Z > 700.f && Hit.ImpactPoint.Z < 1000.f, FString::Printf(TEXT("the arrivals hall has a roof (at %.0f)"), Hit.ImpactPoint.Z));
					const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, FVector(-3000.f, 0.f, 200.f), FVector(-9000.f, 0.f, 200.f), ECC_Visibility);
					Check(bWall && Hit.ImpactPoint.X > -6100.f, FString::Printf(TEXT("and a west wall behind the platforms (at %.0f)"), Hit.ImpactPoint.X));
					int32 Reached = 0;
					UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
					for (const FVector& Wing : { FVector(2500.f, -2900.f, 0.f), FVector(3200.f, 2600.f, 0.f), FVector(-800.f, 3600.f, 0.f) })
					{
						const UNavigationPath* Route = Nav ? UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), FVector(-3800.f, 0.f, 0.f), Wing) : nullptr;
						Reached += Route && Route->IsValid() && !Route->IsPartial() ? 1 : 0;
					}
					Check(Reached == 3, FString::Printf(TEXT("all three wings can be walked to from the arrivals hall (%d of 3)"), Reached));
				}
				else
				{
					const bool bVan = GetWorld()->LineTraceSingleByChannel(Hit, FVector(3650.f, -1100.f, 900.f), FVector(3650.f, -1100.f, 0.f), ECC_WorldStatic);
					Check(bVan && Hit.ImpactPoint.Z > 250.f, FString::Printf(TEXT("a van stands on the south siding (top at %.0f)"), Hit.ImpactPoint.Z));
					const bool bOut = GetWorld()->LineTraceSingleByChannel(Hit, FVector(30000.f, 20000.f, 900.f), FVector(30000.f, 20000.f, -900.f), ECC_WorldStatic);
					Check(bOut, TEXT("there is ground far beyond the walls"));
				}
			});
			{
				struct FView { const TCHAR* Name; FVector From; FRotator Look; };
				static const FView Views[] = {
					{ TEXT("Z_1_junction_station"), FVector(-3300.f, 900.f, 0.f), FRotator(4.f, 200.f, 0.f) },
					{ TEXT("Z_1_junction_tracks"), FVector(-3900.f, -350.f, 0.f), FRotator(-2.f, -8.f, 0.f) },
					{ TEXT("Z_1_junction_sidings"), FVector(1500.f, -2000.f, 0.f), FRotator(0.f, 35.f, 0.f) },
					{ TEXT("Z_1_junction_shed"), FVector(1000.f, -1700.f, 0.f), FRotator(2.f, -40.f, 0.f) },
					{ TEXT("Z_1_junction_coal"), FVector(1700.f, 1900.f, 0.f), FRotator(2.f, 45.f, 0.f) },
					{ TEXT("Z_1_junction_tower"), FVector(-1900.f, 2000.f, 0.f), FRotator(8.f, 120.f, 0.f) },
					{ TEXT("Z_1_junction_gates"), FVector(3400.f, 300.f, 0.f), FRotator(6.f, -5.f, 0.f) },
					{ TEXT("Z_1_junction_wall"), FVector(-600.f, -5300.f, 0.f), FRotator(0.f, -70.f, 0.f) },
				};
				// The same eight pictures of the terminal, when that is what was built.
				static const FView Indoors[] = {
					{ TEXT("Z_1_junction_station"), FVector(-3300.f, 900.f, 0.f), FRotator(4.f, 200.f, 0.f) },
					{ TEXT("Z_1_junction_tracks"), FVector(-5200.f, -300.f, 0.f), FRotator(2.f, 5.f, 0.f) },
					{ TEXT("Z_1_junction_sidings"), FVector(-2400.f, 0.f, 0.f), FRotator(2.f, 0.f, 0.f) },
					{ TEXT("Z_1_junction_shed"), FVector(1200.f, -1900.f, 0.f), FRotator(2.f, -35.f, 0.f) },
					{ TEXT("Z_1_junction_coal"), FVector(1900.f, 1200.f, 0.f), FRotator(2.f, 45.f, 0.f) },
					{ TEXT("Z_1_junction_tower"), FVector(-800.f, 1800.f, 0.f), FRotator(4.f, 90.f, 0.f) },
					{ TEXT("Z_1_junction_gates"), FVector(-4000.f, 300.f, 0.f), FRotator(6.f, 175.f, 0.f) },
					{ TEXT("Z_1_junction_wall"), FVector(1000.f, 0.f, 0.f), FRotator(4.f, 180.f, 0.f) },
				};
				// And of the round hall of portals and the great hall behind it.
				static const FView Halls[] = {
					{ TEXT("Z_1_junction_station"), FVector(-900.f, 0.f, 260.f), FRotator(8.f, 180.f, 0.f) },
					{ TEXT("Z_1_junction_tracks"), FVector(-3500.f, 0.f, 260.f), FRotator(4.f, 180.f, 0.f) },
					{ TEXT("Z_1_junction_sidings"), FVector(-2136.f, -1500.f, 260.f), FRotator(38.f, 90.f, 0.f) },
					{ TEXT("Z_1_junction_shed"), FVector(-3000.f, 1000.f, 260.f), FRotator(4.f, 150.f, 0.f) },
					{ TEXT("Z_1_junction_coal"), FVector(2600.f, 0.f, 260.f), FRotator(6.f, 0.f, 0.f) },
					{ TEXT("Z_1_junction_tower"), FVector(3000.f, -2300.f, 260.f), FRotator(8.f, -60.f, 0.f) },
					{ TEXT("Z_1_junction_gates"), FVector(4800.f, 600.f, 260.f), FRotator(8.f, 185.f, 0.f) },
					{ TEXT("Z_1_junction_wall"), FVector(-600.f, 0.f, 260.f), FRotator(8.f, 0.f, 0.f) },
				};
				for (int32 v = 0; v < UE_ARRAY_COUNT(Views); ++v)
				{
					Add(TEXT("Zone probe: round the yard"), 0.5f, [this, v]()
					{
						const APWZoneBuilder* Built = GM() ? GM()->GetZoneBuilder() : nullptr;
						const FView& View = Built && Built->GetPortalCount() > 0 ? Halls[v] : (Built && Built->IsUnderRoof() ? Indoors[v] : Views[v]);
						TeleportHero(View.From);
						if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(View.Look); }
					});
					Add(TEXT("Zone probe: round the yard, seen"), 1.f, [this, v]() { Shot(Views[v].Name); });
				}
				Add(TEXT("Zone probe: back to the middle"), 0.5f, [this]()
				{
					extern ENGINE_API float GAverageFPS;
					Note(FString::Printf(TEXT("ZONES dressed junction frame rate %.0f"), GAverageFPS));
					Check(GAverageFPS > 45.f, FString::Printf(TEXT("the dressed yard keeps its frame rate (%.0f)"), GAverageFPS));
					TeleportHero(FVector(-3000.f, 0.f, 0.f));
					if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(-6.f, 0.f, 0.f)); }
				});
			}
			Add(TEXT("Zone probe: the map"), 0.5f, [this]() { if (Hero()) { Hero()->SetMapOpen(true); } });
			Add(TEXT("Zone probe: the map, seen"), 0.6f, [this]() { Shot(TEXT("Z_1_junction_map")); });
			Add(TEXT("Zone probe: the map, read"), 0.4f, [this]()
			{
				const APlayerController* PC = GetWorld()->GetFirstPlayerController();
				const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
				// Three gang corners, two contacts, the stop and the signal mast.
				Check(HUD && HUD->GetLastMapMarkers() >= 7, FString::Printf(TEXT("the map shows the junction's corners, contacts, stop and landmark (%d markers)"), HUD ? HUD->GetLastMapMarkers() : 0));
				if (Hero()) { Hero()->SetMapOpen(false); }
			});
			Add(TEXT("Zone probe: far above"), 0.5f, [this]() { if (Hero()) { Hero()->SetActorLocation(FVector(-3000.f, 0.f, 7000.f), false, nullptr, ETeleportType::TeleportPhysics); } });
			Add(TEXT("Zone probe: the ceiling"), 0.6f, [this]()
			{
				const float Z = Hero() ? Hero()->GetActorLocation().Z : 0.f;
				const APWZoneBuilder* Built = GM() ? GM()->GetZoneBuilder() : nullptr;
				Check(Z < (Built && Built->IsUnderRoof() ? Built->GetRoofHeight() : 2800.f), FString::Printf(TEXT("a hero put far above the yard is held under its ceiling (at %.0f)"), Z));
				if (Hero()) { Hero()->SetActorLocation(FVector(-9000.f, 800.f, 300.f), false, nullptr, ETeleportType::TeleportPhysics); }
			});
			Add(TEXT("Zone probe: the edge"), 0.6f, [this]()
			{
				const float X = Hero() ? Hero()->GetActorLocation().X : 0.f;
				Check(X > -6000.f, FString::Printf(TEXT("a hero put outside the yard is brought back inside its edge (at %.0f)"), X));
				if (Hero()) { Hero()->SetActorLocation(FVector(-3000.f, 0.f, -900.f), false, nullptr, ETeleportType::TeleportPhysics); }
			});
			Add(TEXT("Zone probe: under the world"), 0.8f, [this, Junction]()
			{
				const FPWZoneAnchor* Yard = GM() ? GM()->FindZoneAnchor(FName(TEXT("Yard"))) : nullptr;
				const float Off = (Yard && Hero()) ? FVector::Dist2D(Hero()->GetActorLocation(), Yard->Location) : -1.f;
				// Either the hero's own fall recovery (back to where they last stood) or the zone's (its safe spot) gets there first.
				const FPWZoneDef* Def = UPWZoneSubsystem::Find(Junction);
				Check(Off >= 0.f && Def && Def->Bounds.IsInsideXY(Hero()->GetActorLocation()) && Hero()->GetActorLocation().Z > 0.f && Hero()->GetActorLocation().Z < 400.f,
					FString::Printf(TEXT("a hero under the world is stood back on the yard's ground (%.0f cm from its safe spot)"), Off));
				UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
				if (!Z) { return; }
				if (APWPlayerState::IsSavingEnabled())
				{
					// As if the game were closed here and started again: the save alone has to bring the hero back.
					HeroState()->SaveProgress();
					const UPWSaveGame* Saved = Cast<UPWSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("ParagonHeroSelfTest"), 0));
					Check(Saved && Saved->ZoneId == Junction && Saved->ArrivalAnchor == FName(TEXT("Platform")), TEXT("the save says the hero is at Kestrel Junction's platform"));
					Z->ForgetSession();
					Z->ProbeStage = 2;
					UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/Maps/Lvl_City")));
				}
				else
				{
					Note(TEXT("ZONES saving is off: the restart check is skipped (run with -PWSelfTestSave for it)"));
					Z->ProbeStage = 3;
					GM()->SelfTestTrip(Junction, FName(TEXT("NoSuchStop")));
				}
			});
		}
		else
		{
			Add(TEXT("Zone probe: a ticket to nowhere"), 1.f, [this, Junction]()
			{
				if (UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld())) { Z->ProbeStage = 3; }
				if (GM()) { GM()->SelfTestTrip(Junction, FName(TEXT("NoSuchStop"))); }
			});
		}
		return;
	}
	if (Stage == 3)
	{
		Add(TEXT("Zone probe: a ticket to nowhere, arrived"), 3.f, [this, Stats, Junction, GoToStop, Platform]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			APWGameMode* Mode = GM();
			if (!Z || !Mode || !Hero()) { Check(false, TEXT("arrived")); return; }
			const FPWZoneAnchor* Yard = Mode->FindZoneAnchor(FName(TEXT("Yard")));
			const float Off = Yard ? FVector::Dist2D(Hero()->GetActorLocation(), Yard->Location) : -1.f;
			Check(Mode->GetZoneId() == Junction && Mode->GetArrivalFallbacks() == 1 && Off >= 0.f && Off < 150.f, FString::Printf(TEXT("an arrival spot that does not exist puts the hero on the zone's safe spot (%.0f cm off)"), Off));
			Check(Z->Zone == Junction && Z->Anchor == FName(TEXT("Yard")) && Stats() == Z->ProbeNote, TEXT("and that spot, with the hero unchanged, is what is remembered"));
			// Every line out of the junction has a stop exactly when its place can be opened on this machine.
			int32 Lines = 0;
			int32 Wrong = 0;
			if (const FPWZoneDef* Here = UPWZoneSubsystem::Find(Junction))
			{
				for (const FPWZoneConnection& Line : Here->Connections)
				{
					const FPWZoneDef* To = UPWZoneSubsystem::Find(Line.ToZone);
					bool bOpen = To != nullptr;
					for (int32 i = 0; To && i < To->RequiredPacks.Num(); ++i) { bOpen &= UPWZoneSubsystem::HasPack(To->RequiredPacks[i]); }
					Lines += bOpen ? 1 : 0;
					Wrong += (Mode->FindStop(Line.FromAnchor) != nullptr) == bOpen ? 0 : 1;
				}
			}
			Check(Lines >= 1 && Wrong == 0, FString::Printf(TEXT("the junction has a stop for each place installed here and none for the rest (%d lines)"), Lines));
			const FPWZoneDef* Spire = UPWZoneSubsystem::Find(FName(TEXT("Aurelis")));
			Check(Spire && Spire->RequiredPacks.Num() == 1 && Mode->FindZoneAnchor(FName(TEXT("PlatformSpire"))), TEXT("Aurelis Spire is on the line from its own platform"));
			// The world beyond: its own platform and picture, and the hardest levels on the line.
			const FPWZoneDef* Star = UPWZoneSubsystem::Find(FName(TEXT("Xenolith")));
			Check(Star && Star->RequiredPacks.Num() == 1 && Mode->FindZoneAnchor(FName(TEXT("PlatformStar"))) && Star->MinLevel == 13 && Star->MaxLevel == 17 && UPWZoneSubsystem::ArtFileFor(Star->ZoneId),
				TEXT("Xenolith, the alien world, is on the line from its own platform with its own picture"));
			{
				// Zone Mastery: the rules, on a record of its own (a fixture: no hero is changed by this).
				const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
				const FPWMasteryZone* Reach = Mastery ? Mastery->Find(FName(TEXT("Canyon"))) : nullptr;
				const FPWMasteryZone* Xeno = Mastery ? Mastery->Find(FName(TEXT("Xenolith"))) : nullptr;
				Check(Mastery && Mastery->GetZones().Num() == 2 && Reach && Xeno && Reach->Files.Num() == 10 && Reach->Places.Num() == 12 && Reach->History.Num() == 14 && Reach->Arcs.Num() == 6
					&& Xeno->Files.Num() == 10 && Xeno->Places.Num() == 12 && Xeno->History.Num() == 5 && Xeno->Arcs.Num() == 4,
					FString::Printf(TEXT("Zone Mastery reads both pilot manifests from the data file (%d zones, %d errors)"), Mastery ? Mastery->GetZones().Num() : 0, Mastery ? Mastery->GetErrors().Num() : -1));
				if (Xeno && Reach)
				{
					Check(!Xeno->IsGateLive() && !Reach->IsGateLive() && Xeno->Unbound.Num() > 0, FString::Printf(TEXT("neither signature is locked while a required story cannot be played (%s)"), Xeno->Unbound.Num() > 0 ? *Xeno->Unbound[0] : TEXT("nothing held off")));
					const FPWMasteryZone Gated = UPWMasterySubsystem::MakeFixture(*Xeno);
					FPWMasteryState State;
					TArray<FString> Says;
					FString Why;
					Check(!UPWMasterySubsystem::CanStartSignature(&Gated, State, Why) && !Why.IsEmpty() && UPWMasterySubsystem::CanStartSignature(Xeno, State, Why) && UPWMasterySubsystem::CanStartSignature(nullptr, State, Why),
						TEXT("a live gate refuses a new hero and says what is missing; a zone without one never refuses"));
					// Everything but one file, one plaque: the bible's own example is 96%.
					for (int32 i = 0; i < Gated.Files.Num() - 1; ++i) { UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::FileViewed, Gated.Files[i].Id, Says); }
					for (const FPWMasteryPlace& Place : Gated.Places) { UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::DistrictEntered, Place.District, Says); }
					for (int32 i = 0; i < Gated.Places.Num() - 1; ++i) { UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::PlaqueViewed, Gated.Places[i].Plaque, Says); }
					for (const FName Arc : Gated.Arcs) { UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::RegionalArcCommitted, Arc, Says); }
					FPWMasteryView Seen = UPWMasterySubsystem::View(Gated, State);
					Check(Seen.Percent == 96 && Seen.Have[EPWSeal::Intelligence] == 9 && Seen.Have[EPWSeal::Explorer] == 23 && Seen.bSeal[EPWSeal::Historian] && Seen.bSeal[EPWSeal::Protector] && !Seen.bAvailable,
						FString::Printf(TEXT("nine files, 23 of 24 places and every story is 96%% and two seals (%d%%, %d/%d files, %d/%d places)"), Seen.Percent, Seen.Have[0], Seen.Need[0], Seen.Have[1], Seen.Need[1]));
					Check(Seen.Have[EPWSeal::Historian] == 5, TEXT("finishing the stories restores every chapter of the timeline, with no plaque needed"));
					// Something that is not asked for, and a second time, earn nothing.
					const int32 Had = State.Receipts.Num();
					const bool bJunk = UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::FileViewed, FName(TEXT("NotAFile")), Says) || UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::PlaqueViewed, Gated.Places[0].Plaque, Says);
					Check(!bJunk && State.Receipts.Num() == Had, TEXT("an unknown file and a plaque read twice earn nothing"));
					UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::FileViewed, Gated.Files.Last().Id, Says);
					Seen = UPWMasterySubsystem::View(Gated, State);
					Check(Seen.Percent == 98 && !Seen.bAvailable && !UPWMasterySubsystem::CanStartSignature(&Gated, State, Why), FString::Printf(TEXT("three seals and one plaque short is 98%% and still locked (%d%%)"), Seen.Percent));
					// Finishing the signature without the four seals (a hero from before the gate) keeps the finish but is not mastery yet.
					FPWMasteryState Early = State;
					UPWMasterySubsystem::Reduce(Gated, Early, EPWMasteryEvent::SignatureCommitted, Gated.Signature, Says);
					Check(!UPWMasterySubsystem::View(Gated, Early).bMaster && UPWMasterySubsystem::CanStartSignature(&Gated, Early, Why), TEXT("a finish from before the gate is kept, opens the way back in, and is not mastery until the seals are earned"));
					Says.Reset();
					UPWMasterySubsystem::Reduce(Gated, Early, EPWMasteryEvent::PlaqueViewed, Gated.Places.Last().Plaque, Says);
					Check(UPWMasterySubsystem::View(Gated, Early).bMaster && !Early.Receipts.Contains(UPWMasterySubsystem::Key(Gated.Zone, TEXT("Invite"))), TEXT("that hero becomes Master on the last seal without replaying the story, and is not invited to it again"));
					Says.Reset();
					UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::PlaqueViewed, Gated.Places.Last().Plaque, Says);
					Seen = UPWMasterySubsystem::View(Gated, State);
					Check(Seen.bAvailable && Seen.Percent == 100 && !Seen.bMaster && UPWMasterySubsystem::CanStartSignature(&Gated, State, Why) && State.Receipts.Contains(UPWMasterySubsystem::Key(Gated.Zone, TEXT("Invite"))),
						FString::Printf(TEXT("the fourth seal opens the signature story once, at 100%%, with one invitation (%s)"), Says.Num() > 0 ? *Says.Last() : TEXT("nothing said")));
					const int32 Full = State.Receipts.Num();
					UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::SignatureCommitted, Gated.Signature, Says);
					const bool bAgain = UPWMasterySubsystem::Reduce(Gated, State, EPWMasteryEvent::SignatureCommitted, Gated.Signature, Says);
					Check(UPWMasterySubsystem::View(Gated, State).bMaster && !bAgain && State.Receipts.Num() == Full + 3, TEXT("finishing the signature story makes the hero Master of the zone, once"));
					Check(!State.Receipts.Contains(UPWMasterySubsystem::Key(FName(TEXT("Canyon")), TEXT("Opened"))) && !UPWMasterySubsystem::View(*Reach, State).bSeal[0], TEXT("nothing earned on Xenolith counts in Mercy's Reach"));
					// A manifest with a mistake in it is left out, never trusted.
					TArray<FPWMasteryZone> Parsed;
					TArray<FString> Errors;
					UPWMasterySubsystem::Parse(TEXT("{\"schema\":1,\"zones\":[{\"zone\":\"T\",\"edition\":1,\"recovery\":\"d\",\"signature\":\"S\",\"signatureName\":\"n\",\"masterTitle\":\"m\",\"requiredArcs\":[\"A\"],\"files\":[[\"F\",\"n\",\"A\",\"h\",\"r\"],[\"F\",\"n\",\"A\",\"h\",\"r\"]],\"places\":[[\"D\",\"n\",\"P\",\"s\",\"d\",\"r\"]],\"history\":[[\"H\",\"t\",\"A\",\"d\",\"s\"]]}]}"), Parsed, Errors);
					Check(Parsed.Num() == 0 && Errors.Num() > 0, FString::Printf(TEXT("a manifest that lists a file twice is rejected (%s)"), Errors.Num() > 0 ? *Errors[0] : TEXT("no error")));
					// And the record travels with the saved hero.
					if (APWPlayerState* State0 = Hero() ? Hero()->GetPlayerState<APWPlayerState>() : nullptr)
					{
						const FPWMasteryState Kept = State0->GetMastery();
						FPWMasteryState Marked = Kept;
						Marked.Receipts.Add(FName(TEXT("ZM.Test.Mark")));
						State0->SetMastery(Marked);
						UPWSaveGame* Snap = State0->MakeSnapshot();
						Check(Snap && Snap->Mastery.Receipts.Contains(FName(TEXT("ZM.Test.Mark"))) && Snap->Mastery.Schema == 1, TEXT("the mastery record is part of the saved hero"));
						State0->SetMastery(Kept);
					}
				}
			}
			{
				// The Last Crossing (arc A01): every way through its data, as the writer's own rehearsal walks it.
				FPWStoryArc Arc;
				TArray<FString> Errors;
				const bool bRead = Arc.Load(APWCrossing::DataDir(), Errors);
				Check(bRead && Arc.Nodes.Num() == 61 && Arc.Lines.Num() == 199 && Arc.Sequences.Num() == 12 && Arc.Missions.Num() == 6 && Arc.Evidence.Num() == 9 && Arc.Ambient.Num() == 32,
					FString::Printf(TEXT("The Last Crossing's data reads whole: %d nodes, %d lines, %d scenes (%s)"), Arc.Nodes.Num(), Arc.Lines.Num(), Arc.Sequences.Num(), Errors.Num() > 0 ? *Errors[0] : TEXT("no faults")));
				if (bRead)
				{
					const FPWStoryArc::FAudit Walk = Arc.Audit({ TEXT("clock"), TEXT("ramp"), TEXT("priority"), TEXT("warningMode") });
					Check(Walk.Faults.Num() == 0 && Walk.Nodes == 61 && Walk.Edges == 86 && Walk.Lines == 167 && Walk.States == 676 && Walk.Expiries == 7 && Walk.Endings == 24,
						FString::Printf(TEXT("every way through it holds, exactly as its rehearsal counts them: %d nodes, %d ways, %d lines, %d positions, %d deadlines, %d endings (%s)"),
							Walk.Nodes, Walk.Edges, Walk.Lines, Walk.States, Walk.Expiries, Walk.Endings, Walk.Faults.Num() > 0 ? *Walk.Faults[0] : TEXT("no faults")));
					// A hero's place in it survives being written into the saved record and read back, beside other stories' facts.
					FPWArcState There;
					There.Node = FName(TEXT("where"));
					There.Facts.Add(TEXT("ramp"), TEXT("cargo"));
					There.Facts.Add(TEXT("warningMode"), TEXT("private"));
					There.Completed = { FName(TEXT("M001")), FName(TEXT("M002")) };
					There.Evidence = { FName(TEXT("EV01")) };
					There.RemainingMs = 0;
					TMap<FName, FString> Facts;
					Facts.Add(FName(TEXT("XEN.IA.node")), TEXT("IA106"));
					Arc.Write(There, TEXT("MR_A01_"), Facts);
					FPWArcState Back;
					const bool bBack = Arc.Read(TEXT("MR_A01_"), Facts, Back);
					Check(bBack && Back.Node == There.Node && Back.Get(TEXT("ramp")) == TEXT("cargo") && Back.Get(TEXT("warningMode")) == TEXT("private") && Back.Completed == There.Completed && Back.Evidence == There.Evidence
						&& Facts.FindRef(FName(TEXT("XEN.IA.node"))) == TEXT("IA106") && Arc.Available(Back).Num() == 1,
						TEXT("a hero's place in the arc is saved and read back whole, and no other story's facts are touched"));
				}
			}
			{
				// The collectible Field Files (written by Codex: 48 on two factions, 19 on the two zones' people): read whole, levelled honestly, and leaking nothing.
				const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
				const TArray<FPWFieldRecord> NoRecords;
				const TArray<FPWFieldRecord>& Records = Files ? Files->GetRecords() : NoRecords;
				int32 Nation = 0, Warrant = 0, Mapped = 0, ZoneFiles = 0;
				for (const FPWFieldRecord& Each : Records)
				{
					// (Three of the zone's people are FIRST NATION too: they are the zone's files, not the faction's 24.)
					ZoneFiles += Each.MasteryZone.IsNone() ? 0 : 1;
					Nation += Each.MasteryZone.IsNone() && Each.Faction == TEXT("FIRST NATION") ? 1 : 0;
					Warrant += Each.MasteryZone.IsNone() && Each.Faction == TEXT("BLACK WARRANT") ? 1 : 0;
					Mapped += Each.Label != Each.Canonical ? 1 : 0;
				}
				const FPWFieldRecord* Pilot = Files ? Files->FindByCanonical(FName(TEXT("W09"))) : nullptr;
				Check(Files && Files->GetErrors().Num() == 0 && Records.Num() == 67 && Nation == 24 && Warrant == 24 && ZoneFiles == 19,
					FString::Printf(TEXT("the Field Files read whole: %d records, %d FIRST NATION and %d BLACK WARRANT as before, and %d on the two zones' people"), Records.Num(), Nation, Warrant, ZoneFiles));
				Check(Mapped == 1 && Pilot && Pilot->Label == FName(TEXT("FN-12")) && Pilot->Name == TEXT("Longstrike"), TEXT("only FN-12 keeps its progress under another id: Longstrike's existing W09"));
				const UPWMasterySubsystem* Rules = UPWMasterySubsystem::Get(this);
				const FPWMasteryZone* Reach = Rules ? Rules->Find(FName(TEXT("Canyon"))) : nullptr;
				const FPWMasteryZone* Xeno = Rules ? Rules->Find(FName(TEXT("Xenolith"))) : nullptr;
				Check(Reach && Xeno && Reach->Files.Num() == 10 && Xeno->Files.Num() == 10 && !Reach->FindFile(FName(TEXT("FN-01"))) && !Reach->FindFile(FName(TEXT("BW-24"))),
					TEXT("neither zone's mastery asks for more than before: ten files each, and none of the faction records among them"));
				if (Files && Reach && Xeno)
				{
					// Every file a zone asks for has its written record, once: Longstrike's is the FIRST NATION one he already had.
					int32 Written = 0, Twice = 0, Misnamed = 0, Unsafe = 0;
					for (const FPWMasteryZone* Asked : { Reach, Xeno })
					{
						for (const FPWMasteryFile& File : Asked->Files)
						{
							const FPWFieldRecord* Record = Files->FindByCanonical(File.Id);
							Written += Record ? 1 : 0;
							Misnamed += Record && Record->Name != File.Name ? 1 : 0;
							int32 Copies = 0;
							for (const FPWFieldRecord& Each : Records) { Copies += Each.Canonical == File.Id || Each.Name == File.Name ? 1 : 0; }
							Twice += Copies > 1 ? 1 : 0;
							// A list may call an unmet person by their alias only: it must not be their name.
							Unsafe += Record && !Record->MasteryZone.IsNone() && (Record->Alias.IsEmpty() || Record->Alias.Contains(Record->Name) || Record->MasteryZone != Asked->Zone) ? 1 : 0;
						}
					}
					Check(Written == 20 && Twice == 0 && Misnamed == 0 && Unsafe == 0 && Pilot && Pilot->MasteryZone.IsNone(),
						FString::Printf(TEXT("all twenty files the two zones ask for have their written record, each once, Longstrike's being his existing one (%d written, %d twice, %d misnamed, %d without a safe alias)"), Written, Twice, Misnamed, Unsafe));
					const FPWFieldRecord* Drill = Files->FindByCanonical(FName(TEXT("MOLT.SurveyorBelow")));
					const FString Line = Drill ? UPWFieldFileSubsystem::Compose(*Drill, 5).Signed : FString();
					Check(Drill && Line.Contains(TEXT("Dr. Juno Pell")) && !Line.Contains(TEXT("The Surveyor Below")) && UPWFieldFileSubsystem::Key(Drill->Canonical, 1) == FName(TEXT("FF.MOLT.SurveyorBelow.1")),
						TEXT("a creature's file is signed by whoever watched it, and an id with a dot in it is kept whole"));
					// The Intelligence row by the rules alone, in both zones: nine is no seal, a file read twice or a faction's file adds nothing, ten seals it.
					for (const FPWMasteryZone* Asked : { Reach, Xeno })
					{
						const FPWMasteryZone Rules10 = UPWMasterySubsystem::MakeFixture(*Asked);
						FPWMasteryState Fresh;
						TArray<FString> Says;
						for (int32 i = 0; i < 9; ++i) { UPWMasterySubsystem::Reduce(Rules10, Fresh, EPWMasteryEvent::FileViewed, Rules10.Files[i].Id, Says); }
						const FPWMasteryView Nine = UPWMasterySubsystem::View(Rules10, Fresh);
						const bool bAgain = UPWMasterySubsystem::Reduce(Rules10, Fresh, EPWMasteryEvent::FileViewed, Rules10.Files[0].Id, Says);
						const bool bOther = UPWMasterySubsystem::Reduce(Rules10, Fresh, EPWMasteryEvent::FileViewed, FName(TEXT("FN-01")), Says);
						const bool bTenth = UPWMasterySubsystem::Reduce(Rules10, Fresh, EPWMasteryEvent::FileViewed, Rules10.Files[9].Id, Says);
						const FPWMasteryView Ten = UPWMasterySubsystem::View(Rules10, Fresh);
						FString Why;
						Check(Nine.Have[EPWSeal::Intelligence] == 9 && !Nine.bSeal[EPWSeal::Intelligence] && !bAgain && !bOther && bTenth && Ten.bSeal[EPWSeal::Intelligence]
							&& Ten.Have[EPWSeal::Explorer] == 0 && Ten.Have[EPWSeal::Historian] == 0 && Ten.Have[EPWSeal::Protector] == 0 && !UPWMasterySubsystem::CanStartSignature(&Rules10, Fresh, Why),
							FString::Printf(TEXT("%s: Intelligence is nine of ten without its seal and ten of ten with it; a second reading or a faction's file adds nothing, and the signature still wants all four seals"), *Asked->Zone.ToString()));
						// A lead is only ever to somebody whose story the hero has reached.
						FPWMasteryState Early;
						for (const FPWMasteryFile& File : Rules10.Files)
						{
							if (File.DeskAfterArc == Rules10.Arcs[0]) { Early.Receipts.Add(UPWMasterySubsystem::Key(Rules10.Zone, TEXT("File"), File.Id)); }
						}
						const FString Lead = UPWMasterySubsystem::View(Rules10, Early).Next;
						bool bTells = false;
						for (const FPWMasteryFile& File : Rules10.Files) { bTells |= Lead == File.Hint + TEXT("."); }
						Check(!Lead.IsEmpty() && !bTells, FString::Printf(TEXT("%s: with the first story's people read and that story unfinished, the journal gives no lead to a later story's people (%s)"), *Asked->Zone.ToString(), *Lead));
					}
				}
				if (Pilot)
				{
					TSet<FName> Ledger;
					Check(UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot) == 0, TEXT("a hero who has not met someone holds nothing of their file"));
					// A hero who read Longstrike's file before the files had levels: identified, and counted once.
					Ledger.Add(FName(TEXT("ZM.Canyon.File.W09")));
					const bool bOld = UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot) == 1;
					const bool bFirst = UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 1), bAgain = UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 1);
					Check(bOld && bFirst && !bAgain && UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot) == 1 && Ledger.Num() == 2, TEXT("an older save's Longstrike file is already identified, and reading it again grants nothing twice"));
					// Evidence found out of order is kept, and shows only when the levels before it are held.
					UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 3);
					const int32 Early = UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot);
					UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 2);
					const int32 Caught = UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot);
					UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 4);
					Check(Early == 1 && Caught == 3 && UPWFieldFileSubsystem::LevelOf(Ledger, *Pilot) == 5 && !UPWFieldFileSubsystem::Grant(Ledger, *Pilot, 5),
						FString::Printf(TEXT("evidence found early waits its turn (level %d, then %d), and the four records together complete the file"), Early, Caught));
				}
				// Nothing above a hero's level is on the card, for any of them.
				int32 Leaks = 0, Whole = 0;
				for (const FPWFieldRecord& Each : Records)
				{
					for (int32 Level = 1; Level <= 5; ++Level)
					{
						const FPWFieldView View = UPWFieldFileSubsystem::Compose(Each, Level);
						const FString All = FString::Join(View.Rows, TEXT("|")) + TEXT("|") + View.Body + TEXT("|") + View.Intel + TEXT("|") + View.Sealed + TEXT("|") + View.Signed;
						for (int32 Above = Level; Above < 5; ++Above) { Leaks += All.Contains(Each.Tiers[Above].Copy) ? 1 : 0; }
						for (const FPWFieldRow& Row : Each.Rows) { Leaks += Row.MinLevel > Level && Row.Value != TEXT("Withheld") && Row.Value != TEXT("Classified") && All.Contains(Row.Label + TEXT(":  ") + Row.Value) ? 1 : 0; }
						// (The fight advice of the second level is held back everywhere until its fight exists.)
						Leaks += !View.Intel.IsEmpty() ? 1 : 0;
						Whole += Level == 5 && All.Contains(Each.Tiers[2].Copy) && All.Contains(Each.Tiers[3].Copy) && All.Contains(Each.Tiers[4].Copy) && !All.Contains(Each.Tiers[0].Copy) ? 1 : 0;
					}
				}
				Check(Records.Num() == 67 && Leaks == 0 && Whole == 67, FString::Printf(TEXT("at every level a card shows only what that level allows (%d leaks over 335 cards; %d complete files read whole)"), Leaks, Whole));
				FPWFieldRecord Lost;
				Lost.Label = FName(TEXT("ZZ-00"));
				Lost.Portrait = TEXT("Nowhere/none.jpg");
				UPWFieldFileSubsystem* Loader = UPWFieldFileSubsystem::Get(this);
				Check(Loader && !Loader->GetPortrait(Lost, false) && !Loader->GetPortrait(Lost, true), TEXT("a file whose portrait is not on this PC is text only, without a fault"));
				int32 Faces = 0;
				for (const FPWFieldRecord& Each : Records) { Faces += FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("PW/UI/FieldFiles") / Each.Portrait) ? 1 : 0; }
				Note(FString::Printf(TEXT("FIELD FILES %d of %d portraits are on this PC"), Faces, Records.Num()));
			}
			Check(APWArchive::GetNumNodes() >= 16 && APWArchive::GetNumLines() >= 40, FString::Printf(TEXT("the Infinite Archive's script is in: %d nodes, %d spoken lines"), APWArchive::GetNumNodes(), APWArchive::GetNumLines()));
			// The First Nation's canyon: its own platform, and every camp in it theirs.
			const FPWZoneDef* Canyon = UPWZoneSubsystem::Find(FName(TEXT("Canyon")));
			int32 NationCamps = 0;
			for (int32 i = 0; Canyon && i < Canyon->GangTags.Num(); ++i) { NationCamps += Canyon->GangTags[i] == FName(TEXT("FirstNation")) ? 1 : 0; }
			Check(Canyon && Canyon->RequiredPacks.Num() == 1 && Mode->FindZoneAnchor(FName(TEXT("PlatformCanyon"))) && Canyon->AutoGangs >= 4 && NationCamps == Canyon->AutoGangs,
				FString::Printf(TEXT("Mercy's Reach is on the line from its own platform, and its %d camps are the First Nation's"), NationCamps));
			Check(Canyon && Canyon->InkTweaks.Contains(TEXT("NormalEdge=")), TEXT("Mercy's Reach has its own numbers for the comic look"));
			// Neo Meridian is the Ghost Legion's: every corner theirs, and the one a hunt there is after is their commander.
			const FPWZoneDef* Neon = UPWZoneSubsystem::Find(FName(TEXT("LumenRow")));
			int32 GhostCorners = 0;
			for (int32 i = 0; Neon && i < Neon->GangTags.Num(); ++i) { GhostCorners += Neon->GangTags[i] == FName(TEXT("GhostLegion")) ? 1 : 0; }
			Check(Neon && GhostCorners == Neon->AutoGangs, FString::Printf(TEXT("Neo Meridian's %d corners are the Ghost Legion's"), GhostCorners));
			if (APWPlayerCharacter* H = Hero())
			{
				const UPWAssetSettings* Looks = UPWAssetSettings::Get();
				const FTransform Up(H->GetActorLocation() + FVector(0.f, 0.f, 3000.f));
				bool bPack = false;
				for (const FPWVillainLook& Look : Looks->VillainLooks) { bPack |= Look.Kind == FName(TEXT("GhostLegionBoss")) && Look.Visual.Mesh.LoadSynchronous() != nullptr; }
				const EPWEnemyRank Ranks[] = { EPWEnemyRank::MeleeMinion, EPWEnemyRank::RangedMinion, EPWEnemyRank::Lieutenant, EPWEnemyRank::Boss };
				int32 Right = 0, Own = 0;
				for (const EPWEnemyRank R : Ranks)
				{
					APWEnemyCharacter* G = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), Up, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
					if (!G) { continue; }
					G->SetupEnemy(R, 20, nullptr, R == EPWEnemyRank::Boss ? FText::FromString(TEXT("Commander Voss Calder")) : FText::GetEmpty(), EPWFaction::GhostLegion);
					G->FinishSpawning(Up);
					Right += (G->GetFaction() == EPWFaction::GhostLegion && G->GetMaxHealth() > 0.f && (R == EPWEnemyRank::Boss ? G->GetCharacterName().ToString() == TEXT("Commander Voss Calder") : G->GetCharacterName().ToString().StartsWith(TEXT("Ghost Legion")))) ? 1 : 0;
					Own += (Looks->VillainLooks.IsValidIndex(G->GetVillainLook()) && Looks->VillainLooks[G->GetVillainLook()].Kind.ToString().StartsWith(TEXT("GhostLegion"))) ? 1 : 0;
					G->Destroy();
				}
				Check(Right == 4 && (!bPack || Own == 4), FString::Printf(TEXT("the Ghost Legion fields a striker, a shooter, an officer and a named commander (%d of 4 right, %d in their own bodies%s)"), Right, Own, bPack ? TEXT("") : TEXT("; the character packs are not installed")));
			}
			{
				// A camp's leader is of the First Nation too, with the axe's blow, and they bring no artillery.
				const FTransform At(FRotator::ZeroRotator, Hero()->GetActorLocation() + FVector(0.f, 0.f, 3000.f));
				if (APWEnemyCharacter* Leader = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
				{
					Leader->SetupEnemy(EPWEnemyRank::Lieutenant, 20, nullptr, FText::GetEmpty(), EPWFaction::FirstNation);
					Leader->FinishSpawning(At);
					// (The hexer is the one leader who stands off; any other closes in.)
					const UPWAssetSettings* LeaderLooks = UPWAssetSettings::Get();
					const bool bHexer = LeaderLooks->VillainLooks.IsValidIndex(Leader->GetVillainLook()) && LeaderLooks->VillainLooks[Leader->GetVillainLook()].bCaster;
					Check(bHexer == (Leader->GetAttackRange() > 1000.f), FString::Printf(TEXT("a First Nation leader's reach suits it: %s, %.0f"), bHexer ? TEXT("a hexer") : TEXT("a fighter"), Leader->GetAttackRange()));
					for (int32 i = 0; i < LeaderLooks->VillainLooks.Num(); ++i)
					{
						const FPWVillainLook& Look = LeaderLooks->VillainLooks[i];
						if (!Look.bCaster || !Look.Visual.Mesh.LoadSynchronous()) { continue; }
						APWEnemyCharacter::VillainLookOverride = i;
						if (APWEnemyCharacter* Hexer = GetWorld()->SpawnActorDeferred<APWEnemyCharacter>(APWEnemyCharacter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
						{
							Hexer->SetupEnemy(EPWEnemyRank::Lieutenant, 20, nullptr, FText::GetEmpty(), EPWFaction::FirstNation);
							Hexer->FinishSpawning(At);
							Check(Hexer->GetVillainLook() == i && Hexer->GetAttackRange() > 1000.f && Look.Weight < 1.f, FString::Printf(TEXT("%s is a rare leader who hexes from range (reach %.0f, weight %.2f)"), *Hexer->GetCharacterName().ToString(), Hexer->GetAttackRange(), Look.Weight));
							Hexer->Destroy();
						}
						APWEnemyCharacter::VillainLookOverride = -2;
					}
					Check(Leader->GetFaction() == EPWFaction::FirstNation && Leader->GetMaxHealth() > 0.f && !Leader->GetCharacterName().ToString().Contains(TEXT("Scrap")),
						FString::Printf(TEXT("a First Nation camp is led by one of its own (%s, health %.0f)"), *Leader->GetCharacterName().ToString(), Leader->GetMaxHealth()));
					Leader->Destroy();
				}
			}
			// With the Ice Lands pack installed: a side trip to a zone that is a pack's own level, and back.
			const FPWZoneDef* Cove = UPWZoneSubsystem::Find(FName(TEXT("Rimewatch")));
			const bool bCove = Cove && Cove->RequiredPacks.Num() > 0 && UPWZoneSubsystem::HasPack(Cove->RequiredPacks[0]) && Mode->FindStop(FName(TEXT("PlatformNorth")));
			if (!bCove) { Note(TEXT("the Ice Lands pack is not installed: no side trip to Frostfall")); }
			// As if the Stationmaster had named the cove: its contact is the one marked on arriving.
			if (bCove) { if (UPWZoneSubsystem* Lead = UPWZoneSubsystem::Get(GetWorld())) { Lead->LeadZone = FName(TEXT("Rimewatch")); Lead->bLeadBreach = false; } }
			GoToStop(bCove ? FName(TEXT("PlatformNorth")) : Platform);
		});
		Add(TEXT("Zone probe: boarding at the junction"), 1.5f, [this, Board, Platform]()
		{
			const bool bCove = GM() && GM()->FindStop(FName(TEXT("PlatformNorth"))) && GM()->FindStopInRange(Hero()) == GM()->FindStop(FName(TEXT("PlatformNorth")));
			Board(bCove ? FName(TEXT("PlatformNorth")) : Platform, bCove ? 6 : 4);
		});
		return;
	}
	if (Stage == 6)
	{
		// (The cove's walking ground takes a few seconds; its gangs step out after that.)
		Add(TEXT("Zone probe: the cove settles"), 3.f, [this]() {});
		Add(TEXT("Zone probe: the cove settles still"), 12.f, [this]() {});
		Add(TEXT("Zone probe: at the cove"), 3.f, [this, Stats, GoToStop]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			APWGameMode* Mode = GM();
			if (!Z || !Mode || !Hero()) { Check(false, TEXT("arrived")); return; }
			Check(Mode->GetZoneId() == FName(TEXT("Rimewatch")) && Z->Zone == FName(TEXT("Rimewatch")) && !Mode->IsArriving(), TEXT("the north platform's line ends at Rimewatch Cove, a pack's own level"));
			Check(Hero()->GetCharacterMovement()->IsMovingOnGround() && Stats() == Z->ProbeNote, FString::Printf(TEXT("the hero stands on its ground, unchanged (%s)"), *Stats()));
			Check(Mode->IsZoneSettled() && Mode->CountZoneVillains() >= 9 && Mode->GetZoneContact(), FString::Printf(TEXT("its gangs and its contact are out (%d villains)"), Mode->CountZoneVillains()));
			Shot(TEXT("Z_6_cove"));
			Check(Mode->GetMissionState() != EPWMissionState::NotStarted || (Mode->GetObjectiveActor() == Mode->GetZoneContact() && Mode->GetMissionObjectiveText().Contains(TEXT("Warden Sigrun Hale"))), FString::Printf(TEXT("sent there by the Stationmaster, the hero is pointed at the cove's contact (%s)"), *Mode->GetMissionObjectiveText()));
			Z->LeadZone = NAME_None;
			// The way back to the junction is a gate of the junction's stone when that kit is installed, and a plain post when not.
			int32 Gates = 0;
			for (const TWeakObjectPtr<APWTransitStop>& Stop : Mode->GetTransitStops()) { Gates += Stop.IsValid() && Stop->IsGate() ? 1 : 0; }
			Check((Gates == 1) == UPWZoneSubsystem::HasPack(TEXT("/Game/Sun_Temple_Kit")), FString::Printf(TEXT("the stop for the junction is a ring and a dais of light exactly when the sun temple kit is installed (%d)"), Gates));
			if (const APWTransitStop* Gate = Mode->FindStop(FName(TEXT("Arrive"))))
			{
				const FPWZoneAnchor* Arrive = Mode->FindZoneAnchor(FName(TEXT("Arrive")));
				if (Gate->IsGate() && Arrive) { Check(FVector::Dist2D(Gate->GetActorLocation(), Arrive->Location) < 50.f, TEXT("and its dais is the arrival spot itself: a hero arrives standing in the light")); }
				if (Gate->IsGate())
				{
					// The dais is solid: it has to be under the hero who arrived there, not round them.
					const float FeetZ = Hero()->GetActorLocation().Z - Hero()->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
					const float Over = FeetZ - (Gate->GetActorLocation().Z + APWTransitStop::CentredDaisTop);
					Check(FVector::Dist2D(Hero()->GetActorLocation(), Gate->GetActorLocation()) > Gate->GetDaisRadius() + 40.f || (Over > -3.f && Over < 30.f),
						FString::Printf(TEXT("the hero stands on top of the dais, not shut inside it (feet %.0f cm over its top)"), Over));
					// Walked off it, as a player would: straight away from the ring.
					GateWalkFrom = Hero()->GetActorLocation();
					GateWalk = Gate->GetActorRotation().RotateVector(FVector(0.f, -1.f, 0.f));
					static FTimerHandle WalkTimer;
					GetWorld()->GetTimerManager().SetTimer(WalkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { if (APWPlayerCharacter* Now = Hero()) { if (!GateWalk.IsZero()) { Now->AddMovementInput(GateWalk, 1.f); } } }), 0.004f, true);
				}
			}
		});
		Add(TEXT("Zone probe: off the dais on foot"), 2.5f, [this]()
		{
			if (GateWalk.IsZero() || !Hero()) { return; }
			const float Walked = FVector::Dist2D(Hero()->GetActorLocation(), GateWalkFrom);
			GateWalk = FVector::ZeroVector;
			Check(Walked > 300.f, FString::Printf(TEXT("and walks off the dais freely (%.1f m in two and a half seconds)"), Walked / 100.f));
		});
		Add(TEXT("Zone probe: to the cove's gate"), 0.5f, [this]()
		{
			const APWTransitStop* Stop = GM() ? GM()->FindStop(FName(TEXT("Arrive"))) : nullptr;
			if (Stop && Hero())
			{
				// From a few steps short of the dais, looking across it at the ring.
				const FVector Across = Stop->GetActorRotation().RotateVector(FVector(0.f, 1.f, 0.f));
				Note(FString::Printf(TEXT("ZONES gate: %s, %d mists, %.0f m from the arrival spot"), Stop->IsGrandGate() ? TEXT("full size") : TEXT("a smaller ring"), Stop->GetMistCount(),
					GM()->FindZoneAnchor(FName(TEXT("Arrive"))) ? FVector::Dist2D(Stop->GetActorLocation(), GM()->FindZoneAnchor(FName(TEXT("Arrive")))->Location) / 100.f : -1.f));
				// Seen as a hero sees it on arriving: from the arrival spot, looking over at it.
				const FPWZoneAnchor* Arrive = GM()->FindZoneAnchor(FName(TEXT("Arrive")));
				// As a hero arrives: on the dais, seen with the ring beyond.
				const FVector From = Stop->GetActorLocation() - Across * 60.f + FVector(0.f, 0.f, 40.f);
				TeleportHero(From);
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->SetControlRotation(FRotator(10.f, Across.Rotation().Yaw + 20.f, 0.f)); }
				if (Stop->IsGate() && UPWZoneSubsystem::HasPack(TEXT("/Game/Sun_Temple_Kit"))) { Check(Stop->GetMistCount() >= 7, TEXT("the gate has its mist about it")); }
			}
		});
		Add(TEXT("Zone probe: the cove's gate, seen"), 2.f, [this, GoToStop]()
		{
			Shot(TEXT("Z_6_cove_gate"));
		});
		// (A picture is taken on the next frame: going to the stop is a step of its own.)
		Add(TEXT("Zone probe: to the cove's stop"), 0.5f, [this, GoToStop]() { GoToStop(FName(TEXT("Arrive"))); });
		Add(TEXT("Zone probe: boarding at the cove"), 1.5f, [this, Board]() { Board(FName(TEXT("Arrive")), 7); });
		return;
	}
	if (Stage == 7)
	{
		Add(TEXT("Zone probe: back at the junction"), 3.f, [this, Stats, Junction, GoToStop, Platform]()
		{
			UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
			APWGameMode* Mode = GM();
			if (!Z || !Mode || !Hero()) { Check(false, TEXT("arrived")); return; }
			Check(Mode->GetZoneId() == Junction && Z->Anchor == FName(TEXT("PlatformNorth")) && Stats() == Z->ProbeNote, TEXT("the line back from the cove ends at the junction's north platform, the hero unchanged"));
			GoToStop(Platform);
		});
		Add(TEXT("Zone probe: boarding for the city"), 1.5f, [this, Board, Platform]() { Board(Platform, 4); });
		return;
	}
	Add(TEXT("Zone probe: back in the city"), 3.f, [this, Stats]()
	{
		UPWZoneSubsystem* Z = UPWZoneSubsystem::Get(GetWorld());
		APWGameMode* Mode = GM();
		if (!Z || !Mode || !Hero()) { Check(false, TEXT("arrived")); return; }
		const FPWZoneAnchor* Station = Mode->FindZoneAnchor(UPWZoneSubsystem::CityStation);
		const float Off = Station ? FVector::Dist2D(Hero()->GetActorLocation(), Station->Location) : -1.f;
		Check(Mode->IsCityZone() && Z->Zone == UPWZoneSubsystem::CityId && Off >= 0.f && Off < 200.f, FString::Printf(TEXT("the line back ends at the city's stop (%.0f cm off)"), Off));
		Check(Hero()->GetCharacterMovement()->IsMovingOnGround() && Stats() == Z->ProbeNote, FString::Printf(TEXT("the hero is on the ground and unchanged (%s)"), *Stats()));
		Check(Z->LastStation == FName(TEXT("Platform")), TEXT("the stop last used is the junction's"));
		// The door a hero goes in by is remembered until they come out.
		Z->RememberDoor(FName(TEXT("a test door")), FVector(10.f, 20.f, 30.f));
		UPWSaveGame* Kept = HeroState() ? HeroState()->MakeSnapshot() : nullptr;
		Check(Kept && Kept->DoorZone == UPWZoneSubsystem::CityId && Kept->DoorSpot.Equals(FVector(10.f, 20.f, 30.f)) && Kept->DoorMission == FName(TEXT("a test door")), TEXT("a hero behind a door is saved with the zone and the spot of that door"));
		Z->ForgetDoor();
		Kept = HeroState() ? HeroState()->MakeSnapshot() : nullptr;
		Check(Kept && Kept->DoorZone.IsNone() && Kept->DoorSpot.IsZero(), TEXT("and without it once they are out"));
		Shot(TEXT("Z_4_back_in_the_city"));
		Z->ProbeStage = 5;
	});
	Add(TEXT("Done"), 1.5f, [this]() {});
}
