#include "Actors/PWStoryStage.h"
#include "Actors/PWCityLife.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Characters/PWPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PWAssetSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/PWGameMode.h"
#include "Game/PWMastery.h"
#include "Game/PWPlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "ParagonWorld.h"

namespace
{
	/** How near the hero must be for a scene to begin, and how far before its choices are put away. */
	const float StageReach = 520.f;
	const float StageLeave = 950.f;
}

APWStoryStage::APWStoryStage()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool APWStoryStage::Open(const FString& DataDir, const FString& InPrefix)
{
	Prefix = InPrefix;
	LoadErrors.Reset();
	if (!Arc.Load(DataDir, LoadErrors))
	{
		for (const FString& Error : LoadErrors) { UE_LOG(LogParagonWorld, Warning, TEXT("Story %s: %s"), *InPrefix, *Error); }
		return false;
	}
	if (!BuildSet())
	{
		LoadErrors.Add(TEXT("there is no room for the set"));
		UE_LOG(LogParagonWorld, Warning, TEXT("Story %s: no room was found for its set"), *InPrefix);
		return false;
	}
	for (const FName Anchor : Arc.Anchors)
	{
		// (Some places are only another place under a different name, decided by the story.)
		if (!Sites.Contains(Anchor) && ResolveAnchor(Anchor) == Anchor) { LoadErrors.Add(FString::Printf(TEXT("the set has no %s"), *Anchor.ToString())); }
	}
	State = FPWArcState();
	State.Node = Arc.Start;
	EnterNode(false);
	UE_LOG(LogParagonWorld, Display, TEXT("Story %s: %d nodes, %d lines, %d scenes; %d sites and %d pieces stand"), *Arc.Arc.ToString(), Arc.Nodes.Num(), Arc.Lines.Num(), Arc.Sequences.Num(), Sites.Num(), Pieces);
	return LoadErrors.Num() == 0;
}

void APWStoryStage::Restore(const APWPlayerState* PS)
{
	FPWArcState Saved;
	if (!PS || !Arc.IsLoaded() || !Arc.Read(Prefix, PS->GetStoryFacts(), Saved))
	{
		return;
	}
	State = Saved;
	bStarted = true;
	EnterNode(false);
	if (State.IsDone())
	{
		if (APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>()) { Mode->MasteryEvent(EPWMasteryEvent::RegionalArcCommitted, Arc.Arc); }
	}
}

void APWStoryStage::ResetForTest()
{
	EndScene();
	State = FPWArcState();
	State.Node = Arc.Start;
	bStarted = false;
	AsidesSaid.Reset();
	EnterNode(false);
}

void APWStoryStage::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	EndScene();
	Super::EndPlay(EndPlayReason);
}

void APWStoryStage::SetSite(FName Key, const FVector& Where)
{
	Sites.Add(Key, OnGround(Where));
}

FVector APWStoryStage::GetSitePlace(FName Key) const
{
	const FVector* Found = Sites.Find(ResolveAnchor(Key));
	return Found ? *Found : GetActorLocation();
}

FVector APWStoryStage::OnGround(const FVector& Where) const
{
	FHitResult Ground;
	FCollisionQueryParams Query(FName(TEXT("StoryGround")), false, this);
	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Ground, Where + FVector(0.f, 0.f, 3000.f), Where - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Query))
	{
		return Ground.ImpactPoint;
	}
	return Where;
}

APWPedestrian* APWStoryStage::AddPerson(const FString& CastKey, const FVector& Where, float Yaw, int32 Look)
{
	const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->CityLife.People;
	const FString* Name = Arc.Cast.Find(CastKey);
	if (Looks.IsEmpty() || !Name) { return nullptr; }
	const FPWCostume& Outfit = Looks[Look % Looks.Num()];
	if (!Outfit.Mesh.LoadSynchronous()) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APWPedestrian* Person = GetWorld()->SpawnActor<APWPedestrian>(APWPedestrian::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), OnGround(Where) + FVector(0.f, 0.f, 88.f)), Params);
	if (Person)
	{
		Person->Setup(Outfit, 1.f);
		Named.Add(*Name, Person);
		ByKey.Add(CastKey, Person);
	}
	return Person;
}

