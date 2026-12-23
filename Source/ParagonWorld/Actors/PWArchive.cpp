#include "Actors/PWArchive.h"

#include "AI/PWEnemySpawnGroup.h"
#include "Actors/PWCityLife.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PWAssetSettings.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/PWGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Game/PWPlayerState.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "ParagonWorld.h"

namespace
{
	struct FLine { const TCHAR* Who; const TCHAR* Text; };
	/** To null: the game decides in code what the event does, and the story stays at this node. */
	struct FExit { const TCHAR* Event; const TCHAR* To; const TCHAR* Fact; const TCHAR* Value; };
	struct FNode { const TCHAR* Id; const TCHAR* Goal; TArray<FLine> Lines; TArray<FExit> Exits; };

	// Codex's script (The Infinite Archive, IA01 and the opening of IA02), node for node and line for line.
	const TArray<FNode>& Script()
	{
		static const TArray<FNode> All = {
			{ TEXT("IA101"), TEXT("Board the Survey lander with Evi"),
				{ { TEXT("Evi"), TEXT("The wheels have locks. The blankets have locks. Look underneath.") }, { TEXT("You"), TEXT("Where's the handle?") },
				  { TEXT("Evi"), TEXT("Exactly. Get in there and ask them to let you out.") }, { TEXT("Ossel"), TEXT("I've got people packed for this trip. Please find out before you tell them to unpack.") } },
				{ { TEXT("arrive"), TEXT("IA102"), nullptr, nullptr } } },
			{ TEXT("IA102"), TEXT("Catch the inspection cradle: Bo's sleeve is caught in it"),
				{ { TEXT("Annunciator"), TEXT("Please declare all living articles.") }, { TEXT("Bo"), TEXT("Me. Put me down for one.") }, { TEXT("Evi"), TEXT("The yellow strap. It's carrying him with it!") } },
				{ { TEXT("use:Rail"), TEXT("IA104"), TEXT("rescue"), TEXT("Hand") }, { TEXT("use:Cut"), TEXT("IA105"), TEXT("rescue"), TEXT("Cut") }, { TEXT("late"), TEXT("IA105"), TEXT("rescue"), TEXT("Cut") } } },
			{ TEXT("IA104"), TEXT("Park the strap on the empty bed"),
				{ { TEXT("Bo"), TEXT("I'll tell my sister I flew.") }, { TEXT("You"), TEXT("You did a little.") } },
				{ { TEXT("use:Strap"), TEXT("IA106"), nullptr, nullptr } } },
			{ TEXT("IA105"), TEXT("Work the floor winch to lift the case clear"),
				{ { TEXT("Bo"), TEXT("I knew that coat would outlive me. Glad to be wrong.") }, { TEXT("Evi"), TEXT("You owe me a very large pair of scissors.") } },
				{ { TEXT("use:Winch"), TEXT("IA106"), nullptr, nullptr } } },
			{ TEXT("IA106"), TEXT("The scale reads one extra resident. Take the case to Iri"),
				{ { TEXT("Annunciator"), TEXT("Excess weight. Please discard the contents.") }, { TEXT("Bo"), TEXT("They changed the voice last week. Used to ask you to check.") },
				  { TEXT("Iri"), TEXT("Don't put that through the rollers. Give me your end.") } },
				{ { TEXT("use:Case"), TEXT("IA107"), nullptr, nullptr } } },
			{ TEXT("IA107"), TEXT("Choose a way through inspection: guard Iri's bench, or go to the scale for a visitor pass"),
				{ { TEXT("Iri"), TEXT("The desk can give you a proper visitor pass. It takes a minute. In a minute they'll have cleared this bench.") },
				  { TEXT("Bo"), TEXT("Or I can keep the desk busy. Go help her put the hinges back on.") } },
				{ { TEXT("use:Bench"), TEXT("IA108"), TEXT("entry"), TEXT("Bench") }, { TEXT("use:Register"), TEXT("IA109"), TEXT("entry"), TEXT("Register") } } },
			{ TEXT("IA108"), TEXT("Hold the workbench: lock both hinged flaps, or see the patrol off"),
				{ { TEXT("Iri"), TEXT("Read the name on the lining.") }, { TEXT("Bo"), TEXT("That's our shift supervisor's mother.") }, { TEXT("Iri"), TEXT("Now put the staff down and hold this straight.") } },
				{ { TEXT("use:HingeLeft"), nullptr, nullptr, nullptr }, { TEXT("use:HingeRight"), nullptr, nullptr, nullptr }, { TEXT("hinges"), TEXT("IA110"), nullptr, nullptr }, { TEXT("clear:Patrol"), TEXT("IA110"), nullptr, nullptr } } },
			{ TEXT("IA109"), TEXT("Enter a living passenger: pick the moving shape in the manifest at the scale"),
				{ { TEXT("Annunciator"), TEXT("Quantity?") }, { TEXT("You"), TEXT("Ask them.") }, { TEXT("Bo"), TEXT("We're going to need a bigger form.") } },
				{ { TEXT("use:Manifest"), TEXT("IA110"), nullptr, nullptr } } },
			{ TEXT("IA110"), TEXT("Stop the Keeper of Measures: brace both empty pans, or beat its crew"),
				{ { TEXT("Bo"), TEXT("Empty pan's the one going up. Put something heavy in it.") }, { TEXT("You"), TEXT("How heavy?") }, { TEXT("Bo"), TEXT("You'll do.") } },
				{ { TEXT("use:PanOne"), nullptr, nullptr, nullptr }, { TEXT("use:PanTwo"), nullptr, nullptr, nullptr }, { TEXT("pans"), TEXT("IA111"), nullptr, nullptr }, { TEXT("clear:Keeper"), TEXT("IA111"), nullptr, nullptr } } },
			{ TEXT("IA111"), TEXT("Cross the white collar into the gallery"),
				{ { TEXT("Bo"), TEXT("Visitor. One day. You're allowed to touch everything with a handle.") }, { TEXT("Iri"), TEXT("That sounds generous until you get in there.") } },
				{ { TEXT("cross"), TEXT("IA201"), nullptr, nullptr } } },
			{ TEXT("IA201"), TEXT("Round the bend and reach the viewing rail"),
				{ },
				{ { TEXT("at:Rain"), TEXT("IA202"), nullptr, nullptr } } },
			{ TEXT("IA202"), TEXT("Watch the rain case. Cover one of its three lamps, or ask Iri to compare"),
				{ { TEXT("You"), TEXT("How many are there?") }, { TEXT("Iri"), TEXT("At this end? Two hundred and nine.") }, { TEXT("You"), TEXT("At this end.") },
				  { TEXT("Iri"), TEXT("They tell visitors it's the sunset demonstration.") }, { TEXT("You"), TEXT("Does it always miss that one?") }, { TEXT("Iri"), TEXT("That's what I was hoping you'd ask.") } },
				{ { TEXT("use:Shutter"), TEXT("IA203"), TEXT("response"), TEXT("Manual") }, { TEXT("use:Compare"), TEXT("IA204"), TEXT("response"), TEXT("Guided") } } },
			{ TEXT("IA203"), TEXT("Watch the windows answer: the row skips the lamp you covered"),
				{ { TEXT("You"), TEXT("I moved it.") }, { TEXT("Iri"), TEXT("They saw you move it.") } },
				{ { TEXT("use:Shutter"), nullptr, nullptr, nullptr }, { TEXT("auto"), TEXT("IA205"), nullptr, nullptr } } },
			{ TEXT("IA204"), TEXT("Compare the two replies with Iri"),
				{ { TEXT("Iri"), TEXT("The second row lost a kitchen. Here. They put it back in the row above.") }, { TEXT("You"), TEXT("Somebody's keeping count.") } },
				{ { TEXT("auto"), TEXT("IA205"), nullptr, nullptr } } },
			{ TEXT("IA205"), TEXT("Answer the household behind the glass"),
				{ { TEXT("Peli"), TEXT("Whoever you are, could you move your elbow?") }, { TEXT("You"), TEXT("Sorry.") }, { TEXT("Peli"), TEXT("That's better. That's the first bit of sky we've had since lunch.") }, { TEXT("Iri"), TEXT("Peli? It's Iri. I brought a witness.") } },
				{ { TEXT("use:Dates"), TEXT("IA206"), nullptr, nullptr }, { TEXT("at:Gate"), TEXT("IA207"), nullptr, nullptr } } },
			{ TEXT("IA206"), TEXT("Follow the blue cuff along the floor to the dispatch gate"),
				{ { TEXT("You"), TEXT("You've been doing this for eight hundred years?") }, { TEXT("Peli"), TEXT("I've been doing it for nine. Before that it was my wife.") }, { TEXT("Peli"), TEXT("She kept telling me I was coming in early on the piano.") } },
				{ { TEXT("at:Gate"), TEXT("IA207"), nullptr, nullptr } } },
			{ TEXT("IA207"), TEXT("Reach the dispatch gate"),
				{ { TEXT("Iri"), TEXT("They've come for the letters. Leave the cases where they are.") } },
				{ { TEXT("auto"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA208"), TEXT("The patrol has put its staffs down. Walk under the propped gate to the Fold Table"),
				{ { TEXT("Iri"), TEXT("Read the lining. All the way to the hem.") }, { TEXT("Bo"), TEXT("[Radio] That's two more people asking for a pen.") } },
				{ { TEXT("at:Table"), TEXT("IA210"), nullptr, nullptr } } },
			{ TEXT("IA209"), TEXT("Reopen the public lane: pull both corner posts, or beat the patrol"),
				{ { TEXT("You"), TEXT("My pass says I can go through.") }, { TEXT("Iri"), TEXT("It does. Put it where the door can read it.") } },
				{ { TEXT("use:PostOne"), nullptr, nullptr, nullptr }, { TEXT("use:PostTwo"), nullptr, nullptr, nullptr }, { TEXT("clear:Gate"), nullptr, nullptr, nullptr }, { TEXT("at:Table"), TEXT("IA210"), nullptr, nullptr } } },
			{ TEXT("IA210"), TEXT("Hold still on the Fold Table"),
				{ { TEXT("Evi"), TEXT("That line just went underneath you.") }, { TEXT("Kett An"), TEXT("[Intercom] Hold still. Your street has been listed as occupied.") }, { TEXT("You"), TEXT("That's my foot you've listed.") } },
				{ { TEXT("auto"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA301"), TEXT("Leave the blue cup and step onto the dry gutter"),
				{ { TEXT("Tavi"), TEXT("Stop there. You've brought a wave with you.") }, { TEXT("You"), TEXT("Where?") }, { TEXT("Tavi"), TEXT("Look at your shoes.") } },
				{ { TEXT("at:Gutter"), TEXT("IA302"), nullptr, nullptr } } },
			{ TEXT("IA302"), TEXT("Divert the wash"),
				{ { TEXT("Peli"), TEXT("A drop comes off that rim every half minute. Big one today.") }, { TEXT("Tavi"), TEXT("Get it into the cistern. We can use that.") } },
				{ { TEXT("auto"), TEXT("IA304"), nullptr, nullptr } } },
			{ TEXT("IA304"), TEXT("Open the two gutters: one gate at the steps, one on the roof landing"),
				{ { TEXT("Peli"), TEXT("I've got this side. You can let go.") }, { TEXT("You"), TEXT("You sure?") }, { TEXT("Peli"), TEXT("Yes. It's my good foot.") } },
				{ { TEXT("use:GateSteps"), nullptr, nullptr, nullptr }, { TEXT("use:GateRoof"), nullptr, nullptr, nullptr }, { TEXT("water"), TEXT("IA305"), nullptr, nullptr } } },
			{ TEXT("IA305"), TEXT("Read the petitions on the plaza boards"),
				{ { TEXT("You"), TEXT("I thought you wanted to get out.") }, { TEXT("Tavi"), TEXT("My father did. He built the signal. See that chair across the window?") }, { TEXT("Tavi"), TEXT("I know which window is ours. My father always left one chair in the way.") }, { TEXT("You"), TEXT("What do you want?") }, { TEXT("Tavi"), TEXT("A door I can open. I've got a class at four.") } },
				{ { TEXT("use:Petitions"), TEXT("IA306"), nullptr, nullptr } } },
			{ TEXT("IA306"), TEXT("The meeting has voted. Choose how its record is kept"),
				{ { TEXT("Tavi"), TEXT("Twenty-eight households staying. One passenger ready to go. Anybody need me to count it again?") }, { TEXT("Peli"), TEXT("I'd like my address left out of the bright bit.") }, { TEXT("You"), TEXT("Who gets to read the list?") } },
				{ { TEXT("use:Totals"), TEXT("IA307"), TEXT("record"), TEXT("Totals") }, { TEXT("use:School"), TEXT("IA308"), TEXT("record"), TEXT("School") } } },
			{ TEXT("IA307"), TEXT("The count hangs outside. Go on to the lever monument"),
				{ { TEXT("Peli"), TEXT("There. My kitchen's a kitchen again.") }, { TEXT("Tavi"), TEXT("Could you put the hours underneath? People come during arithmetic.") } },
				{ { TEXT("at:Lever"), TEXT("IA309"), nullptr, nullptr } } },
			{ TEXT("IA308"), TEXT("The roll stays with the teacher. Go on to the lever monument"),
				{ { TEXT("Tavi"), TEXT("I haven't got a safe.") }, { TEXT("You"), TEXT("Where do you keep the answers to the exams?") }, { TEXT("Tavi"), TEXT("That'll do.") } },
				{ { TEXT("at:Lever"), TEXT("IA309"), nullptr, nullptr } } },
			{ TEXT("IA309"), TEXT("Free the resident lever: pull both anchors with Peli, or see the crew off"),
				{ { TEXT("Peli"), TEXT("You can't pull it from your side and mine.") }, { TEXT("You"), TEXT("Then you take the inside.") }, { TEXT("Peli"), TEXT("Been waiting for you to get there.") } },
				{ { TEXT("use:AnchorOne"), nullptr, nullptr, nullptr }, { TEXT("use:AnchorTwo"), nullptr, nullptr, nullptr }, { TEXT("anchors"), TEXT("IA310"), nullptr, nullptr }, { TEXT("clear:Sled"), TEXT("IA310"), nullptr, nullptr } } },
			{ TEXT("IA310"), TEXT("Take the drawing back through the blue cup"),
				{ { TEXT("Tavi"), TEXT("Bring the drawing back with all the mistakes marked.") }, { TEXT("You"), TEXT("Who made it?") }, { TEXT("Tavi"), TEXT("Last year's class. They'll want a grade.") } },
				{ { TEXT("use:Cup"), nullptr, nullptr, nullptr } } },
			{ TEXT("IAEND"), TEXT("The garden door beyond is still being built. Take a lift back to the quay"),
				{ },
				{ { TEXT("use:Shutter"), nullptr, nullptr, nullptr } } },
		};
		return All;
	}

	const FNode* FindNode(FName Id)
	{
		for (const FNode& Each : Script()) { if (Id == FName(Each.Id)) { return &Each; } }
		return nullptr;
	}

	float SpokenFor(const TCHAR* Text) { return FMath::Clamp(1.6f + 0.055f * FCString::Strlen(Text), 2.4f, 7.f); }

	// The rain case: three rows of eight windows that go dark one after another, then all come back.
	const int32 NumWindows = 24, ChairWindow = 13;
	const float WindowStep = 0.3f, SweepLength = NumWindows * WindowStep + 2.4f;
	const int32 ShutterWindow[] = { 9, 11, 18 };
	// The gallery's dispatch gate and Fold Table, and the corner of the town of Lume (a second room, beside the gallery).
	const float GateX = 20960.f, TableX = 25060.f;
	const FVector LumeAt(0.f, 14000.f, 0.f);

	const FLinearColor ArkChalk(0.62f, 0.6f, 0.55f), ArkRubber(0.03f, 0.03f, 0.035f), ArkWhite(0.9f, 0.9f, 0.86f), ArkViolet(0.25f, 0.1f, 0.4f);
	const FLinearColor ArkSulfur(1.f, 0.85f, 0.45f), ArkStone(0.015f, 0.015f, 0.02f), ArkBrass(0.55f, 0.4f, 0.12f), ArkOrange(1.f, 0.48f, 0.1f);
}

int32 APWArchive::GetNumNodes() { return Script().Num(); }

FVector APWArchive::GetLumeCorner() { return LumeAt; }

int32 APWArchive::GetNumLines()
{
	int32 Count = 0;
	for (const FNode& Each : Script()) { Count += Each.Lines.Num(); }
	return Count;
}

void APWArchive::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (APWPedestrian* Person : People) { if (Person) { Person->Destroy(); } }
	People.Reset();
	if (Crew.IsValid()) { StandCrewDown(); Crew->Destroy(); }
	HideOutdoors(false);
	if (Camera) { Camera->Destroy(); }
	Super::EndPlay(EndPlayReason);
}

UStaticMeshComponent* APWArchive::AddPiece(const TCHAR* Path, const FVector& Where, float Yaw, float Scale)
{
	// A piece from one of the bought packs. Not there: the room is only barer.
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh) { return nullptr; }
	UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
	Piece->SetStaticMesh(Mesh);
	Piece->SetMobility(EComponentMobility::Movable);
	Piece->SetupAttachment(RootComponent);
	Piece->SetRelativeLocationAndRotation(Where, FRotator(0.f, Yaw, 0.f));
	Piece->SetRelativeScale3D(FVector(Scale));
	Piece->SetCollisionProfileName(TEXT("BlockAll"));
	Piece->SetCanEverAffectNavigation(true);
	Piece->RegisterComponent();
	return Piece;
}

UStaticMeshComponent* APWArchive::Glow(const FVector& Centre, const FVector& Size, const FLinearColor& Colour)
{
	UStaticMeshComponent* Made = AddGlow(Centre, Size, Colour);
	if (Made && FParse::Param(FCommandLine::Get(), TEXT("PWArchiveNoGlow"))) { Made->SetVisibility(false); }
	return Made;
}

void APWArchive::AddLamp(const FVector& Where, const FLinearColor& Colour, float Strength, float Reach, bool bShadows)
{
	if (FParse::Param(FCommandLine::Get(), TEXT("PWArchiveNoLamps"))) { return; }
	UPointLightComponent* Lamp = NewObject<UPointLightComponent>(this);
	Lamp->SetMobility(EComponentMobility::Movable);
	Lamp->SetupAttachment(RootComponent);
	Lamp->SetRelativeLocation(Where);
	Lamp->SetIntensityUnits(ELightUnits::Unitless);
	// Lit for the fixed camera these rooms are seen through (HideOutdoors); one number moves them all.
	float Scale = 8.f;
	FParse::Value(FCommandLine::Get(), TEXT("PWArchiveLamps="), Scale);
	Lamp->SetIntensity(Strength * Scale);
	Lamp->SetAttenuationRadius(Reach);
	Lamp->SetLightColor(Colour);
	Lamp->SetCastShadows(bShadows);
	Lamp->RegisterComponent();
}

void APWArchive::AddProp(FName Id, const TCHAR* Event, const TCHAR* Prompt, const FVector& Local, bool bAlways)
{
	FPWStoryProp& Prop = Props.AddDefaulted_GetRef();
	Prop.Id = Id;
	Prop.Event = FName(Event);
	Prop.Prompt = Prompt;
	Prop.Where = GetActorTransform().TransformPosition(Local);
	Prop.bAlways = bAlways;
	// A small light to walk to. Only lit while the thing can be used.
	Prop.Marker = Glow(Local + FVector(0.f, 0.f, 150.f), FVector(16.f, 16.f, 16.f), bAlways ? ArkSulfur : ArkOrange);
	if (Prop.Marker.IsValid()) { Prop.Marker->SetVisibility(bAlways); }
}

APWPedestrian* APWArchive::AddPerson(const FString& Name, const FVector& Local, float Yaw, int32 Look)
{
	const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->CityLife.People;
	if (Looks.IsEmpty()) { return nullptr; }
	const FPWCostume& Outfit = Looks[Look % Looks.Num()];
	if (!Outfit.Mesh.LoadSynchronous()) { return nullptr; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Feet = GetActorTransform().TransformPosition(Local);
	APWPedestrian* Person = GetWorld()->SpawnActor<APWPedestrian>(APWPedestrian::StaticClass(), FTransform(FRotator(0.f, Yaw, 0.f), Feet + FVector(0.f, 0.f, 88.f)), Params);
	if (Person)
	{
		Person->Setup(Outfit, 1.f);
		People.Add(Person);
		Named.Add(Name, Person);
	}
	return Person;
}

void APWArchive::BuildBare()
{
	// (Not "bare" in the sense of a missing map: this place is always built here. It is told apart by its class.)
	bBare = true;
	Props.Reset();
	Windows.Reset();
	BuildCustoms();
	BuildGalleryBend();
	BuildGalleryDeep();
	BuildLume();
	const FTransform Here = GetActorTransform();
	Bounds = FBox::BuildAABB(Here.TransformPosition(FVector(13450.f, 8050.f, 3350.f)), FVector(13550.f, 12350.f, 3520.f));
	Def.Entry = FVector(520.f, 0.f, 10.f);
	Def.EntryYaw = 0.f;
	Def.AreaSize = FVector::ZeroVector;
	UE_LOG(LogParagonWorld, Display, TEXT("Archive: customs, the gallery and Lume built, %d things to use, %d people, %d windows"), Props.Num(), People.Num(), Windows.Num());
}

void APWArchive::BuildCustoms()
{
	// R1 Customs, to the bible's box: 48 m wide, 96 m of travel, 32 m clear. The way in is at x 0, looking along +X.
	const float Long = 9600.f, Half = 2400.f, High = 3200.f;
	AddBlock(FVector(Long * 0.5f, 0.f, -30.f), FVector(Long + 100.f, Half * 2.f + 60.f, 60.f), ArkRubber);
	AddBlock(FVector(Long * 0.5f, 0.f, High + 30.f), FVector(Long + 100.f, Half * 2.f + 60.f, 60.f), ArkChalk * 0.6f);
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(FVector(Long * 0.5f, Side * (Half + 30.f), High * 0.5f), FVector(Long + 100.f, 60.f, High), ArkChalk);
		// Ribbed rubber to head height, and a line of worn violet ink along it.
		AddBlock(FVector(Long * 0.5f, Side * (Half - 8.f), 110.f), FVector(Long, 16.f, 220.f), ArkRubber * 1.6f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Glow(FVector(Long * 0.5f, Side * (Half - 18.f), 228.f), FVector(Long - 200.f, 5.f, 6.f), ArkViolet * 0.6f);
		// A lane painted on the floor each side of the pit.
		Glow(FVector(Long * 0.5f, Side * 1000.f, 0.8f), FVector(Long - 1400.f, 10.f, 1.6f), ArkViolet * 0.3f);
	}
	AddBlock(FVector(-30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), ArkChalk);
	// ArkSulfur light from outside, through the high slot over the way in.
	Glow(FVector(6.f, 0.f, 2300.f), FVector(8.f, 3000.f, 800.f), ArkSulfur * 0.7f);
	AddLamp(FVector(500.f, 0.f, 2000.f), ArkSulfur, 90000.f, 5200.f, false);

	// The far wall and the white collar: a door 8 m wide in a white jaw, shut until the pass is stamped.
	const float DoorHalf = 400.f, DoorHigh = 620.f;
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(FVector(Long + 30.f, Side * (DoorHalf + (Half - DoorHalf) * 0.5f + 15.f), High * 0.5f), FVector(60.f, Half - DoorHalf + 30.f, High), ArkChalk);
		AddBlock(FVector(Long - 40.f, Side * (DoorHalf + 70.f), DoorHigh * 0.5f + 40.f), FVector(160.f, 140.f, DoorHigh + 80.f), ArkWhite);
	}
	AddBlock(FVector(Long + 30.f, 0.f, DoorHigh + (High - DoorHigh) * 0.5f), FVector(60.f, DoorHalf * 2.f, High - DoorHigh), ArkChalk);
	AddBlock(FVector(Long - 40.f, 0.f, DoorHigh + 70.f), FVector(160.f, DoorHalf * 2.f + 280.f, 140.f), ArkWhite);
	// The chip in the clamp: the same one is on the other side of the collar.
	Glow(FVector(Long - 124.f, DoorHalf + 60.f, 300.f), FVector(6.f, 40.f, 40.f), ArkViolet);
	Collar = AddBlock(FVector(Long + 30.f, 0.f, DoorHigh * 0.5f), FVector(50.f, DoorHalf * 2.f, DoorHigh), ArkWhite * 0.8f);

	// The way in: the same white jaw, the dry landing pad, and the lift back down to the quay beside it.
	for (const float Side : { -1.f, 1.f }) { AddBlock(FVector(60.f, Side * 620.f, 360.f), FVector(120.f, 140.f, 720.f), ArkWhite); }
	AddBlock(FVector(60.f, 0.f, 780.f), FVector(120.f, 1380.f, 140.f), ArkWhite);
	Glow(FVector(520.f, 0.f, 1.f), FVector(800.f, 800.f, 2.f), ArkSulfur * 0.18f);
	AddBlock(FVector(260.f, -1300.f, 6.f), FVector(360.f, 360.f, 12.f), ArkWhite * 0.7f);
	AddProp(TEXT("LiftCustoms"), TEXT("use:Lift"), TEXT("[E] Take the lift back down to the quay"), FVector(260.f, -1300.f, 0.f), true);

	// The empty pressure bed, and beside it the track of the inspection cradle.
	AddBlock(FVector(1650.f, -250.f, 55.f), FVector(230.f, 100.f, 50.f), FLinearColor(0.2f, 0.32f, 0.5f));
	AddBlock(FVector(1560.f, -250.f, 92.f), FVector(50.f, 90.f, 24.f), ArkWhite)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (const float Side : { -1.f, 1.f }) { AddBlock(FVector(2550.f, -800.f + Side * 110.f, 8.f), FVector(1900.f, 14.f, 16.f), ArkBrass)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	AddBlock(FVector(2550.f, -1010.f, 104.f), FVector(1900.f, 14.f, 14.f), ArkWhite);
	for (int32 i = 0; i < 5; ++i) { AddBlock(FVector(1650.f + i * 450.f, -1010.f, 52.f), FVector(14.f, 14.f, 104.f), ArkWhite); }
	CradleX = 1800.f;
	Cradle = AddBlock(FVector(CradleX, -800.f, 40.f), FVector(260.f, 190.f, 40.f), ArkSulfur * 0.5f);
	Cradle->SetCanEverAffectNavigation(false);
	AddBlock(FVector(2900.f, -300.f, 40.f), FVector(110.f, 110.f, 80.f), ArkBrass);
	AddProp(TEXT("Rail"), TEXT("use:Rail"), TEXT("[E] Catch the white rail and hold Bo steady"), FVector(2450.f, -1090.f, 0.f));
	AddProp(TEXT("Cut"), TEXT("use:Cut"), TEXT("[E] \"Evi, cut it!\""), FVector(1480.f, -40.f, 0.f));
	AddProp(TEXT("Strap"), TEXT("use:Strap"), TEXT("[E] Park the strap on the bed"), FVector(1700.f, -120.f, 0.f));
	AddProp(TEXT("Winch"), TEXT("use:Winch"), TEXT("[E] Work the floor winch"), FVector(2900.f, -180.f, 0.f));

	// The inspection pit in the middle, with its rollers: the floor forks round it.
	const FVector Pit(4200.f, 0.f, 0.f);
	AddBlock(Pit + FVector(-720.f, 0.f, 45.f), FVector(40.f, 1640.f, 90.f), ArkChalk);
	AddBlock(Pit + FVector(720.f, 0.f, 45.f), FVector(40.f, 1640.f, 90.f), ArkChalk);
	AddBlock(Pit + FVector(0.f, -800.f, 45.f), FVector(1400.f, 40.f, 90.f), ArkChalk);
	AddBlock(Pit + FVector(0.f, 800.f, 45.f), FVector(1400.f, 40.f, 90.f), ArkChalk);
	Glow(Pit + FVector(0.f, 0.f, 1.5f), FVector(1380.f, 1560.f, 3.f), FLinearColor(0.f, 0.f, 0.f));
	for (int32 i = 0; i < 9; ++i) { Glow(Pit + FVector(-560.f + i * 140.f, 0.f, 12.f), FVector(60.f, 1500.f, 20.f), (i % 2 == 0 ? ArkSulfur : ArkViolet) * 0.22f); }

	// The Keeper's three pans on the left of the pit; two of them can be braced.
	AddBlock(FVector(3650.f, -1500.f, 12.f), FVector(240.f, 240.f, 24.f), ArkBrass);
	AddBlock(FVector(4750.f, -1500.f, 12.f), FVector(240.f, 240.f, 24.f), ArkBrass);
	AddBlock(FVector(4200.f, -2050.f, 12.f), FVector(240.f, 240.f, 24.f), ArkBrass);
	AddProp(TEXT("PanOne"), TEXT("use:PanOne"), TEXT("[E] Brace the empty pan"), FVector(3650.f, -1330.f, 0.f));
	AddProp(TEXT("PanTwo"), TEXT("use:PanTwo"), TEXT("[E] Brace the empty pan"), FVector(4750.f, -1330.f, 0.f));

	// The public scale on the left, with the case that knocks; Iri's bench on the right.
	AddBlock(FVector(6200.f, -1500.f, 12.f), FVector(340.f, 340.f, 24.f), ArkWhite * 0.8f);
	AddBlock(FVector(6200.f, -1700.f, 140.f), FVector(40.f, 40.f, 280.f), ArkChalk);
	Glow(FVector(6200.f, -1676.f, 250.f), FVector(60.f, 6.f, 36.f), ArkSulfur);
	AddBlock(FVector(6200.f, -1500.f, 56.f), FVector(100.f, 66.f, 64.f), ArkViolet * 1.4f);
	AddProp(TEXT("Case"), TEXT("use:Case"), TEXT("[E] Take the case to Iri"), FVector(6200.f, -1300.f, 0.f));
	AddProp(TEXT("Register"), TEXT("use:Register"), TEXT("[E] \"I'll get us on the register.\""), FVector(6030.f, -1330.f, 0.f));
	AddProp(TEXT("Manifest"), TEXT("use:Manifest"), TEXT("[E] Choose the moving shape in the manifest"), FVector(6370.f, -1330.f, 0.f));
	AddBlock(FVector(6600.f, 1650.f, 45.f), FVector(560.f, 180.f, 90.f), ArkChalk * 0.8f);
	Glow(FVector(6600.f, 1650.f, 93.f), FVector(520.f, 150.f, 4.f), ArkViolet * 0.5f);
	AddLamp(FVector(6600.f, 1450.f, 420.f), FLinearColor(1.f, 0.9f, 0.8f), 14000.f, 1500.f, true);
	AddProp(TEXT("Bench"), TEXT("use:Bench"), TEXT("[E] \"I'll protect the bench.\""), FVector(6600.f, 1380.f, 0.f));
	AddProp(TEXT("HingeLeft"), TEXT("use:HingeLeft"), TEXT("[E] Lock the left flap's hinge"), FVector(6280.f, 1480.f, 0.f));
	AddProp(TEXT("HingeRight"), TEXT("use:HingeRight"), TEXT("[E] Lock the right flap's hinge"), FVector(6920.f, 1480.f, 0.f));

	// Overhead, the luggage rail with its cases; along the right wall, stores from the packs when they are there.
	AddBlock(FVector(Long * 0.5f, 1900.f, 1500.f), FVector(Long - 800.f, 30.f, 30.f), ArkBrass)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 i = 0; i < 11; ++i)
	{
		AddBlock(FVector(900.f + i * 780.f, 1900.f, 1400.f), FVector(8.f, 8.f, 200.f), ArkRubber)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AddBlock(FVector(900.f + i * 780.f, 1900.f, 1250.f), FVector(130.f, 90.f, 100.f), (i % 3 == 0 ? ArkViolet : i % 3 == 1 ? ArkBrass * 0.5f : ArkChalk * 0.5f))->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	static const TCHAR* Stores[] = { TEXT("/Game/Sci_Fi_Grassland/Meshes/Crates/SM_crate_01.SM_crate_01"), TEXT("/Game/Sci_Fi_Grassland/Meshes/Crates/SM_crate_02.SM_crate_02"),
		TEXT("/Game/Sci_Fi_Grassland/Meshes/Container/SM_large_container.SM_large_container"), TEXT("/Game/Mountain_base/Meshes/Computer/SM_computer_03.SM_computer_03") };
	for (int32 i = 0; i < 9; ++i) { AddPiece(Stores[i % 2], FVector(1200.f + i * 520.f, 2150.f - (i % 3) * 60.f, 0.f), i * 37.f, 1.f); }
	AddPiece(Stores[2], FVector(8300.f, -1900.f, 0.f), 90.f, 1.f);
	AddPiece(Stores[3], FVector(6000.f, -2200.f, 0.f), 90.f, 1.f);
	AddPiece(Stores[3], FVector(7300.f, 2200.f, 0.f), -90.f, 1.f);

	for (int32 i = 0; i < 6; ++i)
	{
		const float X = 1300.f + i * 1500.f, Y = (i % 2 == 0 ? -1.f : 1.f) * 1700.f;
		Glow(FVector(X, Y, 1196.f), FVector(420.f, 120.f, 8.f), ArkSulfur);
		AddLamp(FVector(X, Y, 1100.f), FLinearColor(1.f, 0.9f, 0.72f), 70000.f, 3800.f, i == 1 || i == 4);
	}

	AddPerson(TEXT("Evi"), FVector(1480.f, -250.f, 0.f), 0.f, 1);
	AddPerson(TEXT("Bo"), FVector(CradleX, -800.f, 60.f), 90.f, 4);
	AddPerson(TEXT("Iri"), FVector(6600.f, 1500.f, 0.f), -90.f, 7);
}

void APWArchive::BuildGalleryBend()
{
	// The first 65 m of R2: black stone, thin brass, a pool of light at each case. Beyond the collar a wall hides the
	// gallery for the first 14 m (the blind elbow); the way round it is on the right.
	const float From = 9660.f, Long = 17200.f, Half = 4200.f, High = 6800.f, Mid = From + Long * 0.5f;
	AddBlock(FVector(Mid, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), ArkStone);
	AddBlock(FVector(Mid, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), ArkStone);
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(FVector(Mid, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), ArkStone);
		AddBlock(FVector(From + 60.f, Side * 3325.f, 1600.f), FVector(60.f, 1810.f, 3200.f), ArkStone);
	}
	AddBlock(FVector(From + 60.f, 0.f, (3200.f + High) * 0.5f), FVector(60.f, Half * 2.f + 60.f, High - 3200.f), ArkStone);
	AddBlock(FVector(From + Long, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), ArkStone);
	AddBlock(FVector(From + 1300.f, -1250.f, High * 0.5f), FVector(60.f, 5900.f, High), ArkStone);
	Glow(FVector(From + 1266.f, -1250.f, 6.f), FVector(6.f, 5700.f, 6.f), ArkBrass * 0.5f);
	AddLamp(FVector(From + 650.f, 1900.f, 500.f), FLinearColor(1.f, 0.8f, 0.6f), 9000.f, 1800.f, false);
	// The hall itself is dim so the cases glow, but not so dim the floor is lost.
	for (int32 i = 0; i < 10; ++i) { AddLamp(FVector(From + 2300.f + i * 1500.f, 600.f, 2600.f), FLinearColor(0.75f, 0.8f, 1.f), 30000.f, 4200.f, false); }
	// The same chipped clamp, seen from this side.
	Glow(FVector(From + 96.f, 460.f, 300.f), FVector(6.f, 40.f, 40.f), ArkViolet);
	AddBlock(FVector(11400.f, 2600.f, 6.f), FVector(360.f, 360.f, 12.f), ArkWhite * 0.5f);
	AddProp(TEXT("LiftGallery"), TEXT("use:Lift"), TEXT("[E] Take the freight lift back down to the quay"), FVector(11400.f, 2600.f, 0.f), true);

	// The viewing rail, with the cases behind it.
	const float RailY = -1300.f, CaseY = -1900.f;
	AddBlock(FVector(13500.f, RailY, 106.f), FVector(3700.f, 10.f, 10.f), ArkBrass);
	for (int32 i = 0; i < 9; ++i) { AddBlock(FVector(11700.f + i * 450.f, RailY, 52.f), FVector(10.f, 10.f, 104.f), ArkBrass); }

	// The rain case: a street under glass, 2.4 m across, with three rows of lit windows turned to the rail.
	const float CaseX = 12800.f;
	AddBlock(FVector(CaseX, CaseY, 45.f), FVector(270.f, 270.f, 90.f), ArkStone * 3.f);
	AddBlock(FVector(CaseX, CaseY + 20.f, 96.f), FVector(240.f, 200.f, 12.f), FLinearColor(0.08f, 0.07f, 0.06f));
	AddBlock(FVector(CaseX, CaseY + 110.f, 170.f), FVector(236.f, 10.f, 140.f), FLinearColor(0.1f, 0.07f, 0.05f));
	// Three rooflines behind the window wall: the same three are full-size streets on the other side of the Fold Table.
	AddBlock(FVector(CaseX - 76.f, CaseY + 40.f, 262.f), FVector(70.f, 130.f, 44.f), FLinearColor(0.16f, 0.07f, 0.04f));
	AddBlock(FVector(CaseX, CaseY + 40.f, 276.f), FVector(70.f, 130.f, 72.f), FLinearColor(0.12f, 0.08f, 0.06f));
	AddBlock(FVector(CaseX + 76.f, CaseY + 40.f, 256.f), FVector(70.f, 130.f, 32.f), FLinearColor(0.16f, 0.07f, 0.04f));
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 8; ++Column)
		{
			Windows.Add(Glow(FVector(CaseX - 98.f + Column * 28.f, CaseY + 117.f, 216.f - Row * 40.f), FVector(16.f, 4.f, 24.f), FLinearColor(1.f, 0.72f, 0.36f) * 1.6f));
		}
	}
	// The chair somebody always leaves in the way of one window.
	AddBlock(FVector(CaseX - 98.f + (ChairWindow % 8) * 28.f, CaseY + 121.f, 216.f - (ChairWindow / 8) * 40.f - 5.f), FVector(8.f, 3.f, 12.f), FLinearColor(0.02f, 0.02f, 0.02f))->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Rain on the glass: a cold light over the street.
	Glow(FVector(CaseX, CaseY + 30.f, 330.f), FVector(236.f, 190.f, 3.f), FLinearColor(0.25f, 0.4f, 0.7f) * 0.5f);
	AddLamp(FVector(CaseX, RailY + 100.f, 420.f), FLinearColor(0.7f, 0.8f, 1.f), 5000.f, 1100.f, false);
	AddProp(TEXT("Shutter1"), TEXT("use:Shutter1"), TEXT("[E] Cover the left lamp"), FVector(CaseX - 300.f, RailY + 60.f, 0.f));
	AddProp(TEXT("Shutter2"), TEXT("use:Shutter2"), TEXT("[E] Cover the middle lamp"), FVector(CaseX, RailY + 60.f, 0.f));
	AddProp(TEXT("Shutter3"), TEXT("use:Shutter3"), TEXT("[E] Cover the right lamp"), FVector(CaseX + 300.f, RailY + 60.f, 0.f));
	AddProp(TEXT("Compare"), TEXT("use:Compare"), TEXT("[E] Ask Iri to show both patterns"), FVector(CaseX + 620.f, RailY + 60.f, 0.f));

	// Two more cases along the rail: an ocean lit from beneath by its swimmers, and a volcanic tide.
	AddBlock(FVector(14000.f, CaseY, 45.f), FVector(270.f, 270.f, 90.f), ArkStone * 3.f);
	Glow(FVector(14000.f, CaseY, 150.f), FVector(240.f, 240.f, 110.f), FLinearColor(0.1f, 0.5f, 0.9f) * 0.5f);
	AddLamp(FVector(14000.f, RailY + 100.f, 400.f), FLinearColor(0.3f, 0.6f, 1.f), 5000.f, 1100.f, false);
	AddBlock(FVector(15200.f, CaseY, 45.f), FVector(270.f, 270.f, 90.f), ArkStone * 3.f);
	Glow(FVector(15200.f, CaseY, 150.f), FVector(240.f, 240.f, 110.f), FLinearColor(1.f, 0.3f, 0.08f) * 0.5f);
	AddLamp(FVector(15200.f, RailY + 100.f, 400.f), FLinearColor(1.f, 0.45f, 0.2f), 5000.f, 1100.f, false);

	// The terraces beyond: sunset after sunset, receding up the far wall and along the left one.
	static const FLinearColor Dusk[] = { FLinearColor(1.f, 0.42f, 0.12f), FLinearColor(1.f, 0.2f, 0.3f), FLinearColor(0.9f, 0.6f, 0.2f), FLinearColor(0.6f, 0.25f, 0.7f), FLinearColor(1.f, 0.75f, 0.4f) };
	for (int32 Tier = 0; Tier < 7; ++Tier)
	{
		for (int32 i = 0; i < 15; ++i)
		{
			Glow(FVector(From + Long - 36.f, -3710.f + i * 530.f, 420.f + Tier * 600.f), FVector(6.f, 300.f - Tier * 22.f, 190.f - Tier * 14.f), Dusk[(Tier * 3 + i) % 5] * (0.55f - Tier * 0.05f));
		}
		for (int32 i = 0; i < 26; ++i)
		{
			Glow(FVector(11500.f + i * 560.f, -Half + 6.f, 900.f + Tier * 560.f), FVector(300.f - Tier * 22.f, 6.f, 190.f - Tier * 14.f), Dusk[(Tier + i * 2) % 5] * (0.5f - Tier * 0.05f));
		}
	}
	AddPerson(TEXT("Iri "), FVector(CaseX - 620.f, RailY + 160.f, 0.f), -90.f, 7);
}

void APWArchive::BuildGalleryDeep()
{
	// The rest of R2: more cases along the rail, the dispatch gate at 113 m and the Fold Table beyond it.
	const float From = 9660.f, Half = 4200.f, High = 6800.f, RailY = -1300.f, CaseY = -1900.f;
	static const FLinearColor Worlds[] = { FLinearColor(0.2f, 0.9f, 0.5f), FLinearColor(0.9f, 0.8f, 0.3f), FLinearColor(0.5f, 0.3f, 1.f), FLinearColor(1.f, 0.5f, 0.6f) };
	AddBlock(FVector(18650.f, RailY, 106.f), FVector(4400.f, 10.f, 10.f), ArkBrass);
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = 16700.f + i * 1150.f;
		AddBlock(FVector(X, CaseY, 45.f), FVector(270.f, 270.f, 90.f), ArkStone * 3.f);
		Glow(FVector(X, CaseY, 150.f), FVector(240.f, 240.f, 110.f), Worlds[i] * 0.45f);
		AddLamp(FVector(X, RailY + 100.f, 400.f), Worlds[i], 5000.f, 1100.f, false);
		// And a row of taller cases across the aisle, so the hall is not one-sided.
		AddBlock(FVector(X - 500.f, 2600.f, 60.f), FVector(420.f, 420.f, 120.f), ArkStone * 3.f);
		Glow(FVector(X - 500.f, 2600.f, 330.f), FVector(380.f, 380.f, 400.f), Worlds[3 - i] * 0.3f);
	}
	// The blue cuff: a line in the floor from the rain case to the gate.
	Glow(FVector((12800.f + GateX) * 0.5f, RailY + 420.f, 4.f), FVector(GateX - 12800.f, 10.f, 4.f), FLinearColor(0.15f, 0.4f, 1.f));
	AddProp(TEXT("Dates"), TEXT("use:Dates"), TEXT("[E] Read the dates on the brass roof tiles"), FVector(12800.f, RailY + 60.f, 0.f));

	// The dispatch gate.
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(FVector(GateX, Side * (400.f + (Half - 400.f) * 0.5f), High * 0.5f), FVector(60.f, Half - 400.f, High), ArkStone);
		AddBlock(FVector(GateX - 60.f, Side * 430.f, 310.f), FVector(60.f, 60.f, 620.f), ArkBrass);
	}
	AddBlock(FVector(GateX, 0.f, (620.f + High) * 0.5f), FVector(60.f, 800.f, High - 620.f), ArkStone);
	Gate = AddBlock(FVector(GateX, 0.f, 310.f), FVector(40.f, 800.f, 620.f), ArkBrass * 0.4f);
	AddLamp(FVector(GateX - 500.f, 0.f, 700.f), FLinearColor(1.f, 0.85f, 0.6f), 12000.f, 1800.f, false);
	AddProp(TEXT("PostOne"), TEXT("use:PostOne"), TEXT("[E] Pull the left corner post"), FVector(GateX - 300.f, -700.f, 0.f));
	AddProp(TEXT("PostTwo"), TEXT("use:PostTwo"), TEXT("[E] Pull the right corner post"), FVector(GateX - 300.f, 700.f, 0.f));

