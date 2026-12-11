#include "Game/PWGameMode.h"
#include "ParagonWorld.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWContactNPC.h"
#include "Game/PWPlayerState.h"
#include "UI/PWHUD.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"

APWGameMode::APWGameMode()
{
	DefaultPawnClass = APWPlayerCharacter::StaticClass();
	PlayerStateClass = APWPlayerState::StaticClass();
	HUDClass = APWHUD::StaticClass();
}

void APWGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Marketplace demo maps often ship with an auto-playing fly-through cinematic that steals
	// the camera from the hero. Stop them now and again shortly after (level blueprints may
	// start them a moment after BeginPlay).
	// The demo city's post-process turns fast camera moves into a smear; keep combat readable.
	if (IConsoleVariable* MotionBlur = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
	{
		MotionBlur->Set(0, ECVF_SetByGameSetting);
	}

	StopLevelCinematics();
	for (const float Delay : { 0.2f, 1.f, 3.f })
	{
		FTimerHandle CineHandle;
		GetWorldTimerManager().SetTimer(CineHandle, this, &APWGameMode::StopLevelCinematics, Delay, false);
	}

	// No contact placed in the level: hand the mission out automatically so the loop is testable.
	bool bHasContact = false;
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		bHasContact = true;
		break;
	}

	if (!bHasContact && FindMissionTargetGroup())
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]() { AcceptMission(nullptr); }), 2.f, false);
	}
	else if (bHasContact)
	{
		ShowMessage(TEXT("Find your contact and press E to talk."), FLinearColor(0.6f, 0.9f, 1.f), 6.f);
	}
}

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------

void APWGameMode::ShowMessage(const FString& Text, const FLinearColor& Color, float Duration)
{
	FPWHudMessage& Msg = Messages.AddDefaulted_GetRef();
	Msg.Text = Text;
	Msg.Color = Color;
	Msg.ExpireTime = GetWorld()->GetTimeSeconds() + Duration;

	const double Now = GetWorld()->GetTimeSeconds();
	Messages.RemoveAll([Now](const FPWHudMessage& M) { return M.ExpireTime < Now; });
	while (Messages.Num() > 5)
	{
		Messages.RemoveAt(0);
	}

	UE_LOG(LogParagonWorld, Log, TEXT("%s"), *Text);
}

// ---------------------------------------------------------------------------
// Combat events
// ---------------------------------------------------------------------------

void APWGameMode::OnEnemyKilled(APWEnemyCharacter* Enemy, AActor* Killer)
{
	if (!Enemy)
	{
		return;
	}

	// Single player: every villain defeat counts for the hero.
	if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
	{
		PS->AddXP(Enemy->GetXPReward());
	}

	const APWEnemySpawnGroup* Group = Enemy->GetSpawnGroup();
	if (MissionState == EPWMissionState::Active && Enemy->GetRank() == EPWEnemyRank::Boss && Group && Group->IsMissionTarget())
	{
		if (MissionContact.IsValid())
		{
			MissionState = EPWMissionState::ReturnToContact;
			ShowMessage(FString::Printf(TEXT("%s defeated! Return to %s."), *Enemy->GetCharacterName().ToString(), *MissionContact->GetContactName().ToString()), FLinearColor(1.f, 0.85f, 0.2f), 6.f);
		}
		else
		{
			CompleteMission(nullptr);
		}
	}
}

void APWGameMode::OnPlayerDied(APWPlayerCharacter* Player)
{
	ShowMessage(TEXT("You have been defeated. Respawning..."), FLinearColor(1.f, 0.3f, 0.3f), RespawnDelay);

	AController* Controller = Player ? Player->GetController() : nullptr;
	if (!Controller)
	{
		return;
	}

	FTimerHandle Handle;
	TWeakObjectPtr<AController> WeakController(Controller);
	GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakController]()
	{
		if (AController* C = WeakController.Get())
		{
			RespawnPlayer(C);
		}
	}), RespawnDelay, false);
}

void APWGameMode::RespawnPlayer(AController* Controller)
{
	if (APawn* OldPawn = Controller->GetPawn())
	{
		Controller->UnPossess();
		OldPawn->Destroy();
	}
	RestartPlayer(Controller);
}

// ---------------------------------------------------------------------------
// Mission
// ---------------------------------------------------------------------------

APWContactNPC* APWGameMode::FindContactInRange(const AActor* Player) const
{
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		if (It->IsInRange(Player))
		{
			return *It;
		}
	}
	return nullptr;
}

APWEnemySpawnGroup* APWGameMode::FindMissionTargetGroup() const
{
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (It->IsMissionTarget())
		{
			return *It;
		}
	}
	return nullptr;
}