void APWStoryStage::MovePerson(const FString& CastKey, const FVector& Where, float Yaw)
{
	if (APWPedestrian* Person = ByKey.FindRef(CastKey).Get())
	{
		Person->SetActorLocationAndRotation(OnGround(Where) + FVector(0.f, 0.f, 88.f), FRotator(0.f, Yaw, 0.f));
	}
}

UStaticMeshComponent* APWStoryStage::AddPiece(const TCHAR* Path, const FVector& Where, const FRotator& Turn, const FVector& Scale, bool bSolid)
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
	if (!Mesh) { return nullptr; }
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetStaticMesh(Mesh);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetupAttachment(RootComponent);
	Piece->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
	Piece->SetCanEverAffectNavigation(false);
	Piece->RegisterComponent();
	Piece->SetWorldTransform(FTransform(Turn, Where, Scale));
	++Pieces;
	return Piece;
}

float APWStoryStage::LineLength(FName LineId) const
{
	const FPWArcLine* Found = Arc.Lines.Find(LineId);
	return Found ? FMath::Clamp(1.4f + Found->Text.Len() * 0.055f, 2.4f, 8.5f) : 0.f;
}

void APWStoryStage::EnterNode(bool bFresh)
{
	EndScene();
	Queue.Reset();
	Line = 0;
	LineTime = 0.f;
	bLinesBegun = false;
	bLinesDone = true;
	bSceneWanted = false;
	Idle = 0.f;
	if (const FPWArcNode* Node = Arc.FindNode(State.Node))
	{
		Queue = Arc.Heard(State, *Node);
		bLinesDone = Queue.Num() == 0;
		bSceneWanted = bFresh && !Node->Sequence.IsNone();
	}
	OnNode(State.Node, bFresh);
}

void APWStoryStage::Save()
{
	APWPlayerState* PS = Cast<APWPlayerState>(UGameplayStatics::GetPlayerState(this, 0));
	if (!PS)
	{
		return;
	}
	TMap<FName, FString> Facts = PS->GetStoryFacts();
	Arc.Write(State, Prefix, Facts);
	PS->SetStoryFacts(Facts);
	PS->SaveProgress();
	++Saves;
}

bool APWStoryStage::IsOffering(const AActor* Who) const
{
	return IsReady() && !bStarted && Who && FVector::DistSquared2D(Who->GetActorLocation(), GetSitePlace(Arc.FindNode(Arc.Start)->Anchor)) < FMath::Square(StageReach);
}

FString APWStoryStage::GetOfferPrompt() const
{
	// Whoever speaks first where the story begins is the one to talk to.
	const FPWArcNode* First = Arc.FindNode(Arc.Start);
	const FPWArcLine* Opening = First && First->Lines.Num() > 0 ? Arc.Lines.Find(First->Lines[0]) : nullptr;
	const FString* Who = Opening ? Arc.Cast.Find(Opening->Speaker) : nullptr;
	return Who ? FString::Printf(TEXT("[E] Talk to %s"), **Who) : FString(TEXT("[E] Begin"));
}

bool APWStoryStage::TryInteract(APWPlayerCharacter* Player)
{
	if (!IsReady() || !Player)
	{
		return false;
	}
	if (!bStarted)
	{
		if (!IsOffering(Player)) { return false; }
		// The story begins when the hero asks, never by walking past.
		bStarted = true;
		Save();
		return true;
	}
	if (bInScene || (bLinesBegun && !bLinesDone))
	{
		// Heard enough of this line; a second press in a scene ends the scene.
		if (Queue.IsValidIndex(Line + 1) && !bInScene) { ++Line; LineTime = 0.f; }
		else { SkipLines(); }
		return true;
	}
	return false;
}