	// The Fold Table: a brass floor with a blue enamel cup closing round it. The chip in the rim is the one to remember.
	const FLinearColor Enamel(0.05f, 0.18f, 0.6f);
	AddBlock(FVector(TableX, 0.f, 8.f), FVector(1400.f, 1400.f, 16.f), ArkBrass * 0.7f);
	Glow(FVector(TableX, 0.f, 18.f), FVector(1000.f, 6.f, 4.f), ArkSulfur);
	AddBlock(FVector(TableX + 730.f, 0.f, 200.f), FVector(60.f, 1500.f, 400.f), Enamel);
	for (const float Side : { -1.f, 1.f }) { AddBlock(FVector(TableX + 200.f, Side * 730.f, 200.f), FVector(1100.f, 60.f, 400.f), Enamel); }
	AddBlock(FVector(TableX - 320.f, -730.f, 380.f), FVector(70.f, 64.f, 70.f), ArkWhite);
	AddLamp(FVector(TableX, 0.f, 900.f), FLinearColor(0.6f, 0.75f, 1.f), 16000.f, 2400.f, false);
	AddPerson(TEXT("Evi "), FVector(TableX - 1100.f, 500.f, 0.f), 0.f, 1);
	AddBlock(FVector(TableX - 1100.f, 300.f, 45.f), FVector(200.f, 90.f, 60.f), ArkWhite);
	AddProp(TEXT("LiftTable"), TEXT("use:Lift"), TEXT("[E] Take the freight lift back down to the quay"), FVector(TableX - 1500.f, -1500.f, 0.f), true);
	AddBlock(FVector(TableX - 1500.f, -1500.f, 6.f), FVector(360.f, 360.f, 12.f), ArkWhite * 0.5f);
}

