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
				{ { TEXT("Peli"), TEXT("Whoever you are, could you move your elbow?") }, { TEXT("You"), TEXT("Sorry.") }, { TEXT("Peli"), TEXT("That's better. That's the first bit of sky we've had since lunch.") },
				  { TEXT("Iri"), TEXT("Peli? It's Iri. I brought a witness.") } },
				{ { TEXT("auto"), TEXT("IAEND"), nullptr, nullptr } } },
			{ TEXT("IAEND"), TEXT("The gallery beyond is still being built. Take a lift back to the quay"), { }, { { TEXT("use:Shutter"), nullptr, nullptr, nullptr } } },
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

	const FLinearColor ArkChalk(0.62f, 0.6f, 0.55f), ArkRubber(0.03f, 0.03f, 0.035f), ArkWhite(0.9f, 0.9f, 0.86f), ArkViolet(0.25f, 0.1f, 0.4f);
	const FLinearColor ArkSulfur(1.f, 0.85f, 0.45f), ArkStone(0.015f, 0.015f, 0.02f), ArkBrass(0.55f, 0.4f, 0.12f), ArkOrange(1.f, 0.48f, 0.1f);
}

int32 APWArchive::GetNumNodes() { return Script().Num(); }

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
	const FTransform Here = GetActorTransform();
	Bounds = FBox::BuildAABB(Here.TransformPosition(FVector(8050.f, 0.f, 2500.f)), FVector(8150.f, 3100.f, 2620.f));
	Def.Entry = FVector(520.f, 0.f, 10.f);
	Def.EntryYaw = 0.f;
	Def.AreaSize = FVector::ZeroVector;
	UE_LOG(LogParagonWorld, Display, TEXT("Archive: customs and the gallery bend built, %d things to use, %d people, %d windows"), Props.Num(), People.Num(), Windows.Num());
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
	const float From = 9660.f, Long = 6500.f, Half = 3000.f, High = 5000.f, Mid = From + Long * 0.5f;
	AddBlock(FVector(Mid, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), ArkStone);
	AddBlock(FVector(Mid, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), ArkStone);
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(FVector(Mid, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), ArkStone);
		AddBlock(FVector(From + 60.f, Side * 2730.f, 1600.f), FVector(60.f, 620.f, 3200.f), ArkStone);
	}
	AddBlock(FVector(From + 60.f, 0.f, 4130.f), FVector(60.f, Half * 2.f + 60.f, 1860.f), ArkStone);
	AddBlock(FVector(From + Long, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), ArkStone);
	AddBlock(FVector(From + 1300.f, -650.f, High * 0.5f), FVector(60.f, 4700.f, High), ArkStone);
	Glow(FVector(From + 1266.f, -650.f, 6.f), FVector(6.f, 4500.f, 6.f), ArkBrass * 0.5f);
	AddLamp(FVector(From + 650.f, 1900.f, 500.f), FLinearColor(1.f, 0.8f, 0.6f), 9000.f, 1800.f, false);
	// The hall itself is dim so the cases glow, but not so dim the floor is lost.
	for (int32 i = 0; i < 3; ++i) { AddLamp(FVector(From + 2300.f + i * 1500.f, 600.f, 2600.f), FLinearColor(0.75f, 0.8f, 1.f), 30000.f, 4200.f, false); }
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
		for (int32 i = 0; i < 11; ++i)
		{
			Glow(FVector(From + Long - 36.f, -2650.f + i * 530.f, 420.f + Tier * 600.f), FVector(6.f, 300.f - Tier * 22.f, 190.f - Tier * 14.f), Dusk[(Tier * 3 + i) % 5] * (0.55f - Tier * 0.05f));
		}
		for (int32 i = 0; i < 8; ++i)
		{
			Glow(FVector(11500.f + i * 560.f, -Half + 6.f, 900.f + Tier * 560.f), FVector(300.f - Tier * 22.f, 6.f, 190.f - Tier * 14.f), Dusk[(Tier + i * 2) % 5] * (0.5f - Tier * 0.05f));
		}
	}
	AddPerson(TEXT("Iri "), FVector(CaseX - 620.f, RailY + 160.f, 0.f), -90.f, 7);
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
	const bool bOpen = Id == TEXT("IA111") || Id.StartsWith(TEXT("IA2")) || Id == TEXT("IAEND");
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
	if (Id == TEXT("IA106") || Id == TEXT("IA111") || Id == TEXT("IA205"))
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
		if ((Prop.Id == TEXT("HingeLeft") && bHingeLeft) || (Prop.Id == TEXT("HingeRight") && bHingeRight) || (Prop.Id == TEXT("PanOne") && bPanOne) || (Prop.Id == TEXT("PanTwo") && bPanTwo)) { bWanted = false; }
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
			RefreshProps();
			if (bHingeLeft && bHingeRight && Node == TEXT("IA108")) { StandCrewDown(); return Fire(TEXT("hinges")); }
			if (bPanOne && bPanTwo && Node == TEXT("IA110")) { StandCrewDown(); return Fire(TEXT("pans")); }
			return true;
		}
		if (Exit.Fact) { Facts.Add(FName(*FString::Printf(TEXT("XEN.IA.%s"), Exit.Fact)), Exit.Value); }
		if (Sent.StartsWith(TEXT("clear:")) || Sent == TEXT("hinges") || Sent == TEXT("pans")) { CrewEvent = NAME_None; }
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
			else { EnterNode(); }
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