void APWStoryStage::SkipLines()
{
	if (!bStarted) { return; }
	EndScene();
	bLinesBegun = true;
	bLinesDone = true;
	Line = Queue.Num();
}

void APWStoryStage::GetChoices(TArray<FString>& Out) const
{
	Out.Reset();
	if (!bStarted || !bLinesDone || !bAtGoal || bInScene || State.IsDone())
	{
		return;
	}
	for (const FPWArcEdge* Edge : Arc.Available(State)) { Out.Add(Edge->Label); }
}

bool APWStoryStage::Choose(int32 Index)
{
	TArray<FString> Shown;
	GetChoices(Shown);
	const TArray<const FPWArcEdge*> Ways = Arc.Available(State);
	return Shown.IsValidIndex(Index) && Ways.IsValidIndex(Index) && ChooseEdge(Ways[Index]->Id);
}

bool APWStoryStage::ChooseEdge(FName EdgeId)
{
	TArray<FString> Shown;
	GetChoices(Shown);
	const FPWArcNode* From = Arc.FindNode(State.Node);
	const FPWArcEdge* Edge = From ? From->Edges.FindByPredicate([EdgeId](const FPWArcEdge& Each) { return Each.Id == EdgeId; }) : nullptr;
	if (Shown.Num() == 0 || !Edge)
	{
		return false;
	}
	const FName Left = State.Node;
	const FName Mission = From->Mission;
	const FString Action = Edge->Action;
	if (!Arc.Advance(State, *Edge))
	{
		return false;
	}
	APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>();
	TArray<FString> Says;
	// What the scene established goes into the case file as the hero leaves it.
	for (const FPWArcEvidence& Item : Arc.Evidence)
	{
		if (Item.Node == Left && !State.Evidence.Contains(Item.Id))
		{
			State.Evidence.Add(Item.Id);
			Says.Add(FString::Printf(TEXT("Evidence filed  -  %s"), *Item.Title));
		}
	}
	if (State.Completed.Contains(Mission) && (State.IsDone() || Arc.FindNode(State.Node)->Mission != Mission))
	{
		if (const FPWArcMission* Done = Arc.FindMission(Mission)) { Says.Add(FString::Printf(TEXT("%s complete  -  %s"), *Done->Title, *Done->Reward)); }
	}
	if (Action == TEXT("defer"))
	{
		for (const FPWArcAmbient& Cue : Arc.Ambient) { if (Cue.Trigger == TEXT("on_defer")) { Aside(Cue.Line); } }
	}
	Save();
	if (Mode && Says.Num() > 0) { Mode->ShowMessage(FString::Join(Says, TEXT("      ")), FLinearColor(1.f, 0.72f, 0.35f), 7.f); }
	if (State.IsDone())
	{
		// The saved end of the arc is what the zone's Protector seal counts.
		if (Mode) { Mode->MasteryEvent(EPWMasteryEvent::RegionalArcCommitted, Arc.Arc); }
		UE_LOG(LogParagonWorld, Display, TEXT("Story %s: finished"), *Arc.Arc.ToString());
	}
	EnterNode(true);
	return true;
}

bool APWStoryStage::GetCaption(FString& OutWho, FString& OutText) const
{
	const FPWArcLine* Said = nullptr;
	if (bStarted && bLinesBegun && !bLinesDone && Queue.IsValidIndex(Line)) { Said = Arc.Lines.Find(Queue[Line]); }
	else if (!AsideLine.IsNone()) { Said = Arc.Lines.Find(AsideLine); }
	if (!Said)
	{
		return false;
	}
	const FString* Name = Arc.Cast.Find(Said->Speaker);
	// (The hero's own lines are theirs, whoever the hero is.)
	OutWho = Said->Speaker == TEXT("P") ? FString(TEXT("You")) : (Name ? *Name : Said->Speaker);
	OutText = Said->Text;
	return true;
}