void APWArchive::BuildLume()
{
	// R3: the town from the rain case, at the hero's own size. Nothing is shrunk: this is a second, larger room, and
	// what was a 2.4 m exhibit is three streets here. The same window wall, the same chair, the same chipped cup.
	const FVector O = LumeAt;
	const float Long = 18800.f, Half = 6300.f, High = 5400.f;
	const FLinearColor Canvas(0.09f, 0.08f, 0.07f), Rust(0.25f, 0.08f, 0.03f), Enamel(0.05f, 0.18f, 0.6f), Glass(0.02f, 0.025f, 0.035f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Canvas);
	AddBlock(O + FVector(Long * 0.5f, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Glass);
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(Long * 0.5f, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), Glass); }
	AddBlock(O + FVector(-30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Glass);
	AddBlock(O + FVector(Long + 30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Glass);
	// Overhead, what the gallery is from down here: the cold light on the glass, the brass rail as wide as a street,
	// and the shadow of a hand.
	Glow(O + FVector(Long * 0.5f, 0.f, High - 30.f), FVector(Long * 0.9f, Half * 1.6f, 6.f), FLinearColor(0.25f, 0.4f, 0.7f) * 0.12f);
	AddBlock(O + FVector(Long * 0.5f, Half - 900.f, High - 520.f), FVector(Long, 300.f, 300.f), ArkBrass)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AddBlock(O + FVector(6000.f, 2600.f, High - 760.f), FVector(2600.f, 1700.f, 260.f), FLinearColor(0.01f, 0.01f, 0.012f))->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 i = 0; i < 9; ++i) { AddLamp(O + FVector(1400.f + i * 2050.f, (i % 2 ? 1500.f : -1200.f), 2600.f), FLinearColor(1.f, 0.88f, 0.7f), 150000.f, 6000.f, i % 3 == 1); }

	// Arrival: the blue cup, open towards the town, with its chip; the pad; a teaspoon across the skyline; a thread for a handrail.
	AddBlock(O + FVector(60.f, 0.f, 1500.f), FVector(120.f, 2400.f, 3000.f), Enamel);
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(700.f, Side * 1200.f, 1500.f), FVector(1400.f, 120.f, 3000.f), Enamel); }
	AddBlock(O + FVector(1380.f, -1200.f, 2880.f), FVector(180.f, 130.f, 260.f), ArkWhite);
	AddBlock(O + FVector(600.f, 0.f, 6.f), FVector(800.f, 800.f, 12.f), ArkWhite * 0.5f);
	AddLamp(O + FVector(700.f, 0.f, 900.f), FLinearColor(0.6f, 0.75f, 1.f), 14000.f, 2400.f, false);
	if (UStaticMeshComponent* Spoon = AddBlock(O + FVector(3400.f, -4200.f, 1500.f), FVector(5200.f, 700.f, 120.f), FLinearColor(0.5f, 0.5f, 0.52f)))
	{
		Spoon->SetRelativeRotation(FRotator(16.f, 24.f, 0.f));
		Spoon->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	AddBlock(O + FVector(2700.f, 1500.f, 110.f), FVector(3000.f, 14.f, 14.f), ArkWhite)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AddProp(TEXT("Cup"), TEXT("use:Cup"), TEXT("[E] Step back into the blue cup"), O + FVector(600.f, 0.f, 0.f));
	AddProp(TEXT("LiftLume"), TEXT("use:Lift"), TEXT("[E] Call the lift back to the quay"), O + FVector(600.f, 800.f, 0.f), true);

	// The gutter and its two gates. The second is up a pair of steps, on the roof landing.
	AddBlock(O + FVector(1800.f, 0.f, 2.f), FVector(300.f, Half * 2.f - 400.f, 4.f), ArkRubber);
	AddBlock(O + FVector(1500.f, 2900.f, 40.f), FVector(60.f, 1600.f, 80.f), ArkStone * 3.f);
	AddBlock(O + FVector(2600.f, -1500.f, 60.f), FVector(30.f, 400.f, 120.f), Rust);
	AddProp(TEXT("GateSteps"), TEXT("use:GateSteps"), TEXT("[E] Turn the gate at the steps"), O + FVector(2600.f, -1200.f, 0.f));
	AddBlock(O + FVector(2940.f, -2600.f, 22.f), FVector(160.f, 900.f, 44.f), ArkChalk * 0.5f);
	AddBlock(O + FVector(3100.f, -2600.f, 44.f), FVector(160.f, 900.f, 88.f), ArkChalk * 0.5f);
	AddBlock(O + FVector(3630.f, -2600.f, 66.f), FVector(900.f, 900.f, 132.f), ArkChalk * 0.5f);
	AddBlock(O + FVector(3900.f, -2600.f, 190.f), FVector(30.f, 400.f, 120.f), Rust);
	AddProp(TEXT("GateRoof"), TEXT("use:GateRoof"), TEXT("[E] Turn the gate on the roof landing"), O + FVector(3630.f, -2600.f, 132.f));
	AddPerson(TEXT("Tavi"), O + FVector(1500.f, -500.f, 0.f), 180.f, 5);
	AddPerson(TEXT("Peli"), O + FVector(2600.f, -900.f, 0.f), 180.f, 2);

	// Laundry street: the window wall of the rain case, as tall as a house front, under the same three rooflines.
	const float WallX = 6000.f, WallY = -3200.f;
	AddBlock(O + FVector(WallX, WallY, 1750.f), FVector(5900.f, 250.f, 3500.f), FLinearColor(0.1f, 0.07f, 0.05f));
	AddBlock(O + FVector(WallX - 1900.f, WallY - 900.f, 3500.f + 550.f), FVector(1750.f, 2000.f, 1100.f), FLinearColor(0.16f, 0.07f, 0.04f));
	AddBlock(O + FVector(WallX, WallY - 900.f, 3500.f + 900.f), FVector(1750.f, 2000.f, 1800.f), FLinearColor(0.12f, 0.08f, 0.06f));
	AddBlock(O + FVector(WallX + 1900.f, WallY - 900.f, 3500.f + 400.f), FVector(1750.f, 2000.f, 800.f), FLinearColor(0.16f, 0.07f, 0.04f));
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 8; ++Column)
		{
			LumeWindows.Add(Glow(O + FVector(WallX - 2450.f + Column * 700.f, WallY + 130.f, 2900.f - Row * 1000.f), FVector(400.f, 20.f, 600.f), FLinearColor(1.f, 0.72f, 0.36f) * 1.2f));
		}
	}
	AddBlock(O + FVector(WallX - 2450.f + (ChairWindow % 8) * 700.f, WallY + 150.f, 2900.f - (ChairWindow / 8) * 1000.f - 120.f), FVector(200.f, 30.f, 300.f), FLinearColor(0.02f, 0.02f, 0.02f))->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static const FLinearColor Cloth[] = { FLinearColor(0.7f, 0.2f, 0.15f), FLinearColor(0.8f, 0.7f, 0.5f), FLinearColor(0.2f, 0.35f, 0.6f), FLinearColor(0.75f, 0.75f, 0.7f), FLinearColor(0.6f, 0.45f, 0.1f) };
	for (int32 i = 0; i < 4; ++i)
	{
		const float X = 4300.f + i * 900.f;
		AddBlock(O + FVector(X, -700.f, 620.f), FVector(12.f, 4800.f, 12.f), ArkWhite)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		for (int32 j = 0; j < 5; ++j)
		{
			AddBlock(O + FVector(X, -2600.f + j * 900.f, 520.f), FVector(8.f, 420.f + ((i + j) % 3) * 110.f, 190.f), Cloth[(i * 2 + j) % 5])->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	// Staple arches, and mineral flakes the size of umbrellas where the salt has bloomed.
	for (const float X : { 9500.f, 13500.f, 17200.f })
	{
		for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(X, Side * 2300.f, 1300.f), FVector(170.f, 170.f, 2600.f), Rust); }
		AddBlock(O + FVector(X, 0.f, 2600.f + 85.f), FVector(170.f, 4770.f, 170.f), Rust);
	}
	FRandomStream Salt(7);
	for (int32 i = 0; i < 16; ++i)
	{
		if (UStaticMeshComponent* Flake = AddBlock(O + FVector(Salt.FRandRange(2500.f, 18000.f), (i % 2 ? 1.f : -1.f) * Salt.FRandRange(3600.f, 5800.f), Salt.FRandRange(20.f, 60.f)),
			FVector(Salt.FRandRange(60.f, 130.f), Salt.FRandRange(60.f, 130.f), 6.f), FLinearColor(0.75f, 0.78f, 0.8f)))
		{
			Flake->SetRelativeRotation(FRotator(Salt.FRandRange(-25.f, 25.f), Salt.FRandRange(0.f, 360.f), Salt.FRandRange(-25.f, 25.f)));
			Flake->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	// The classroom, on the right.
	AddBlock(O + FVector(7800.f, 3900.f, 700.f), FVector(1800.f, 1400.f, 1400.f), FLinearColor(0.2f, 0.12f, 0.08f));
	Glow(O + FVector(7800.f, 3190.f, 110.f), FVector(110.f, 8.f, 220.f), FLinearColor(1.f, 0.8f, 0.5f));
	for (int32 i = 0; i < 3; ++i) { Glow(O + FVector(7200.f + i * 600.f, 3190.f, 800.f), FVector(260.f, 8.f, 300.f), FLinearColor(1.f, 0.8f, 0.5f) * 0.7f); }

	// Petition plaza: three boards, and the two ways of keeping the vote.
	AddBlock(O + FVector(11200.f, 0.f, 2.f), FVector(2600.f, 2600.f, 4.f), ArkChalk * 0.4f);
	for (int32 i = 0; i < 3; ++i) { AddBlock(O + FVector(10500.f + i * 700.f, -900.f, 130.f), FVector(500.f, 30.f, 220.f), ArkWhite * 0.8f); }
	AddLamp(O + FVector(11200.f, -400.f, 600.f), FLinearColor(1.f, 0.9f, 0.75f), 14000.f, 2200.f, false);
	AddProp(TEXT("Petitions"), TEXT("use:Petitions"), TEXT("[E] Read the three petitions, then go in to the meeting"), O + FVector(11200.f, -650.f, 0.f));
	AddBlock(O + FVector(10500.f, 900.f, 110.f), FVector(300.f, 30.f, 180.f), ArkSulfur * 0.6f);
	AddProp(TEXT("Totals"), TEXT("use:Totals"), TEXT("[E] \"Post totals at the gallery.\" (The count is public; no names are shown)"), O + FVector(10500.f, 650.f, 0.f));
	AddBlock(O + FVector(11900.f, 900.f, 70.f), FVector(160.f, 120.f, 40.f), FLinearColor(0.3f, 0.1f, 0.08f));
	AddProp(TEXT("School"), TEXT("use:School"), TEXT("[E] \"Keep the roll with the teacher.\" (Visitors ring and wait to be asked in)"), O + FVector(11900.f, 650.f, 0.f));
	AddPerson(TEXT("Tavi "), O + FVector(11200.f, 300.f, 0.f), 180.f, 5);

	// The lever monument: the town's own end of the release, held by a strap with nobody in it.
	AddBlock(O + FVector(15500.f, 0.f, 150.f), FVector(900.f, 900.f, 300.f), ArkStone * 4.f);
	if (UStaticMeshComponent* Lever = AddBlock(O + FVector(15500.f, 0.f, 1500.f), FVector(130.f, 130.f, 2500.f), ArkBrass)) { Lever->SetRelativeRotation(FRotator(18.f, 0.f, 0.f)); }
	Glow(O + FVector(15500.f, 0.f, 520.f), FVector(60.f, 1500.f, 40.f), ArkSulfur);
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(15100.f, Side * 760.f, 40.f), FVector(120.f, 120.f, 80.f), Rust); }
	AddLamp(O + FVector(15300.f, 0.f, 900.f), FLinearColor(1.f, 0.85f, 0.5f), 16000.f, 2600.f, false);
	AddProp(TEXT("AnchorOne"), TEXT("use:AnchorOne"), TEXT("[E] Pull the left anchor with Peli"), O + FVector(14950.f, -760.f, 0.f));
	AddProp(TEXT("AnchorTwo"), TEXT("use:AnchorTwo"), TEXT("[E] Pull the right anchor with Peli"), O + FVector(14950.f, 760.f, 0.f));
	AddPerson(TEXT("Peli "), O + FVector(15900.f, 500.f, 0.f), 180.f, 2);
}