void APWGameMode::TryInteract(APWPlayerCharacter* Player)
{
	APWContactNPC* Contact = FindContactInRange(Player);
	if (!Contact)
	{
		return;
	}

	const FString Name = Contact->GetContactName().ToString();
	const APWEnemySpawnGroup* TargetGroup = FindMissionTargetGroup();
	FFormatNamedArguments LineArgs;
	LineArgs.Add(TEXT("Boss"), (TargetGroup && !TargetGroup->GetBossName().IsEmpty()) ? TargetGroup->GetBossName() : FText::FromString(TEXT("Kragmaw the Crusher")));
	LineArgs.Add(TEXT("Location"), (TargetGroup && !TargetGroup->GetLocationName().IsEmpty()) ? TargetGroup->GetLocationName() : FText::FromString(TEXT("the warehouse")));
	auto Say = [this, &Name, &LineArgs](const FText& Line)
	{
		ShowMessage(FString::Printf(TEXT("%s: \"%s\""), *Name, *FText::Format(Line, LineArgs).ToString()), FLinearColor(0.6f, 1.f, 0.7f), 7.f);
	};

	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
		Say(Contact->MissionBriefing);
		AcceptMission(Contact);
		break;
	case EPWMissionState::Active:
		Say(Contact->MissionReminder);
		break;
	case EPWMissionState::ReturnToContact:
		Say(Contact->MissionDebrief);
		CompleteMission(Contact);
		break;
	case EPWMissionState::Complete:
		Say(Contact->IdleLine);
		break;
	}
}

void APWGameMode::AcceptMission(APWContactNPC* Contact)
{
	if (MissionState != EPWMissionState::NotStarted)
	{
		return;
	}

	MissionContact = Contact;
	MissionState = EPWMissionState::Active;

	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (It->SpawnsOnMissionStart() && !It->HasSpawned())
		{
			It->SpawnGroup();
		}
	}

	ShowMessage(FString::Printf(TEXT("Mission accepted: %s"), *GetMissionObjectiveText()), FLinearColor(1.f, 0.85f, 0.2f), 6.f);

	if (!FindMissionTargetGroup())
	{
		UE_LOG(LogParagonWorld, Warning, TEXT("Mission started but no PWEnemySpawnGroup has 'Is Mission Target' ticked."));
	}
}

void APWGameMode::CompleteMission(APWContactNPC* Contact)
{
	MissionState = EPWMissionState::Complete;
	ShowMessage(FString::Printf(TEXT("Mission complete! +%d XP"), MissionXPReward), FLinearColor(0.5f, 1.f, 0.5f), 6.f);

	if (APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0)))
	{
		PS->AddXP(MissionXPReward);
	}
}

FString APWGameMode::GetMissionObjectiveText() const
{
	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
		return TEXT("Talk to your contact");
	case EPWMissionState::Active:
	{
		const APWEnemySpawnGroup* Group = FindMissionTargetGroup();
		const FString Where = Group ? Group->GetLocationName().ToString() : TEXT("the warehouse");
		return FString::Printf(TEXT("Defeat the boss in %s"), *Where);
	}
	case EPWMissionState::ReturnToContact:
		return MissionContact.IsValid()
			? FString::Printf(TEXT("Return to %s"), *MissionContact->GetContactName().ToString())
			: TEXT("Return to your contact");
	case EPWMissionState::Complete:
		return TEXT("Mission complete");
	}
	return FString();
}

AActor* APWGameMode::GetObjectiveActor() const
{
	switch (MissionState)
	{
	case EPWMissionState::NotStarted:
	{
		TActorIterator<APWContactNPC> It(GetWorld());
		return It ? *It : nullptr;
	}
	case EPWMissionState::Active:
		return FindMissionTargetGroup();
	case EPWMissionState::ReturnToContact:
		return MissionContact.Get();
	default:
		return nullptr;
	}
}

void APWGameMode::StopLevelCinematics()
{
	for (TActorIterator<ALevelSequenceActor> It(GetWorld()); It; ++It)
	{
		It->PlaybackSettings.bAutoPlay = false;
		if (ULevelSequencePlayer* Player = It->GetSequencePlayer())
		{
			if (Player->IsPlaying() || Player->IsPaused())
			{
				UE_LOG(LogParagonWorld, Log, TEXT("Stopping level cinematic %s"), *It->GetName());
				Player->Stop();
			}
		}
	}

	// Make sure every player is looking through their own hero.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && PC->GetPawn() && PC->GetViewTarget() != PC->GetPawn())
		{
			PC->SetViewTarget(PC->GetPawn());
		}
	}
}