float APWStoryStage::GetSecondsLeft() const
{
	return bStarted && Arc.IsTimed(State) ? FMath::Max(0, State.RemainingMs) / 1000.f : -1.f;
}

FString APWStoryStage::GetGoal() const
{
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	return bStarted && Node ? Node->Objective : FString();
}

FString APWStoryStage::GetMissionTitle() const
{
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	const FPWArcMission* Mission = Node ? Arc.FindMission(Node->Mission) : nullptr;
	return bStarted && Mission ? Mission->Title : FString();
}

bool APWStoryStage::GetGoalPlace(FVector& Out) const
{
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	if (!IsReady() || !Node || (bStarted && bAtGoal))
	{
		return false;
	}
	Out = GetSitePlace(Node->Anchor);
	return true;
}

bool APWStoryStage::HasReached(FName Mission) const
{
	const int32 Index = Arc.Missions.IndexOfByPredicate([Mission](const FPWArcMission& Each) { return Each.Id == Mission; });
	return Index == 0 || State.Completed.Contains(Mission) || (Index > 0 && bStarted && Index <= State.Completed.Num());
}

FVector APWStoryStage::GetNamedPlace(const FString& Name) const
{
	const TWeakObjectPtr<APWPedestrian>* Person = Named.Find(Name);
	return Person && Person->IsValid() ? (*Person)->GetActorLocation() : FVector::ZeroVector;
}

FString APWStoryStage::FindNamedNear(const AActor* Who, float Reach) const
{
	FString Best;
	float BestSq = FMath::Square(Reach);
	for (const TPair<FString, TWeakObjectPtr<APWPedestrian>>& Person : Named)
	{
		if (!Who || !Person.Value.IsValid() || Person.Value->IsHidden()) { continue; }
		const float Sq = FVector::DistSquared(Person.Value->GetActorLocation(), Who->GetActorLocation());
		if (Sq < BestSq) { BestSq = Sq; Best = Person.Key; }
	}
	return Best;
}

void APWStoryStage::GetCaseFile(TArray<FString>& OutMissions, TArray<FString>& OutEvidence) const
{
	for (const FName Id : State.Completed)
	{
		if (const FPWArcMission* Mission = Arc.FindMission(Id)) { OutMissions.Add(Mission->Title + TEXT("  -  ") + Mission->Journal); }
	}
	for (const FPWArcEvidence& Item : Arc.Evidence)
	{
		if (State.Evidence.Contains(Item.Id)) { OutEvidence.Add(Item.Title + TEXT("  -  ") + Item.Copy); }
	}
}

void APWStoryStage::Aside(FName LineId)
{
	if (AsidesSaid.Contains(LineId) || !Arc.Lines.Contains(LineId))
	{
		return;
	}
	AsidesSaid.Add(LineId);
	AsideLine = LineId;
	AsideTime = LineLength(LineId);
	++AsidesPlayed;
}

void APWStoryStage::TickCues(float DeltaSeconds, const AActor* Hero)
{
	if (!AsideLine.IsNone())
	{
		AsideTime -= DeltaSeconds;
		if (AsideTime <= 0.f) { AsideLine = NAME_None; }
		return;
	}
	if (bInScene || (bLinesBegun && !bLinesDone))
	{
		return;
	}
	for (const FPWArcAmbient& Cue : Arc.Ambient)
	{
		const FPWArcLine* Said = Arc.Lines.Find(Cue.Line);
		if (!Said || AsidesSaid.Contains(Cue.Line) || !FPWStoryArc::Matches(State, Said->When)) { continue; }
		if (FVector::DistSquared2D(Hero->GetActorLocation(), GetSitePlace(Cue.Anchor)) > FMath::Square(StageLeave)) { continue; }
		bool bDue = false;
		// The moments any arc has: standing about before it starts, and standing about at a choice.
		if (Cue.Trigger == TEXT("idle_before_offer")) { bDue = !bStarted && Idle > 10.f; }
		else { bDue = IsCueDue(Cue, Hero); }
		if (bDue)
		{
			Aside(Cue.Line);
			return;
		}
	}
}