void APWArchive::ApplyGate()
{
	if (Gate)
	{
		Gate->SetVisibility(!bGateOpen);
		Gate->SetCollisionEnabled(bGateOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
}

void APWArchive::Carry(const FVector& Local, float Yaw, const TCHAR* Title, const TCHAR* Under)
{
	APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();
	if (GM && Hero.IsValid())
	{
		GM->ArchiveMove(Hero.Get(), GetActorTransform().TransformPosition(Local + FVector(0.f, 0.f, 10.f)), Yaw, Title, Under);
	}
}

void APWArchive::PlaceForNode()
{
	// A hero who comes back is put down where the story stands, not at the front door.
	const FString Id = Node.ToString();
	if (Id.StartsWith(TEXT("IA3"))) { Carry(LumeAt + FVector(600.f, 0.f, 0.f), 0.f, TEXT("Lume"), TEXT("The street from the rain case, at its own size")); }
	else if (Id == TEXT("IA210") || Id == TEXT("IAEND")) { Carry(FVector(TableX - 900.f, 0.f, 0.f), 0.f, TEXT("The Infinite Archive"), TEXT("The Fold Table")); }
	else if (Id.StartsWith(TEXT("IA2"))) { Carry(FVector(11400.f, 2300.f, 0.f), -90.f, TEXT("The Infinite Archive"), TEXT("The exhibition gallery")); }
}

void APWArchive::Board(APWPlayerCharacter* Player, const FVector& InQuay)
{
	Hero = Player;
	Quay = InQuay;
	if (bBoarding || IsHeroInside()) { return; }
	bBoarding = true;
	if (const APWPlayerState* PS = Player ? Player->GetPlayerState<APWPlayerState>() : nullptr)
	{
		Facts = PS->GetStoryFacts();
	}
	const FString Saved = GetFact(TEXT("XEN.IA.node"));
	if (Node.IsNone() && !Saved.IsEmpty() && FindNode(FName(*Saved)))
	{
		// A hero who has been here before: straight in, and the story picks up at its last checkpoint.
		Node = FName(*Saved);
		bLinesDone = true;
		NodeTime = 100.f;
	}
	else if (Node.IsNone())
	{
		GoTo(TEXT("IA101"));
	}
}

void APWArchive::GoTo(FName NodeId)
{
	if (FindNode(NodeId))
	{
		Node = NodeId;
		EnterNode();
	}
}

void APWArchive::EnterNode()
{
	const FNode* Now = FindNode(Node);
	if (!Now) { return; }
	Goal = Now->Goal;
	Line = 0;
	LineTime = 0.f;
	NodeTime = 0.f;
	bLinesDone = Now->Lines.Num() == 0;
	const FString Id = Node.ToString();
	bCradleRuns = Id == TEXT("IA102");
	// The collar opens with the stamped pass and stays open.
	const bool bOpen = Id == TEXT("IA111") || Id.StartsWith(TEXT("IA2")) || Id.StartsWith(TEXT("IA3")) || Id == TEXT("IAEND");
	bGateOpen = Id == TEXT("IA208") || Id == TEXT("IA210") || Id.StartsWith(TEXT("IA3")) || Id == TEXT("IAEND");
	ApplyGate();
	if (Collar)
	{
		Collar->SetVisibility(!bOpen);
		Collar->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	if (Id == TEXT("IA108"))
	{
		bHingeLeft = bHingeRight = false;
		SpawnCrew(FVector(5700.f, 700.f, 0.f), TEXT("the inspection bench"), 15, nullptr);
		CrewEvent = TEXT("clear:Patrol");
	}
	else if (Id == TEXT("IA110"))
	{
		bPanOne = bPanTwo = false;
		SpawnCrew(FVector(4200.f, -1500.f, 0.f), TEXT("the pit rim"), 16, TEXT("Keeper of Measures"));
		CrewEvent = TEXT("clear:Keeper");
	}
	else if (Id == TEXT("IA204") && Covered < 0)
	{
		Covered = ShutterWindow[1];
	}
	else if (Id == TEXT("IA208"))
	{
		// They have surrendered: nobody is left standing guard anywhere behind the hero either.
		if (Crew.IsValid()) { StandCrewDown(); Crew->Destroy(); }
		Crew = nullptr;
		CrewEvent = NAME_None;
	}
	else if (Id == TEXT("IA209"))
	{
		bPostOne = bPostTwo = false;
		SpawnCrew(FVector(GateX - 700.f, 0.f, 0.f), TEXT("the dispatch gate"), 15, nullptr);
		CrewEvent = TEXT("clear:Gate");
	}
	else if (Id == TEXT("IA304"))
	{
		bGateSteps = bGateRoof = false;
	}
	else if (Id == TEXT("IA309"))
	{
		bAnchorOne = bAnchorTwo = false;
		SpawnCrew(LumeAt + FVector(14200.f, -1500.f, 0.f), TEXT("the lever monument"), 15, nullptr);
		CrewEvent = TEXT("clear:Sled");
	}
	if (Id == TEXT("IA106") || Id == TEXT("IA111") || Id == TEXT("IA205") || Id == TEXT("IA210") || Id == TEXT("IA305") || Id == TEXT("IA310"))
	{
		Commit();
	}
	RefreshProps();
	UE_LOG(LogParagonWorld, Display, TEXT("Archive: story at %s (%s)"), *Id, *Goal);
}

void APWArchive::RefreshProps()
{
	const FNode* Now = FindNode(Node);
	for (FPWStoryProp& Prop : Props)
	{
		bool bWanted = Prop.bAlways;
		FString Sent = Prop.Event.ToString();
		if (Sent.StartsWith(TEXT("use:Shutter"))) { Sent = TEXT("use:Shutter"); }
		for (int32 i = 0; Now && !bWanted && i < Now->Exits.Num(); ++i) { bWanted = Sent == Now->Exits[i].Event; }
		if ((Prop.Id == TEXT("HingeLeft") && bHingeLeft) || (Prop.Id == TEXT("HingeRight") && bHingeRight) || (Prop.Id == TEXT("PanOne") && bPanOne) || (Prop.Id == TEXT("PanTwo") && bPanTwo)
			|| (Prop.Id == TEXT("PostOne") && (bPostOne || bGateOpen)) || (Prop.Id == TEXT("PostTwo") && (bPostTwo || bGateOpen)) || (Prop.Id == TEXT("GateSteps") && bGateSteps) || (Prop.Id == TEXT("GateRoof") && bGateRoof)
			|| (Prop.Id == TEXT("AnchorOne") && bAnchorOne) || (Prop.Id == TEXT("AnchorTwo") && bAnchorTwo)) { bWanted = false; }
		Prop.bOn = bWanted;
		if (Prop.Marker.IsValid()) { Prop.Marker->SetVisibility(bWanted); }
	}
}

void APWArchive::Commit()
{
	// Only here does a choice become the saved hero's: a hero who leaves before it comes back to the checkpoint before.
	Facts.Add(TEXT("XEN.IA.version"), TEXT("1"));
	Facts.Add(TEXT("XEN.IA.node"), Node.ToString());
	++Commits;
	if (APWPlayerState* PS = Hero.IsValid() ? Hero->GetPlayerState<APWPlayerState>() : nullptr)
	{
		PS->SetStoryFacts(Facts);
		PS->SaveProgress();
	}
}

void APWArchive::SpawnCrew(const FVector& Local, const TCHAR* Place, int32 Level, const TCHAR* BossName)
{
	if (Crew.IsValid()) { StandCrewDown(); Crew->Destroy(); }
	Crew = nullptr;
	CrewTime = 0.f;
	const APWEnemySpawnGroup* Template = nullptr;
	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It && !Template; ++It)
	{
		if (!It->IsIndoor()) { Template = *It; }
	}
	if (!Template) { return; }
	// (Stand-ins: the Survey's own Markers, Folders and sleds are not made yet, so a crew in black armour holds the floor.)
	const FTransform At(FRotator::ZeroRotator, GetActorTransform().TransformPosition(Local + FVector(0.f, 0.f, 20.f)));
	if (APWEnemySpawnGroup* Group = GetWorld()->SpawnActorDeferred<APWEnemySpawnGroup>(Template->GetClass(), At, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Group->SetupIndoor(Template, FText::FromString(Place), EPWFaction::GhostLegion, 220.f);
		Group->SetGroupLevel(Level);
		Group->FinishSpawning(At);
		if (BossName) { Group->BeginMission(Level, FText::FromString(BossName), EPWFaction::GhostLegion); }
		else { Group->SpawnGroup(); }
		Crew = Group;
	}
}

void APWArchive::StandCrewDown()
{
	// Nobody has to be beaten: with the hinges locked or the pans braced, the crew puts its staffs down and goes.
	if (!Crew.IsValid()) { return; }
	const TArray<TWeakObjectPtr<APWEnemyCharacter>> Members = Crew->GetMembers();
	for (const TWeakObjectPtr<APWEnemyCharacter>& Member : Members)
	{
		if (Member.IsValid()) { Member->Destroy(); }
	}
}

bool APWArchive::Fire(FName Event)
{
	FString Sent = Event.ToString();
	if (Sent == TEXT("use:Lift"))
	{
		if (APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>(); GM && Hero.IsValid()) { GM->ArchiveLeave(Hero.Get()); }
		return true;
	}
	if (Sent.StartsWith(TEXT("use:Shutter")) && Sent.Len() > 11)
	{
		Covered = ShutterWindow[FMath::Clamp(FCString::Atoi(*Sent.RightChop(11)) - 1, 0, 2)];
		Sent = TEXT("use:Shutter");
	}
	const FNode* Now = FindNode(Node);
	if (!Now) { return false; }
	for (const FExit& Exit : Now->Exits)
	{
		if (Sent != Exit.Event) { continue; }
		if (!Exit.To)
		{
			if (Sent == TEXT("use:HingeLeft")) { bHingeLeft = true; }
			if (Sent == TEXT("use:HingeRight")) { bHingeRight = true; }
			if (Sent == TEXT("use:PanOne")) { bPanOne = true; }
			if (Sent == TEXT("use:PanTwo")) { bPanTwo = true; }
			if (Sent == TEXT("use:PostOne")) { bPostOne = true; }
			if (Sent == TEXT("use:PostTwo")) { bPostTwo = true; }
			if (Sent == TEXT("use:GateSteps")) { bGateSteps = true; }
			if (Sent == TEXT("use:GateRoof")) { bGateRoof = true; }
			if (Sent == TEXT("use:AnchorOne")) { bAnchorOne = true; }
			if (Sent == TEXT("use:AnchorTwo")) { bAnchorTwo = true; }
			if (Node == TEXT("IA207") && Sent == TEXT("auto"))
			{
				// The way the hero came in decides what waits at the gate.
				GoTo(GetFact(TEXT("XEN.IA.entry")) == TEXT("Bench") ? TEXT("IA208") : TEXT("IA209"));
				return true;
			}
			if (Node == TEXT("IA209") && !bGateOpen && ((bPostOne && bPostTwo) || Sent == TEXT("clear:Gate")))
			{
				StandCrewDown();
				CrewEvent = NAME_None;
				bGateOpen = true;
				ApplyGate();
				Goal = TEXT("The lane is open. Step onto the Fold Table");
			}
			if (Node == TEXT("IA210") && Sent == TEXT("auto"))
			{
				// Nothing is shrunk: the hero is carried to the larger room, behind the closing lip of the cup.
				Carry(LumeAt + FVector(600.f, 0.f, 0.f), 0.f, TEXT("Lume"), TEXT("The street from the rain case, at its own size"));
				GoTo(TEXT("IA301"));
				return true;
			}
			if (Node == TEXT("IA310") && Sent == TEXT("use:Cup"))
			{
				Carry(FVector(TableX - 300.f, 0.f, 0.f), 180.f, TEXT("The Infinite Archive"), TEXT("The Fold Table, the blue cup behind you"));
				GoTo(TEXT("IAEND"));
				return true;
			}
			RefreshProps();
			if (bHingeLeft && bHingeRight && Node == TEXT("IA108")) { StandCrewDown(); return Fire(TEXT("hinges")); }
			if (bPanOne && bPanTwo && Node == TEXT("IA110")) { StandCrewDown(); return Fire(TEXT("pans")); }
			if (bGateSteps && bGateRoof && Node == TEXT("IA304")) { return Fire(TEXT("water")); }
			if (bAnchorOne && bAnchorTwo && Node == TEXT("IA309")) { StandCrewDown(); return Fire(TEXT("anchors")); }
			return true;
		}
		if (Exit.Fact) { Facts.Add(FName(*FString::Printf(TEXT("XEN.IA.%s"), Exit.Fact)), Exit.Value); }
		if (Sent.StartsWith(TEXT("clear:")) || Sent == TEXT("hinges") || Sent == TEXT("pans") || Sent == TEXT("anchors")) { CrewEvent = NAME_None; }
		Node = FName(Exit.To);
		EnterNode();
		return true;
	}
	return false;
}

const FPWStoryProp* APWArchive::FindPropInRange(const AActor* Who) const
{
	if (!Who || !IsHeroInside()) { return nullptr; }
	const FPWStoryProp* Best = nullptr;
	float BestSq = 0.f;
	const FVector At = Who->GetActorLocation();
	for (const FPWStoryProp& Prop : Props)
	{
		const float Sq = FVector::DistSquared2D(At, Prop.Where);
		if (Prop.bOn && Sq < FMath::Square(Prop.Range) && FMath::Abs(At.Z - Prop.Where.Z) < 500.f && (!Best || Sq < BestSq))
		{
			Best = &Prop;
			BestSq = Sq;
		}
	}
	return Best;
}

bool APWArchive::TryInteract(APWPlayerCharacter* Player)
{
	if (const FPWStoryProp* Prop = FindPropInRange(Player))
	{
		Hero = Player;
		Fire(Prop->Event);
		return true;
	}
	return false;
}

bool APWArchive::GetCaption(FString& OutWho, FString& OutText) const
{
	const FNode* Now = FindNode(Node);
	if (!Now || bLinesDone || !Now->Lines.IsValidIndex(Line) || !(bBoarding || IsHeroInside())) { return false; }
	OutWho = Now->Lines[Line].Who;
	OutText = Now->Lines[Line].Text;
	return true;
}

bool APWArchive::IsDark(int32 Row, int32 Column, float AtTime) const
{
	const int32 Order = Row * 8 + Column;
	const int32 Step = FMath::FloorToInt(FMath::Fmod(FMath::Max(0.f, AtTime), SweepLength) / WindowStep);
	// The chair's window is never part of it; nor is the one whose lamp the hero has covered. The window after the
	// covered one is put out twice instead: that is the answer.
	if (Step >= NumWindows || Order == ChairWindow || Order == Covered) { return false; }
	if (Covered >= 0 && Order == Covered + 1) { return Step > Order && Step != Order + 2; }
	return Step > Order;
}

FString APWArchive::GetReply(float AtTime) const
{
	FString Row;
	for (int32 i = 0; i < NumWindows; ++i) { Row += IsDark(i / 8, i % 8, AtTime) ? TEXT("0") : TEXT("1"); }
	return Row;
}

void APWArchive::UpdateRainCase(float Now)
{
	for (int32 i = 0; i < Windows.Num(); ++i)
	{
		if (Windows[i]) { Windows[i]->SetVisibility(!IsDark(i / 8, i % 8, Now)); }
	}
	for (int32 i = 0; i < LumeWindows.Num(); ++i)
	{
		if (LumeWindows[i]) { LumeWindows[i]->SetVisibility(!IsDark(i / 8, i % 8, Now)); }
	}
}

void APWArchive::HideOutdoors(bool bHide)
{
	if (bHide == bOutdoorsHidden) { return; }
	bOutdoorsHidden = bHide;
	if (bHide)
	{
		Outdoors.Reset();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (*It == this) { continue; }
			for (UActorComponent* Each : It->GetComponents())
			{
				USceneComponent* Piece = Cast<USceneComponent>(Each);
				if (Piece && Piece->IsVisible() && (Piece->IsA<UExponentialHeightFogComponent>() || Piece->IsA<UDirectionalLightComponent>() || Piece->IsA<USkyLightComponent>()
					|| Piece->IsA<USkyAtmosphereComponent>() || Piece->IsA<UVolumetricCloudComponent>()))
				{
					Outdoors.Add(Piece);
				}
			}
		}
	}
	for (USceneComponent* Piece : Outdoors) { if (Piece) { Piece->SetVisibility(!bHide, false); } }
	// A map from a pack may let the camera adjust itself to the light (the Monolith level does, between 0 and 16 stops).
	// These rooms are lit for a camera that does not, like the city's: so it is held still while the hero is aboard.
	if (!Camera && bHide)
	{
		Camera = GetWorld()->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(), FTransform::Identity);
		if (Camera)
		{
			float Stops = 1.f;
			FParse::Value(FCommandLine::Get(), TEXT("PWArchiveStops="), Stops);
			Camera->bUnbound = true;
			Camera->Priority = 50000.f;
			Camera->BlendWeight = 1.f;
			FPostProcessSettings& S = Camera->Settings;
			S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias = true;
			S.AutoExposureMinBrightness = S.AutoExposureMaxBrightness = Stops;
			S.AutoExposureBias = 0.f;
			GetWorld()->RemovePostProcessVolume(Camera);
			GetWorld()->InsertPostProcessVolume(Camera);
		}
	}
	if (Camera) { Camera->bEnabled = bHide; }
	if (!bHide) { Outdoors.Reset(); }
}

void APWArchive::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HideOutdoors(IsHeroInside());
	if (!HeroFill)
	{
		HeroFill = NewObject<UPointLightComponent>(this);
		HeroFill->SetMobility(EComponentMobility::Movable);
		HeroFill->SetupAttachment(RootComponent);
		HeroFill->bUseInverseSquaredFalloff = false;
		HeroFill->LightFalloffExponent = 2.f;
		HeroFill->SetAttenuationRadius(900.f);
		HeroFill->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));
		HeroFill->SetCastShadows(false);
		float Strength = 2.f;
		FParse::Value(FCommandLine::Get(), TEXT("PWArchiveFill="), Strength);
		HeroFill->SetIntensity(Strength);
		HeroFill->RegisterComponent();
	}
	HeroFill->SetVisibility(IsHeroInside() && Hero.IsValid());
	if (Hero.IsValid()) { HeroFill->SetWorldLocation(Hero->GetActorLocation() + FVector(0.f, 0.f, 220.f)); }
	APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();
	const FNode* Now = FindNode(Node);
	if (!GM || !Now) { return; }
	// (A hero who falls and gets up again is a new body.)
	if (!Hero.IsValid()) { Hero = Cast<APWPlayerCharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr); }

	// The words, one line after another at the pace of speech.
	NodeTime += DeltaSeconds;
	if (!bLinesDone)
	{
		LineTime += DeltaSeconds;
		if (Now->Lines.IsValidIndex(Line) && LineTime >= SpokenFor(Now->Lines[Line].Text))
		{
			++Line;
			LineTime = 0.f;
		}
		if (!Now->Lines.IsValidIndex(Line)) { bLinesDone = true; LineTime = 0.f; }
	}
	else
	{
		LineTime += DeltaSeconds;
	}

	if (bBoarding)
	{
		// Up the winch as soon as the rooms are ready and Evi has said her piece.
		if (IsReady() && Hero.IsValid() && (bLinesDone || NodeTime > 20.f))
		{
			bBoarding = false;
			GM->ArchiveEnter(Hero.Get());
			if (Node == TEXT("IA101")) { Fire(TEXT("arrive")); }
			else { EnterNode(); PlaceForNode(); }
		}
		return;
	}
	if (!IsHeroInside() || !Hero.IsValid()) { return; }

	const FVector Local = GetActorTransform().InverseTransformPosition(Hero->GetActorLocation());
	if (bCradleRuns && Cradle)
	{
		CradleX = FMath::Min(3300.f, CradleX + 50.f * DeltaSeconds);
		Cradle->SetRelativeLocation(FVector(CradleX, -800.f, 40.f));
		if (const TWeakObjectPtr<APWPedestrian>* Bo = Named.Find(TEXT("Bo")); Bo && Bo->IsValid())
		{
			(*Bo)->SetActorLocation(GetActorTransform().TransformPosition(FVector(CradleX, -800.f, 60.f + 88.f)));
		}
		// A hero who does nothing: Evi cuts the strap herself before the rollers.
		if (NodeTime > 30.f) { Fire(TEXT("late")); return; }
	}
	if (Node == TEXT("IA111") && Local.X > 9800.f) { Fire(TEXT("cross")); return; }
	if (Node == TEXT("IA201") && FVector::Dist2D(Local, FVector(12800.f, -1300.f, 0.f)) < 800.f) { Fire(TEXT("at:Rain")); return; }
	if ((Node == TEXT("IA205") || Node == TEXT("IA206")) && Local.X > GateX - 1100.f && Local.Y < 7000.f) { Fire(TEXT("at:Gate")); return; }
	if ((Node == TEXT("IA208") || Node == TEXT("IA209")) && bGateOpen && FVector::Dist2D(Local, FVector(TableX, 0.f, 0.f)) < 600.f) { Fire(TEXT("at:Table")); return; }
	const FVector InLume = Local - LumeAt;
	if (Node == TEXT("IA301") && InLume.X > 1500.f && InLume.Y > -6300.f) { Fire(TEXT("at:Gutter")); return; }
	if ((Node == TEXT("IA307") || Node == TEXT("IA308")) && FVector::Dist2D(InLume, FVector(15500.f, 0.f, 0.f)) < 1700.f) { Fire(TEXT("at:Lever")); return; }
	if (bLinesDone && LineTime > 1.2f) { if (Fire(TEXT("auto"))) { return; } }

	if (!CrewEvent.IsNone())
	{
		CrewTime += DeltaSeconds;
		const bool bGone = Crew.IsValid() ? (CrewTime > 2.f && Crew->HasSpawned() && Crew->IsCleared()) : CrewTime > 3.f;
		if (bGone)
		{
			const FName Done = CrewEvent;
			CrewEvent = NAME_None;
			Fire(Done);
			return;
		}
	}
	UpdateRainCase(GetWorld()->GetTimeSeconds());
}