void APWStoryStage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!IsReady() || !Hero)
	{
		return;
	}
	Idle += DeltaSeconds;
	bClockRunning = false;
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	if (!bStarted || !Node)
	{
		bAtGoal = false;
		TickCues(DeltaSeconds, Hero);
		return;
	}
	const FVector Place = GetSitePlace(Node->Anchor);
	const float Away = FVector::Dist2D(Hero->GetActorLocation(), Place);
	const bool bLevel = FMath::Abs(Hero->GetActorLocation().Z - Place.Z) < 600.f;
	// (Easier to stay than to arrive, so that a step back does not shut the choices.)
	bAtGoal = bLevel && Away < (bAtGoal ? StageLeave : StageReach);

	if (bAtGoal && !bLinesBegun)
	{
		bLinesBegun = true;
		Line = 0;
		LineTime = 0.f;
		if (bSceneWanted && !bLinesDone)
		{
			if (const FPWArcSequence* Sequence = Arc.Sequences.Find(Node->Sequence)) { BeginScene(*Sequence); }
		}
	}
	if (bLinesBegun && !bLinesDone)
	{
		LineTime += DeltaSeconds;
		if (Queue.IsValidIndex(Line) && LineTime >= LineLength(Queue[Line]))
		{
			++Line;
			LineTime = 0.f;
		}
		if (!Queue.IsValidIndex(Line))
		{
			bLinesDone = true;
			Idle = 0.f;
			EndScene();
		}
	}
	if (bInScene)
	{
		SceneTime += DeltaSeconds;
		const FPWArcSequence* Sequence = Arc.Sequences.Find(Scene);
		int32 Want = 0;
		// The writer's cuts fall at the same share of the scene however long its lines take to say.
		for (int32 i = 0; Sequence && i < Sequence->Cuts.Num(); ++i)
		{
			if (SceneTime / FMath::Max(1.f, SceneLength) >= Sequence->Cuts[i].At / FMath::Max(1.f, Sequence->Seconds)) { Want = i; }
		}
		if (Want != ShotNow) { AimCamera(Want); }
	}

	// The clock runs only while the hero has the controls: not through lines, scenes or menus.
	if (Arc.IsTimed(State) && bLinesDone && !bInScene && State.RemainingMs > 0)
	{
		bClockRunning = true;
		const int32 Before = State.RemainingMs;
		State.RemainingMs = FMath::Max(0, State.RemainingMs - FMath::RoundToInt(DeltaSeconds * 1000.f));
		static const int32 Marks[] = { 480, 240, 60, 15 };
		for (const int32 Mark : Marks)
		{
			if (Before > Mark * 1000 && State.RemainingMs <= Mark * 1000)
			{
				const FString Trigger = FString::Printf(TEXT("timer_%03d"), Mark);
				for (const FPWArcAmbient& Cue : Arc.Ambient)
				{
					const FPWArcLine* Said = Arc.Lines.Find(Cue.Line);
					if (Cue.Trigger == Trigger && Said && FPWStoryArc::Matches(State, Said->When)) { AsideLine = NAME_None; Aside(Cue.Line); break; }
				}
			}
		}
		if (State.RemainingMs == 0)
		{
			for (const FPWArcAmbient& Cue : Arc.Ambient) { if (Cue.Trigger == TEXT("timer_000")) { AsideLine = NAME_None; Aside(Cue.Line); } }
			Arc.Expire(State);
			Save();
			EnterNode(true);
			return;
		}
	}
	TickCues(DeltaSeconds, Hero);
}

void APWStoryStage::BeginScene(const FPWArcSequence& Sequence)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	if (!Camera) { Camera = GetWorld()->SpawnActor<ACameraActor>(); }
	if (!Camera)
	{
		return;
	}
	Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	bInScene = true;
	Scene = Sequence.Id;
	SceneTime = 0.f;
	SceneLength = 0.f;
	for (const FName Id : Queue) { SceneLength += LineLength(Id); }
	ShotNow = -1;
	AimCamera(0);
	PC->SetIgnoreMoveInput(true);
	PC->SetViewTargetWithBlend(Camera, 0.5f, VTBlend_EaseInOut, 2.f);
	++ScenesPlayed;
}

void APWStoryStage::EndScene()
{
	if (!bInScene)
	{
		return;
	}
	bInScene = false;
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->ResetIgnoreMoveInput();
		if (APawn* Hero = PC->GetPawn()) { PC->SetViewTargetWithBlend(Hero, 0.6f, VTBlend_EaseInOut, 2.f); }
	}
}

void APWStoryStage::AimCamera(int32 InCut)
{
	ShotNow = InCut;
	const FPWArcSequence* Sequence = Arc.Sequences.Find(Scene);
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Sequence || !Node || !Hero || !Camera)
	{
		return;
	}
	OnCut(Scene, ShotNow);
	// Whoever speaks at this place is what the camera is about; without them, the place itself.
	FVector Focus = GetSitePlace(Node->Anchor) + FVector(0.f, 0.f, 150.f);
	float Nearest = FMath::Square(900.f);
	for (const TPair<FString, TWeakObjectPtr<APWPedestrian>>& Person : Named)
	{
		if (!Person.Value.IsValid() || Person.Value->IsHidden()) { continue; }
		const float Sq = FVector::DistSquared(Person.Value->GetActorLocation(), GetSitePlace(Node->Anchor));
		if (Sq < Nearest) { Nearest = Sq; Focus = Person.Value->GetActorLocation() + FVector(0.f, 0.f, 60.f); }
	}
	const FVector Head = Hero->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FVector Along = (Focus - Head).GetSafeNormal2D();
	if (Along.IsNearlyZero()) { Along = FVector::ForwardVector; }
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Along);
	FVector Eye, Aim = Focus;
	if (!StageShot(Scene, ShotNow, Eye, Aim))
	{
		// Over the hero's shoulder; then the two of them from the side; then close on the one who is speaking.
		if (ShotNow % 3 == 0) { Eye = Head - Along * 240.f + Side * 95.f + FVector(0.f, 0.f, 45.f); }
		else if (ShotNow % 3 == 1) { Eye = (Head + Focus) * 0.5f + Side * 620.f + FVector(0.f, 0.f, 90.f); Aim = (Head + Focus) * 0.5f; }
		else { Eye = Focus - Along * 230.f - Side * 70.f + FVector(0.f, 0.f, 10.f); }
	}
	// Never from inside a wall: come in along the line of sight until there is a clear view.
	FHitResult Wall;
	FCollisionQueryParams Query(FName(TEXT("StoryCamera")), false, Hero);
	if (GetWorld()->LineTraceSingleByChannel(Wall, Aim, Eye, ECC_Camera, Query)) { Eye = Wall.ImpactPoint + (Aim - Eye).GetSafeNormal() * 40.f; }
	const float Lens = Sequence->Cuts.IsValidIndex(ShotNow) ? Sequence->Cuts[ShotNow].Lens : 0.f;
	Camera->SetActorLocationAndRotation(Eye, (Aim - Eye).Rotation());
	// (A lens in millimetres, on the film gate the writer's numbers assume.)
	Camera->GetCameraComponent()->SetFieldOfView(Lens > 1.f ? FMath::Clamp(2.f * FMath::RadiansToDegrees(FMath::Atan(18.f / Lens)), 18.f, 90.f) : 60.f);
}
