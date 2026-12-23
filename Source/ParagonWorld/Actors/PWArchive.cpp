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
			{ TEXT("IA400"), TEXT("Take the garden door beside the Fold Table"),
				{  },
				{ { TEXT("use:GardenDoor"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA401"), TEXT("Meet Nesh at the boot wash and compare the atmosphere bands"),
				{ { TEXT("Nesh"), TEXT("Close that. Please.") }, { TEXT("You"), TEXT("The meter says breathable.") }, { TEXT("Nesh"), TEXT("Put your name next to it. Now put hers.") } },
				{ { TEXT("use:Bands"), TEXT("IA402"), nullptr, nullptr } } },
			{ TEXT("IA402"), TEXT("Follow the ripples past the fern bridge to the moving island"),
				{ { TEXT("Nesh"), TEXT("We lost the coast. Something that ate the coast survived.") }, { TEXT("You"), TEXT("Can we ask it for some?") }, { TEXT("Nesh"), TEXT("You'll have to wait for it to finish chewing.") } },
				{ { TEXT("at:Calf"), TEXT("IA403"), nullptr, nullptr } } },
			{ TEXT("IA403"), TEXT("A calf is tugging at a torn feed bag. Choose how to bring the herd around"),
				{ { TEXT("Nesh"), TEXT("She follows the smell of water. We can bring the water here or walk her to it.") }, { TEXT("You"), TEXT("Will the big one follow?") }, { TEXT("Nesh"), TEXT("Everybody follows that one.") } },
				{ { TEXT("use:Walk"), TEXT("IA404"), TEXT("garden"), TEXT("Walk") }, { TEXT("use:Pool"), TEXT("IA405"), TEXT("garden"), TEXT("Pool") } } },
			{ TEXT("IA404"), TEXT("Lead the calf: wait for her in each patch of shade, one after another"),
				{ { TEXT("Nesh"), TEXT("Put the bag down. Now try looking bored.") }, { TEXT("You"), TEXT("Is it working?") }, { TEXT("Nesh"), TEXT("On me, yes.") } },
				{ { TEXT("use:Shade"), nullptr, nullptr, nullptr }, { TEXT("calf"), TEXT("IA406"), nullptr, nullptr } } },
			{ TEXT("IA405"), TEXT("Fill the public trough: show the permit at the service stand, or see the sluice crew off"),
				{ { TEXT("Nesh"), TEXT("Leave the shallow lip dry.") }, { TEXT("You"), TEXT("For the calf?") }, { TEXT("Nesh"), TEXT("For the things that come out of the calf.") } },
				{ { TEXT("use:Permit"), nullptr, nullptr, nullptr }, { TEXT("herd"), TEXT("IA406"), nullptr, nullptr }, { TEXT("clear:Sluice"), TEXT("IA406"), nullptr, nullptr } } },
			{ TEXT("IA406"), TEXT("Catch the first seed"),
				{ { TEXT("Annunciator"), TEXT("Invasive growth in the extinction collection.") }, { TEXT("Nesh"), TEXT("First time it's grown here in fifty years.") }, { TEXT("You"), TEXT("Stand clear of the rack.") } },
				{ { TEXT("auto"), TEXT("IA407"), nullptr, nullptr } } },
			{ TEXT("IA407"), TEXT("Stall the pruning frame: open both sluices, or beat the Orchard Warden"),
				{ { TEXT("Nesh"), TEXT("Both roots have to stay wet. The wheels don't.") }, { TEXT("You"), TEXT("How long have I got?") }, { TEXT("Nesh"), TEXT("Until my boots fill up.") } },
				{ { TEXT("use:SluiceOne"), nullptr, nullptr, nullptr }, { TEXT("use:SluiceTwo"), nullptr, nullptr, nullptr }, { TEXT("drives"), TEXT("IA408"), nullptr, nullptr }, { TEXT("clear:Warden"), TEXT("IA408"), nullptr, nullptr } } },
			{ TEXT("IA408"), TEXT("The receiving bed is growing. Take the wheeled receiver to records"),
				{ { TEXT("Nesh"), TEXT("Good. Put the same leaf back in.") }, { TEXT("You"), TEXT("It's opening.") }, { TEXT("Nesh"), TEXT("Now we can ask her if she wants to come.") } },
				{ { TEXT("use:Receiver"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA501"), TEXT("Enter acquisitions"),
				{ { TEXT("Ossel"), TEXT("I've had three more people ask if you've got it working.") }, { TEXT("You"), TEXT("We've got air. We need an address.") }, { TEXT("Ossel"), TEXT("Take mine for the return test. I want my own name on this.") } },
				{ { TEXT("auto"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA502"), TEXT("Bo waves you through the hearing entrance. Walk on to the mock street"),
				{ { TEXT("Bo"), TEXT("I found the carbon under the tray. It's made two copies of you.") }, { TEXT("You"), TEXT("Do I owe you twice?") }, { TEXT("Bo"), TEXT("Give me one reason to go home early.") } },
				{ { TEXT("at:Street"), TEXT("IA504"), nullptr, nullptr } } },
			{ TEXT("IA503"), TEXT("Open the audit aisle: release the hinge, send the appeal through the hatch, or beat the crew"),
				{ { TEXT("Iri"), TEXT("The shelf turns. Wait until you see the red string.") }, { TEXT("You"), TEXT("There's writing on the back.") }, { TEXT("Iri"), TEXT("That's the part we keep.") } },
				{ { TEXT("use:Hinge5"), nullptr, nullptr, nullptr }, { TEXT("use:Hatch"), nullptr, nullptr, nullptr }, { TEXT("clear:Audit"), nullptr, nullptr, nullptr }, { TEXT("at:Street"), TEXT("IA504"), nullptr, nullptr } } },
			{ TEXT("IA504"), TEXT("Walk the mock street. Inspect the record, or ask Kett An for a reading"),
				{ { TEXT("You"), TEXT("I know that name.") }, { TEXT("Ossel"), TEXT("There should be a ramp there. Della sent us pictures of the ramp.") }, { TEXT("Annunciator"), TEXT("Proposed receiving district. Earth. Current occupancy, zero.") } },
				{ { TEXT("use:Record"), TEXT("IA505"), nullptr, nullptr }, { TEXT("use:Kett"), TEXT("IA506"), nullptr, nullptr } } },
			{ TEXT("IA505"), TEXT("Mark the empty signature box"),
				{ { TEXT("You"), TEXT("Forty-six beds went on a supply request. Who put a planet on it?") }, { TEXT("Iri"), TEXT("The copy desk. It fills in the gaps from the next address down.") } },
				{ { TEXT("use:Box"), TEXT("IA507"), nullptr, nullptr } } },
			{ TEXT("IA506"), TEXT("Mark the empty signature box"),
				{ { TEXT("Kett An"), TEXT("Your hospital offered forty-six bed fittings. My office drew the street around the delivery address.") }, { TEXT("You"), TEXT("Who asked for the street?") }, { TEXT("Kett An"), TEXT("Nobody. It is an estimate. Look at the signature box.") } },
				{ { TEXT("use:Box"), TEXT("IA507"), nullptr, nullptr } } },
			{ TEXT("IA507"), TEXT("Put the objection on record at the hearing desk. Neither way accepts the relocation"),
				{ { TEXT("Ossel"), TEXT("I signed for a way off a mountain. You show me where that gives you my neighbor's house.") }, { TEXT("Kett An"), TEXT("The cities that called us too late also had careful forms.") }, { TEXT("You"), TEXT("Then you know how much time a blank one can cost.") } },
				{ { TEXT("use:Notice"), TEXT("IA508"), TEXT("earth"), TEXT("Notice") }, { TEXT("use:Hold"), TEXT("IA509"), TEXT("earth"), TEXT("Hold") } } },
			{ TEXT("IA508"), TEXT("The hearing shutter is open"),
				{ { TEXT("Iri"), TEXT("They're queuing.") }, { TEXT("You"), TEXT("How many complaints?") }, { TEXT("Iri"), TEXT("One. The others want to sign it.") } },
				{ { TEXT("auto"), TEXT("IA510"), nullptr, nullptr } } },
			{ TEXT("IA509"), TEXT("The hold is lodged"),
				{ { TEXT("Bo"), TEXT("You get the stub. We get the headache.") }, { TEXT("You"), TEXT("Where do I take it?") }, { TEXT("Bo"), TEXT("Anywhere. That's the point of you having it.") } },
				{ { TEXT("auto"), TEXT("IA510"), nullptr, nullptr } } },
			{ TEXT("IA510"), TEXT("Ada has answered. Follow the inspection lock down"),
				{ { TEXT("Tavi"), TEXT("Ada says she'd like to see the garden. She'd also like to be back before they shut the bakery.") }, { TEXT("Ossel"), TEXT("You've got a volunteer for the first return.") }, { TEXT("Kett An"), TEXT("Bring an empty bed first. I will meet you downstairs.") } },
				{ { TEXT("use:Lock"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA601"), TEXT("Dock the empty bed: place the plan in the jaws"),
				{ { TEXT("Kett An"), TEXT("They always bind on the left.") }, { TEXT("You"), TEXT("You move many of these yourself?") }, { TEXT("Kett An"), TEXT("The last hundred yards. People like to know who will be there at the other end.") } },
				{ { TEXT("use:Jaws"), TEXT("IA602"), nullptr, nullptr } } },
			{ TEXT("IA602"), TEXT("Hear the safety objection, and answer it"),
				{ { TEXT("Kett An"), TEXT("I once opened a door on a coast where the water had gone. The families could see their houses. The first man stepped through.") }, { TEXT("Kett An"), TEXT("We got the door shut. His daughter still writes to me.") }, { TEXT("You"), TEXT("What does she ask for?") }, { TEXT("Kett An"), TEXT("The key.") } },
				{ { TEXT("use:Witness"), TEXT("IA603"), nullptr, nullptr }, { TEXT("use:Failed"), TEXT("IA604"), nullptr, nullptr } } },
			{ TEXT("IA603"), TEXT("The witness is seated. Begin the test"),
				{ { TEXT("Iri"), TEXT("The witness can see both sides now.") }, { TEXT("Kett An"), TEXT("Then let them see what happens when one side loses pressure.") } },
				{ { TEXT("use:Begin"), TEXT("IA605"), nullptr, nullptr } } },
			{ TEXT("IA604"), TEXT("The failed test has been shown. Begin the test"),
				{ { TEXT("You"), TEXT("Can the person in the bed stop that?") }, { TEXT("Kett An"), TEXT("The keeper stops it.") }, { TEXT("You"), TEXT("Move over.") } },
				{ { TEXT("use:Begin"), TEXT("IA605"), nullptr, nullptr } } },
			{ TEXT("IA605"), TEXT("Break the perimeter claim: pull both pins to unlock the jaws, or bring the frame down"),
				{ { TEXT("Kett An"), TEXT("Clear the runners. Bring the frame down.") }, { TEXT("Evi"), TEXT("[Radio] Pins first. The hammer weighs more than this street.") } },
				{ { TEXT("use:PinOne"), nullptr, nullptr, nullptr }, { TEXT("use:PinTwo"), nullptr, nullptr, nullptr }, { TEXT("jaws"), TEXT("IA606"), nullptr, nullptr }, { TEXT("clear:Frame"), TEXT("IA608"), nullptr, nullptr } } },
			{ TEXT("IA606"), TEXT("Equalize both ends: put the culture under the receiver and make a deliberate safe stop"),
				{ { TEXT("Nesh"), TEXT("The leaf's curling at the edge.") }, { TEXT("Ossel"), TEXT("Stop the bed.") }, { TEXT("You"), TEXT("Stopped. Who did that?") }, { TEXT("Ossel"), TEXT("I did. From here.") } },
				{ { TEXT("use:Culture"), nullptr, nullptr, nullptr }, { TEXT("use:Release6"), nullptr, nullptr, nullptr }, { TEXT("gauges"), TEXT("IA607"), nullptr, nullptr }, { TEXT("clear:Frame"), TEXT("IA608"), nullptr, nullptr } } },
			{ TEXT("IA607"), TEXT("Give Ada the handle: step out of the operator square"),
				{ { TEXT("Annunciator"), TEXT("Keeper acknowledgment required.") }, { TEXT("Kett An"), TEXT("If I take my hand away, what keeps that door shut?") }, { TEXT("Tavi"), TEXT("Ada does.") } },
				{ { TEXT("use:Yield"), TEXT("IA608"), nullptr, nullptr }, { TEXT("clear:Frame"), TEXT("IA608"), nullptr, nullptr } } },
			{ TEXT("IA608"), TEXT("Wait for the passenger. Close the blind, or let the attendant close it"),
				{ { TEXT("Tavi"), TEXT("She says you can all stop watching now.") }, { TEXT("You"), TEXT("Does she want another minute?") }, { TEXT("Tavi"), TEXT("She wants to know if she can bring a cutting through.") }, { TEXT("Nesh"), TEXT("She's already got three in her pocket.") } },
				{ { TEXT("use:Blind"), TEXT("IA609"), TEXT("privacy"), TEXT("true") }, { TEXT("use:Attendant"), TEXT("IA609"), TEXT("privacy"), TEXT("false") } } },
			{ TEXT("IA609"), TEXT("Decide who keeps the demonstration rig"),
				{ { TEXT("Kett An"), TEXT("Your witness has gone home.") }, { TEXT("You"), TEXT("She knows the way.") }, { TEXT("Ossel"), TEXT("Leave the practice gear somewhere people can reach it.") } },
				{ { TEXT("use:DemoSchool"), TEXT("IA610"), TEXT("demo"), TEXT("School") }, { TEXT("use:DemoDock"), TEXT("IA611"), TEXT("demo"), TEXT("Dock") } } },
			{ TEXT("IA610"), TEXT("The school has the rig. Take the portable release"),
				{ { TEXT("Tavi"), TEXT("What grade did you give them?") }, { TEXT("You"), TEXT("It needs a better wheel.") }, { TEXT("Tavi"), TEXT("Good. They get terribly smug.") } },
				{ { TEXT("use:Release"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA611"), TEXT("The dock has the rig. Take the portable release"),
				{ { TEXT("Bo"), TEXT("What do I call it on the form?") }, { TEXT("You"), TEXT("A way home.") }, { TEXT("Bo"), TEXT("That box is only four letters long.") }, { TEXT("You"), TEXT("Door.") } },
				{ { TEXT("use:Release"), nullptr, nullptr, nullptr } } },
			{ TEXT("IA612"), TEXT("Declare the return cargo"),
				{ { TEXT("Annunciator"), TEXT("Please declare all living articles.") }, { TEXT("Bo"), TEXT("Whenever you're ready.") }, { TEXT("Siv"), TEXT("[Radio] Did it open?") }, { TEXT("You"), TEXT("From the inside.") }, { TEXT("Siv"), TEXT("Good. Bring it down. I need you to listen to something.") } },
				{ { TEXT("auto"), TEXT("IADONE"), nullptr, nullptr } } },
			{ TEXT("IADONE"), TEXT("The release is yours, and the Archive stays open to you. Take the lift down to the quay"),
				{  },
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
	// The garden, acquisitions and the transfer engine: three more rooms, on the other side.
	const FVector GardenAt(0.f, -11000.f, 0.f), AcqAt(15000.f, -11000.f, 0.f), EngineAt(0.f, -21500.f, 0.f);

	const FLinearColor ArkChalk(0.62f, 0.6f, 0.55f), ArkRubber(0.03f, 0.03f, 0.035f), ArkWhite(0.9f, 0.9f, 0.86f), ArkViolet(0.25f, 0.1f, 0.4f);
	const FLinearColor ArkSulfur(1.f, 0.85f, 0.45f), ArkStone(0.015f, 0.015f, 0.02f), ArkBrass(0.55f, 0.4f, 0.12f), ArkOrange(1.f, 0.48f, 0.1f);
}

int32 APWArchive::GetNumNodes() { return Script().Num(); }

FVector APWArchive::GetLumeCorner() { return LumeAt; }
FVector APWArchive::GetGardenCorner() { return GardenAt; }
FVector APWArchive::GetAcquisitionsCorner() { return AcqAt; }
FVector APWArchive::GetEngineCorner() { return EngineAt; }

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
	if (Crew.IsValid()) { StandCrewDown(); }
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
	DressCustoms();
	DressGallery();
	BuildLume();
	DressLume();
	BuildGarden();
	BuildAcquisitions();
	BuildEngine();
	DressAcquisitions();
	DressStory();
	DressEngine();
	const FTransform Here = GetActorTransform();
	Bounds = FBox::BuildAABB(Here.TransformPosition(FVector(13450.f, -2780.f, 3350.f)), FVector(13550.f, 23200.f, 3520.f));
	Def.Entry = FVector(520.f, 0.f, 10.f);
	Def.EntryYaw = 0.f;
	Def.AreaSize = FVector::ZeroVector;
	UE_LOG(LogParagonWorld, Display, TEXT("Archive: all six rooms built, %d pieces of dressing, %d things to use, %d people, %d windows"), Dressed, Props.Num(), People.Num(), Windows.Num());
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

void APWArchive::BuildGarden()
{
	// R4, the Extinction Garden: a boot wash, a fern bridge, a nursery under glass, and a pool with an island in it
	// that turns out to be an animal.
	const FVector O = GardenAt;
	const float Long = 14200.f, Half = 4800.f, High = 4600.f;
	const FLinearColor Soil(0.05f, 0.045f, 0.03f), Leaf(0.02f, 0.04f, 0.03f), Water(0.02f, 0.07f, 0.12f), Hide(0.06f, 0.09f, 0.06f), Wood(0.14f, 0.09f, 0.05f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Soil);
	AddBlock(O + FVector(Long * 0.5f, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Leaf);
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(Long * 0.5f, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), Leaf); }
	AddBlock(O + FVector(-30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Leaf);
	AddBlock(O + FVector(Long + 30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Leaf);
	Glow(O + FVector(Long * 0.5f, 0.f, High - 30.f), FVector(Long * 0.9f, Half * 1.7f, 6.f), FLinearColor(0.5f, 0.9f, 0.6f) * 0.1f);
	for (int32 i = 0; i < 7; ++i) { AddLamp(O + FVector(1200.f + i * 2000.f, (i % 2 ? 1400.f : -1300.f), 2800.f), FLinearColor(0.85f, 1.f, 0.85f), 150000.f, 6000.f, i % 3 == 1); }

	// The way in from the gallery, and the boot wash.
	Glow(FVector(TableX - 600.f, 4190.f, 300.f), FVector(500.f, 8.f, 600.f), FLinearColor(0.3f, 0.9f, 0.5f) * 0.6f);
	AddProp(TEXT("GardenDoor"), TEXT("use:GardenDoor"), TEXT("[E] Go through the garden door"), FVector(TableX - 600.f, 3800.f, 0.f));
	AddBlock(O + FVector(600.f, 0.f, 6.f), FVector(800.f, 800.f, 12.f), ArkWhite * 0.5f);
	AddBlock(O + FVector(900.f, -1000.f, 25.f), FVector(600.f, 300.f, 50.f), ArkStone * 4.f);
	Glow(O + FVector(900.f, -1000.f, 52.f), FVector(560.f, 260.f, 3.f), Water * 0.4f);
	AddBlock(O + FVector(1300.f, 800.f, 45.f), FVector(120.f, 120.f, 90.f), ArkStone * 4.f);
	Glow(O + FVector(1300.f, 800.f, 150.f), FVector(80.f, 80.f, 120.f), FLinearColor(0.6f, 1.f, 0.7f) * 0.35f);
	AddProp(TEXT("Bands"), TEXT("use:Bands"), TEXT("[E] Compare the atmosphere bands"), O + FVector(1300.f, 550.f, 0.f));
	AddProp(TEXT("LiftGarden"), TEXT("use:Lift"), TEXT("[E] Take the service trunk back to the quay"), O + FVector(500.f, -500.f, 0.f), true);
	AddPerson(TEXT("Nesh"), O + FVector(1150.f, 1050.f, 0.f), 180.f, 6);

	// What grows. (Plants from the packs when they are there; without them the garden is soil and glass.)
	static const TCHAR* Plants[] = { TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_02.SM_Plant_02"), TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_05.SM_Plant_05"),
		TEXT("/Game/Tropcial_Island_Biome/Meshes/Plants/SM_Plant_03.SM_Plant_03"), TEXT("/Game/Abandonned_Brutalist/Meshes/Grass/SM_plant_ground.SM_plant_ground") };
	FRandomStream Seed(11);
	for (int32 i = 0; i < 110; ++i)
	{
		const FVector At(Seed.FRandRange(300.f, Long - 300.f), Seed.FRandRange(-Half + 200.f, Half - 200.f), 0.f);
		// (Not on the pad, the path up the middle or the pool.)
		if (FMath::Abs(At.Y) < 500.f || At.X < 1700.f || (At.X > 8400.f && At.X < 12800.f && FMath::Abs(At.Y) < 2900.f)) { continue; }
		if (UStaticMeshComponent* Plant = AddPiece(Plants[i % 4], O + At, Seed.FRandRange(0.f, 360.f), Seed.FRandRange(0.9f, 2.f)))
		{
			Plant->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Plant->SetCanEverAffectNavigation(false);
		}
	}
	for (int32 i = 0; i < 12; ++i)
	{
		if (UStaticMeshComponent* Tree = AddPiece(TEXT("/Game/Tropcial_Island_Biome/Meshes/Tree/SM_palm_tree_03.SM_palm_tree_03"), O + FVector(1200.f + i * 1100.f, (i % 2 ? 1.f : -1.f) * Seed.FRandRange(3600.f, 4400.f), 0.f), i * 61.f, Seed.FRandRange(0.8f, 1.2f)))
		{
			Tree->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Tree->SetCanEverAffectNavigation(false);
		}
	}

	// The channel and the covered fern bridge.
	Glow(O + FVector(3600.f, 0.f, 3.f), FVector(600.f, Half * 2.f - 200.f, 4.f), Water * 0.3f);
	AddBlock(O + FVector(3600.f, 1500.f, 16.f), FVector(1000.f, 700.f, 32.f), Wood);
	AddBlock(O + FVector(3600.f, 1500.f, 420.f), FVector(1000.f, 780.f, 30.f), Wood)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (const float Sx : { -1.f, 1.f }) { for (const float Sy : { -1.f, 1.f }) { AddBlock(O + FVector(3600.f + Sx * 470.f, 1500.f + Sy * 360.f, 210.f), FVector(30.f, 30.f, 420.f), Wood); } }

	// The calf and her torn feed bag; the two ways of bringing the herd round.
	CalfAt = CalfTarget = FVector(5200.f, 900.f, 45.f);
	Calf = AddBlock(O + CalfAt, FVector(150.f, 90.f, 90.f), Hide * 1.6f);
	if (Calf) { Calf->SetCollisionEnabled(ECollisionEnabled::NoCollision); Calf->SetCanEverAffectNavigation(false); }
	AddBlock(O + FVector(5080.f, 760.f, 12.f), FVector(60.f, 40.f, 24.f), ArkSulfur * 0.4f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AddProp(TEXT("Walk"), TEXT("use:Walk"), TEXT("[E] \"I'll take her over the bridge.\" (The covered bridge becomes a nursery walkway)"), O + FVector(4950.f, 300.f, 0.f));
	AddProp(TEXT("Pool"), TEXT("use:Pool"), TEXT("[E] \"Open the old trough.\" (The flooded path blooms round a public trough)"), O + FVector(5450.f, 300.f, 0.f));
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector Shade(6000.f + i * 1400.f, 1500.f, 0.f);
		AddBlock(O + Shade + FVector(0.f, 330.f, 190.f), FVector(24.f, 24.f, 380.f), Wood);
		AddBlock(O + Shade + FVector(0.f, 0.f, 380.f), FVector(700.f, 700.f, 20.f), Leaf * 2.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		AddProp(FName(*FString::Printf(TEXT("Shade%d"), i + 1)), *FString::Printf(TEXT("use:Shade%d"), i + 1), TEXT("[E] Wait in the shade for the calf to catch up"), O + Shade);
	}
	AddBlock(O + FVector(6500.f, -2500.f, 30.f), FVector(900.f, 300.f, 60.f), ArkStone * 4.f);
	AddBlock(O + FVector(6000.f, -1700.f, 55.f), FVector(80.f, 80.f, 110.f), ArkBrass);
	AddProp(TEXT("Permit"), TEXT("use:Permit"), TEXT("[E] Show the habitat permit at the service stand"), O + FVector(6000.f, -1950.f, 0.f));

	// The pressure nursery, the seed rack and its two sluices.
	for (int32 i = 0; i < 6; ++i)
	{
		const FVector Bell(7300.f + (i % 3) * 420.f, -500.f + (i / 3) * 520.f, 0.f);
		AddBlock(O + Bell + FVector(0.f, 0.f, 20.f), FVector(200.f, 200.f, 40.f), ArkStone * 4.f);
		Glow(O + Bell + FVector(0.f, 0.f, 140.f), FVector(160.f, 160.f, 200.f), FLinearColor(0.6f, 1.f, 0.7f) * 0.3f);
	}
	AddBlock(O + FVector(8250.f, 900.f, 150.f), FVector(120.f, 700.f, 300.f), FLinearColor(0.25f, 0.08f, 0.03f));
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(8200.f, Side * 2000.f, 60.f), FVector(60.f, 300.f, 120.f), ArkBrass); }
	AddProp(TEXT("SluiceOne"), TEXT("use:SluiceOne"), TEXT("[E] Open the left sluice: keep the root wet"), O + FVector(8200.f, -1750.f, 0.f));
	AddProp(TEXT("SluiceTwo"), TEXT("use:SluiceTwo"), TEXT("[E] Open the right sluice: keep the root wet"), O + FVector(8200.f, 1750.f, 0.f));
	AddPerson(TEXT("Nesh "), O + FVector(8900.f, 1200.f, 0.f), 180.f, 6);

	// The pool, and the island that stands up.
	Glow(O + FVector(10600.f, 0.f, 3.f), FVector(4200.f, 5600.f, 4.f), Water * 0.25f);
	auto Part = [this](UStaticMeshComponent* Piece)
	{
		if (!Piece) { return; }
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		IslandParts.Add(Piece);
		IslandBase.Add(Piece->GetRelativeLocation());
	};
	Part(AddBlock(O + FVector(10600.f, 0.f, -330.f), FVector(2400.f, 1500.f, 700.f), Hide));
	Part(AddBlock(O + FVector(11900.f, 0.f, -380.f), FVector(700.f, 500.f, 500.f), Hide));
	for (int32 i = 0; i < 6; ++i)
	{
		UStaticMeshComponent* Plate = AddBlock(O + FVector(9800.f + i * 330.f, 0.f, 80.f), FVector(60.f, 520.f - FMath::Abs(i - 2.5f) * 80.f, 360.f - FMath::Abs(i - 2.5f) * 60.f), Hide * 1.8f);
		if (Plate) { Plate->SetRelativeRotation(FRotator(-14.f, 0.f, 0.f)); }
		Part(Plate);
	}
	Part(AddBlock(O + FVector(10300.f, 380.f, 330.f), FVector(60.f, 60.f, 640.f), Wood));
	Part(AddPiece(TEXT("/Game/Tropcial_Island_Biome/Meshes/Tree/SM_palm_tree_01.SM_palm_tree_01"), O + FVector(10300.f, 380.f, 20.f), 40.f, 0.8f));

	// The departure bench and the wheeled receiver.
	AddBlock(O + FVector(13100.f, -400.f, 25.f), FVector(400.f, 120.f, 50.f), Wood);
	AddBlock(O + FVector(13100.f, 200.f, 50.f), FVector(200.f, 90.f, 70.f), ArkWhite);
	AddProp(TEXT("Receiver"), TEXT("use:Receiver"), TEXT("[E] Take the wheeled receiver to records"), O + FVector(13100.f, 450.f, 0.f));
}

void APWArchive::BuildAcquisitions()
{
	// R5: a sterile corridor that narrows, a shutter, and behind it a street that somebody drew from a delivery address.
	const FVector O = AcqAt;
	const float Long = 11600.f, Half = 2900.f, High = 3000.f;
	const FLinearColor Clean(0.5f, 0.5f, 0.52f), Tar(0.03f, 0.03f, 0.032f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Clean * 0.5f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Clean * 0.3f);
	for (const float Side : { -1.f, 1.f })
	{
		AddBlock(O + FVector(Long * 0.5f, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), Clean * 0.3f);
		// The corridor: the walls close in to 14 m.
		AddBlock(O + FVector(1300.f, Side * 1800.f, High * 0.5f), FVector(2600.f, 2200.f, High), Clean);
		AddBlock(O + FVector(2700.f, Side * (350.f + (Half - 350.f) * 0.5f), High * 0.5f), FVector(60.f, Half - 350.f, High), Clean * 0.6f);
	}
	AddBlock(O + FVector(-30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Clean * 0.3f);
	AddBlock(O + FVector(Long + 30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Clean * 0.3f);
	AddBlock(O + FVector(2700.f, 0.f, (450.f + High) * 0.5f), FVector(60.f, 700.f, High - 450.f), Clean * 0.6f);
	Shutter5 = AddBlock(O + FVector(2700.f, 0.f, 225.f), FVector(40.f, 700.f, 450.f), FLinearColor(0.35f, 0.05f, 0.04f));
	for (int32 i = 0; i < 3; ++i) { AddLamp(O + FVector(500.f + i * 900.f, 0.f, 2400.f), FLinearColor(0.85f, 0.92f, 1.f), 40000.f, 2600.f, false); }
	// A blank window with the wrong kerb in it.
	Glow(O + FVector(1500.f, -696.f, 170.f), FVector(500.f, 6.f, 160.f), FLinearColor(0.3f, 0.35f, 0.45f) * 0.5f);
	AddBlock(O + FVector(300.f, -450.f, 6.f), FVector(300.f, 300.f, 12.f), ArkWhite * 0.5f);
	AddProp(TEXT("LiftRecords"), TEXT("use:Lift"), TEXT("[E] Take the records lift back to the quay"), O + FVector(300.f, -450.f, 0.f), true);
	AddProp(TEXT("Hinge5"), TEXT("use:Hinge5"), TEXT("[E] Release the opposite hinge (the red string is showing)"), O + FVector(2350.f, -480.f, 0.f));
	AddProp(TEXT("Hatch"), TEXT("use:Hatch"), TEXT("[E] Send Iri's appeal through the lower hatch"), O + FVector(2350.f, 480.f, 0.f));
	Glow(O + FVector(2660.f, -480.f, 200.f), FVector(4.f, 4.f, 260.f), FLinearColor(1.f, 0.1f, 0.08f));
	AddPerson(TEXT("Bo "), O + FVector(1900.f, 520.f, 0.f), 180.f, 4);
	AddPerson(TEXT("Iri  "), O + FVector(1900.f, -520.f, 0.f), 180.f, 7);

	// The plan room, on the left.
	AddBlock(O + FVector(3500.f, -1900.f, 45.f), FVector(700.f, 450.f, 90.f), Clean * 0.5f);
	Glow(O + FVector(3500.f, -1900.f, 92.f), FVector(600.f, 380.f, 3.f), FLinearColor(0.2f, 0.4f, 0.9f) * 0.5f);
	AddLamp(O + FVector(3500.f, -1700.f, 500.f), FLinearColor(0.6f, 0.75f, 1.f), 9000.f, 1500.f, false);

	// The mock street: tar, a kerb too high for an ambulance, a hospital front with nobody in it, one shoe print over and over.
	AddBlock(O + FVector(5900.f, 0.f, 2.f), FVector(1900.f, Half * 2.f - 200.f, 4.f), Tar);
	AddBlock(O + FVector(6900.f, 0.f, 20.f), FVector(110.f, Half * 2.f - 200.f, 40.f), Clean * 0.7f);
	AddBlock(O + FVector(5900.f, -2750.f, 1100.f), FVector(2600.f, 200.f, 2200.f), Clean * 0.25f);
	Glow(O + FVector(5900.f, -2640.f, 1500.f), FVector(1500.f, 8.f, 240.f), FLinearColor(0.7f, 1.f, 0.85f) * 0.8f);
	for (int32 i = 0; i < 3; ++i) { Glow(O + FVector(5300.f + i * 600.f, -2640.f, 700.f), FVector(360.f, 8.f, 420.f), FLinearColor(0.9f, 0.95f, 1.f) * 0.25f); }
	Glow(O + FVector(5900.f, -1500.f, 6.f), FVector(1200.f, 10.f, 4.f), ArkSulfur * 0.6f);
	for (const float Sx : { -1.f, 1.f }) { Glow(O + FVector(5900.f + Sx * 600.f, -2050.f, 6.f), FVector(10.f, 1100.f, 4.f), ArkSulfur * 0.6f); }
	for (int32 i = 0; i < 7; ++i) { AddBlock(O + FVector(5200.f + i * 230.f, 700.f + (i % 2) * 60.f, 5.f), FVector(28.f, 11.f, 2.f), Tar * 0.3f)->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	AddLamp(O + FVector(5900.f, -600.f, 1800.f), FLinearColor(0.7f, 0.8f, 1.f), 60000.f, 4200.f, true);
	for (int32 i = 0; i < 4; ++i) { AddLamp(O + FVector(4200.f + i * 2100.f, 900.f, 2300.f), FLinearColor(0.8f, 0.86f, 1.f), 45000.f, 4200.f, false); }
	AddProp(TEXT("Record"), TEXT("use:Record"), TEXT("[E] Inspect the record under the sign: SAINT MERCY GENERAL"), O + FVector(5900.f, -2200.f, 0.f));
	AddProp(TEXT("Kett"), TEXT("use:Kett"), TEXT("[E] Ask Kett An for a reading"), O + FVector(6300.f, 1300.f, 0.f));
	AddPerson(TEXT("Kett An"), O + FVector(6500.f, 1650.f, 0.f), -90.f, 3);

	// The signature box, the hearing desk and the inspection lock.
	AddBlock(O + FVector(7900.f, 0.f, 50.f), FVector(160.f, 220.f, 100.f), Clean * 0.5f);
	Glow(O + FVector(7900.f, 0.f, 104.f), FVector(110.f, 160.f, 3.f), ArkWhite);
	AddProp(TEXT("Box"), TEXT("use:Box"), TEXT("[E] Mark the empty signature box"), O + FVector(7650.f, 0.f, 0.f));
	AddBlock(O + FVector(9300.f, 0.f, 50.f), FVector(240.f, 2000.f, 100.f), Clean * 0.5f);
	for (int32 i = 0; i < 2; ++i) { AddLamp(O + FVector(9000.f, -700.f + i * 1400.f, 700.f), FLinearColor(1.f, 0.9f, 0.75f), 12000.f, 1800.f, false); }
	AddProp(TEXT("Notice"), TEXT("use:Notice"), TEXT("[E] \"Post the unsigned order for review.\" (A public notice with no names on it)"), O + FVector(9000.f, -700.f, 0.f));
	AddProp(TEXT("Hold"), TEXT("use:Hold"), TEXT("[E] \"Freeze the reservation under seal.\" (The evidence is kept, sealed)"), O + FVector(9000.f, 700.f, 0.f));
	Glow(O + FVector(Long - 6.f, 0.f, 300.f), FVector(8.f, 500.f, 600.f), FLinearColor(0.6f, 0.75f, 1.f) * 0.5f);
	AddProp(TEXT("Lock"), TEXT("use:Lock"), TEXT("[E] Follow the inspection lock down to the transfer engine"), O + FVector(10900.f, 0.f, 0.f));
}

void APWArchive::BuildEngine()
{
	// R6, the transfer engine: one full-size bed, a ring 54 m across with four clamp arms, and the way out.
	const FVector O = EngineAt;
	const float Long = 10400.f, Half = 4400.f, High = 4800.f, RingX = 5400.f, Ring = 2700.f;
	const FLinearColor Steel(0.03f, 0.035f, 0.045f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, -30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Steel * 2.f);
	AddBlock(O + FVector(Long * 0.5f, 0.f, High + 30.f), FVector(Long, Half * 2.f + 60.f, 60.f), Steel);
	for (const float Side : { -1.f, 1.f }) { AddBlock(O + FVector(Long * 0.5f, Side * (Half + 30.f), High * 0.5f), FVector(Long, 60.f, High), Steel); }
	AddBlock(O + FVector(-30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Steel);
	AddBlock(O + FVector(Long + 30.f, 0.f, High * 0.5f), FVector(60.f, Half * 2.f + 60.f, High), Steel);
	for (int32 i = 0; i < 6; ++i) { AddLamp(O + FVector(1200.f + (i / 2) * 3800.f, (i % 2 ? 2200.f : -2200.f), 3000.f), FLinearColor(0.8f, 0.88f, 1.f), 150000.f, 6000.f, i == 2); }
	AddLamp(O + FVector(RingX, 0.f, 1500.f), ArkSulfur, 60000.f, 4200.f, false);

	AddBlock(O + FVector(500.f, -900.f, 6.f), FVector(360.f, 360.f, 12.f), ArkWhite * 0.5f);
	AddProp(TEXT("LiftEngine"), TEXT("use:Lift"), TEXT("[E] Take the exit lift back to the quay"), O + FVector(500.f, -900.f, 0.f), true);
	AddBlock(O + FVector(1600.f, 0.f, 50.f), FVector(220.f, 100.f, 60.f), ArkWhite);
	AddBlock(O + FVector(1900.f, 0.f, 110.f), FVector(160.f, 260.f, 220.f), ArkBrass * 0.6f);
	AddProp(TEXT("Jaws"), TEXT("use:Jaws"), TEXT("[E] Place the plan in the jaws"), O + FVector(1600.f, 420.f, 0.f));
	AddPerson(TEXT("Kett An "), O + FVector(2100.f, -520.f, 0.f), 180.f, 3);
	// The evacuation bell with the crack in it, and the two ways of answering him.
	AddBlock(O + FVector(3000.f, 0.f, 260.f), FVector(160.f, 160.f, 200.f), ArkBrass);
	AddProp(TEXT("Witness"), TEXT("use:Witness"), TEXT("[E] \"Bring a witness to the rail.\""), O + FVector(3000.f, -1500.f, 0.f));
	AddProp(TEXT("Failed"), TEXT("use:Failed"), TEXT("[E] \"Let me see the failed test.\""), O + FVector(3000.f, 1500.f, 0.f));
	AddBlock(O + FVector(3200.f, -1900.f, 60.f), FVector(200.f, 600.f, 120.f), ArkBrass * 0.5f);
	Glow(O + FVector(3200.f, 1900.f, 200.f), FVector(300.f, 300.f, 400.f), FLinearColor(0.6f, 0.75f, 1.f) * 0.2f);
	AddPerson(TEXT("Iri   "), O + FVector(3400.f, -1500.f, 0.f), 180.f, 7);
	AddProp(TEXT("Begin"), TEXT("use:Begin"), TEXT("[E] Begin the test"), O + FVector(2500.f, 0.f, 0.f));

	// The ring and its arms.
	for (int32 i = 0; i < 32; ++i)
	{
		const float Turn = i * 360.f / 32.f;
		const FVector Out = FRotator(0.f, Turn, 0.f).Vector();
		if (UStaticMeshComponent* Arc = Glow(O + FVector(RingX, 0.f, 6.f) + Out * Ring, FVector(60.f, 540.f, 8.f), ArkSulfur * 0.6f)) { Arc->SetRelativeRotation(FRotator(0.f, Turn, 0.f)); }
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const float Turn = 45.f + i * 90.f;
		const FVector Out = FRotator(0.f, Turn, 0.f).Vector();
		AddBlock(O + FVector(RingX, 0.f, 1600.f) + Out * (Ring + 500.f), FVector(300.f, 300.f, 3200.f), Steel * 3.f);
		if (UStaticMeshComponent* Jaw = AddBlock(O + FVector(RingX, 0.f, 3000.f) + Out * (Ring - 300.f), FVector(1600.f, 220.f, 220.f), ArkBrass * 0.7f))
		{
			Jaw->SetRelativeRotation(FRotator(0.f, Turn, 0.f));
			Jaw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
	AddProp(TEXT("PinOne"), TEXT("use:PinOne"), TEXT("[E] Pull the first pin: unlock the jaw"), O + FVector(RingX - 1900.f, -1900.f, 0.f));
	AddProp(TEXT("PinTwo"), TEXT("use:PinTwo"), TEXT("[E] Pull the second pin: unlock the jaw"), O + FVector(RingX + 1900.f, 1900.f, 0.f));
	AddProp(TEXT("Culture"), TEXT("use:Culture"), TEXT("[E] Put the living culture under the receiver"), O + FVector(RingX, -900.f, 0.f));
	AddProp(TEXT("Release6"), TEXT("use:Release6"), TEXT("[E] Use the paired release: a deliberate safe stop"), O + FVector(RingX, 900.f, 0.f));
	AddBlock(O + FVector(RingX, 0.f, 3.f), FVector(300.f, 300.f, 6.f), ArkWhite * 0.6f);
	AddProp(TEXT("Yield"), TEXT("use:Yield"), TEXT("[E] Step out of the operator square: give Ada the handle"), O + FVector(RingX, 0.f, 0.f));
	AddPerson(TEXT("Nesh  "), O + FVector(RingX - 400.f, -1400.f, 0.f), 90.f, 6);
	AddPerson(TEXT("Tavi  "), O + FVector(7100.f, 300.f, 0.f), 180.f, 5);

	// The garden blind, the rig and the exit gantry.
	Glow(O + FVector(7900.f, 0.f, 500.f), FVector(10.f, 1500.f, 1000.f), FLinearColor(0.3f, 0.9f, 0.5f) * 0.25f);
	AddProp(TEXT("Blind"), TEXT("use:Blind"), TEXT("[E] \"Close the blind.\""), O + FVector(7600.f, -900.f, 0.f));
	AddProp(TEXT("Attendant"), TEXT("use:Attendant"), TEXT("[E] \"Let the attendant close it.\""), O + FVector(7600.f, 900.f, 0.f));
	AddProp(TEXT("DemoSchool"), TEXT("use:DemoSchool"), TEXT("[E] \"Put it in the school.\" (Lume's class keeps the practice rig)"), O + FVector(8600.f, -900.f, 0.f));
	AddProp(TEXT("DemoDock"), TEXT("use:DemoDock"), TEXT("[E] \"Set it up on the dock.\" (Bo keeps the practice rig in customs)"), O + FVector(8600.f, 900.f, 0.f));
	AddBlock(O + FVector(9200.f, 300.f, 50.f), FVector(120.f, 120.f, 100.f), ArkBrass);
	AddProp(TEXT("Release"), TEXT("use:Release"), TEXT("[E] Take the portable release"), O + FVector(9200.f, 0.f, 0.f));
	AddBlock(O + FVector(9800.f, 0.f, 700.f), FVector(200.f, 3000.f, 60.f), Steel * 3.f)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UStaticMeshComponent* APWArchive::Dress(const TCHAR* Path, const FVector& Where, float Yaw, const FVector& Scale)
{
	UStaticMeshComponent* Piece = AddPiece(Path, Where, Yaw, 1.f);
	if (Piece)
	{
		Piece->SetRelativeScale3D(Scale);
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		++Dressed;
	}
	return Piece;
}

void APWArchive::DressGallery()
{
	// The Sun Temple kit over the gallery's plain stone: a tiled floor, a colonnade down each side, a real rail, a shaft
	// of light on every case and a round dais for the Fold Table. Without the kit the gallery is as it was.
	const float From = 9660.f, Long = 17200.f, Half = 4200.f, High = 6800.f, RailY = -1300.f, CaseY = -1900.f;
#define PW_SUN TEXT("/Game/Sun_Temple_Kit/Meshes/Modules/")
	for (int32 i = 0; i < 9; ++i)
	{
		for (int32 j = 0; j < 5; ++j)
		{
			Dress(PW_SUN TEXT("Floor/SM_floor_module_04.SM_floor_module_04"), FVector(FMath::Min(From + i * 2000.f, From + Long - 2000.f), FMath::Min(-Half + j * 2000.f, Half - 2000.f), 1.f), 0.f, FVector(1.f));
		}
	}
	static const TCHAR* Pillars[] = { PW_SUN TEXT("Pillar/SM_pillar_01.SM_pillar_01"), PW_SUN TEXT("Pillar/SM_pillar_03.SM_pillar_03"), PW_SUN TEXT("Pillar/SM_pillar_04.SM_pillar_04") };
	for (int32 i = 0; i < 9; ++i)
	{
		const float X = From + 2400.f + i * 1800.f;
		// (Not through the dispatch gate's wall.)
		if (FMath::Abs(X - GateX) < 500.f) { continue; }
		Dress(Pillars[i % 3], FVector(X, -3300.f, 0.f), 0.f, FVector(2.f));
		Dress(Pillars[(i + 1) % 3], FVector(X, 3500.f, 0.f), 180.f, FVector(2.f));
	}
	for (const float Side : { -1.f, 1.f }) { Dress(PW_SUN TEXT("Pillar/SM_pillar_05.SM_pillar_05"), FVector(GateX - 200.f, Side * 700.f, 0.f), 0.f, FVector(1.f)); }
	for (int32 i = 0; i < 30; ++i) { Dress(PW_SUN TEXT("Fence/SM_fence_05.SM_fence_05"), FVector(11650.f + i * 309.f, RailY - 15.f, 0.f), 0.f, FVector(1.f)); }
	// A shaft of light from the roof onto each case, and a wider one onto the table.
	static const float Cases[] = { 12800.f, 14000.f, 15200.f, 16700.f, 17850.f, 19000.f, 20150.f };
	for (const float X : Cases) { Dress(PW_SUN TEXT("Light_beam/SM_light_beam_01.SM_light_beam_01"), FVector(X, CaseY, 300.f), 0.f, FVector(0.7f, 0.7f, (High - 300.f) / 18282.f)); }
	Dress(PW_SUN TEXT("Light_beam/SM_light_beam_02.SM_light_beam_02"), FVector(TableX + 500.f, 0.f, 20.f), 0.f, FVector(1.2f, 1.2f, (High - 20.f) / 18282.f));
	Dress(PW_SUN TEXT("Eternal_light/SM_light_beam_part_stairs.SM_light_beam_part_stairs"), FVector(TableX, 0.f, 0.f), 0.f, FVector(0.85f, 0.85f, 0.2f));
	Dress(PW_SUN TEXT("Circular_module/SM_light_emitter.SM_light_emitter"), FVector(TableX, 0.f, High - 400.f), 0.f, FVector(1.5f));
#undef PW_SUN
}

#define PW_BASE TEXT("/Game/Mountain_base/Meshes/")
#define PW_BAR TEXT("/Game/Space_cantina/Meshes/")
#define PW_CORE TEXT("/Game/TheReactor/Meshes/StaticMesh/")

void APWArchive::DressLume()
{
	// Lume as a lived-in town: paving, stone houses down both sides behind the story's own window wall, lines of washing
	// and lanterns over the street, and what people leave outside their doors. The story's places stay where they are.
	const FVector O = LumeAt;
	const float Long = 18800.f, Half = 6300.f;
#define PW_OLD TEXT("/Game/Ancient_City/Meshes/")
#define PW_VIL TEXT("/Game/Forest_village/Meshes/")
	for (int32 i = 0; i < 10; ++i)
	{
		for (int32 j = 0; j < 7; ++j)
		{
			Dress(PW_OLD TEXT("Floor/SM_floor_02.SM_floor_02"), O + FVector(FMath::Min(i * 2000.f, Long - 2000.f), FMath::Min(-Half + j * 2000.f, Half - 2000.f), -3.5f), 0.f, FVector(1.f));
		}
	}
	static const TCHAR* Houses[] = {
		PW_OLD TEXT("Building/SM_building_01.SM_building_01"), PW_OLD TEXT("Building/SM_building_04.SM_building_04"), PW_OLD TEXT("Building/SM_building_02.SM_building_02"),
		PW_OLD TEXT("Building/SM_building_03.SM_building_03"), PW_OLD TEXT("Building/SM_building_05.SM_building_05"), PW_OLD TEXT("Building/SM_building_06.SM_building_06") };
	auto House = [this, &O](int32 Kind, float X, float Y, float Yaw)
	{
		if (UStaticMeshComponent* Home = Dress(Houses[Kind % 6], O + FVector(X, Y, 0.f), Yaw, FVector(1.f)))
		{
			// (Solid, so nobody walks through a wall; they stand well back from every place the story uses.)
			Home->SetCollisionProfileName(TEXT("BlockAll"));
			if (Kind % 3 == 0) { Dress(PW_OLD TEXT("Dome/SM_top_building.SM_top_building"), O + FVector(X, Y, Home->Bounds.BoxExtent.Z * 2.f - 20.f), Yaw, FVector(0.9f)); }
		}
	};
	for (int32 i = 0; i < 8; ++i)
	{
		const float X = 1700.f + i * 2250.f;
		// The right-hand row, with a gap where the classroom stands.
		if (FMath::Abs(X - 7800.f) > 1700.f) { House(i, X, 5000.f, 180.f); }
		// The left-hand row starts where the window wall ends.
		if (X > 9800.f) { House(i + 3, X, -4900.f, 0.f); }
	}
	// Washing and lanterns strung across the street beyond the plaza, and lanterns under the three arches.
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = 9000.f + i * 1450.f;
		if (FMath::Abs(X - 11200.f) < 900.f || FMath::Abs(X - 15500.f) < 900.f) { continue; }
		Dress(PW_OLD TEXT("Ropes/SM_ropes.SM_ropes"), O + FVector(X, -2000.f, 760.f), 90.f, FVector(1.f));
		for (int32 j = 0; j < 5; ++j) { Dress(PW_VIL TEXT("Carpet/SM_carpet_wall.SM_carpet_wall"), O + FVector(X, -1500.f + j * 760.f, 690.f - ((i + j) % 2) * 40.f), 90.f, FVector(5.f + (j % 3), 1.f, 1.3f)); }
		Dress(PW_VIL TEXT("Lantern/SM_lantern.SM_lantern"), O + FVector(X, 0.f, 640.f), 0.f, FVector(1.6f));
	}
	for (const float X : { 9500.f, 13500.f, 17200.f })
	{
		for (const float Y : { -1200.f, 0.f, 1200.f }) { Dress(PW_VIL TEXT("Lantern/SM_lantern.SM_lantern"), O + FVector(X, Y, 2600.f), 0.f, FVector(3.f)); }
	}
	// Columns at the corners of the petition plaza.
	for (const float Sx : { -1.f, 1.f }) { for (const float Sy : { -1.f, 1.f }) { Dress(PW_OLD TEXT("Columns/SM_column_01.SM_column_01"), O + FVector(11200.f + Sx * 1400.f, Sy * 1400.f, 0.f), 0.f, FVector(1.f)); } }
	// Doorsteps: a table and stools, sacks, crates, a rug.
	FRandomStream Step(23);
	for (int32 i = 0; i < 14; ++i)
	{
		const float Side = i % 2 ? 1.f : -1.f;
		const FVector At = O + FVector(2400.f + i * 1150.f, Side * (Side > 0.f ? 3700.f : (2400.f + i * 1150.f < 9300.f ? 2750.f : 3600.f)), 0.f);
		const float Yaw = Step.FRandRange(0.f, 360.f);
		switch (i % 4)
		{
		case 0: Dress(PW_VIL TEXT("Interior_props/SM_table_01.SM_table_01"), At, Yaw, FVector(1.f)); Dress(PW_VIL TEXT("Interior_props/SM_small_stool.SM_small_stool"), At + FVector(150.f, 90.f, 0.f), Yaw + 40.f, FVector(1.f)); break;
		case 1: Dress(PW_VIL TEXT("Door/SM_crate_group.SM_crate_group"), At, Yaw, FVector(1.f)); break;
		case 2: Dress(PW_VIL TEXT("Interior_props/SM_bag_01.SM_bag_01"), At, Yaw, FVector(1.2f)); Dress(PW_VIL TEXT("Interior_props/SM_bag_02.SM_bag_02"), At + FVector(90.f, 40.f, 0.f), Yaw + 70.f, FVector(1.2f)); break;
		default: Dress(PW_VIL TEXT("Carpet/SM_carpet.SM_carpet"), At + FVector(0.f, 0.f, 1.5f), Yaw, FVector(1.f)); Dress(PW_VIL TEXT("Door/SM_crate_01.SM_crate_01"), At + FVector(220.f, 0.f, 0.f), Yaw, FVector(1.f)); break;
		}
	}
#undef PW_OLD
#undef PW_VIL
}

void APWArchive::HidePlain(const FVector& Centre)
{
	TInlineComponentArray<UStaticMeshComponent*> All(this);
	for (UStaticMeshComponent* Each : All)
	{
		if (Each && Each->GetRelativeLocation().Equals(Centre, 1.f)) { Each->SetVisibility(false); }
	}
}

void APWArchive::DressStory()
{
	// The story's own pieces, in the same places and sizes, as pack pieces instead of plain blocks. Each plain block is
	// only hidden when its stand-in loaded, and keeps blocking the way.
#define PW_OLD TEXT("/Game/Ancient_City/Meshes/")
#define PW_VIL TEXT("/Game/Forest_village/Meshes/")
#define PW_SUN TEXT("/Game/Sun_Temple_Kit/Meshes/Modules/")
	// The gallery's plinths: carved stone under every case.
	const float CaseY = -1900.f;
	static const float Low[] = { 12800.f, 14000.f, 15200.f, 16700.f, 17850.f, 19000.f, 20150.f };
	for (const float X : Low)
	{
		if (Dress(PW_SUN TEXT("Circle_Architecture/SM_circle_module_01.SM_circle_module_01"), FVector(X, CaseY, 45.f), 0.f, FVector(270.f / 357.f, 270.f / 370.f, 90.f / 352.f))) { HidePlain(FVector(X, CaseY, 45.f)); }
	}
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector At(16700.f + i * 1150.f - 500.f, 2600.f, 60.f);
		if (Dress(PW_SUN TEXT("Circle_Architecture/SM_circle_module_01.SM_circle_module_01"), At, 0.f, FVector(420.f / 357.f, 420.f / 370.f, 120.f / 352.f))) { HidePlain(At); }
	}

	const FVector O = LumeAt;
	// The window wall: masonry behind the lit windows.
	const float WallX = 6000.f, WallY = -3200.f;
	bool bWall = false;
	for (int32 i = 0; i < 6; ++i)
	{
		for (int32 Row = 0; Row < 3; ++Row)
		{
			bWall |= Dress(PW_OLD TEXT("Wall_modules/SM_wall_module_01.SM_wall_module_01"), O + FVector(WallX - 2950.f + i * 983.f, WallY + 120.f - 560.f, Row * 1167.f), 0.f, FVector(0.984f, 1.f, 1167.f / 1400.f)) != nullptr;
		}
	}
	if (bWall) { HidePlain(O + FVector(WallX, WallY, 1750.f)); }
	// The three staple arches: stone columns and a lintel.
	for (const float X : { 9500.f, 13500.f, 17200.f })
	{
		bool bArch = false;
		for (const float Side : { -1.f, 1.f })
		{
			if (Dress(PW_OLD TEXT("Columns/SM_column_01.SM_column_01"), O + FVector(X, Side * 2300.f, 0.f), 0.f, FVector(1.f, 1.f, 2600.f / 930.f))) { HidePlain(O + FVector(X, Side * 2300.f, 1300.f)); bArch = true; }
		}
		if (bArch)
		{
			for (int32 i = 0; i < 5; ++i) { Dress(PW_OLD TEXT("Wall_modules/SM_top_module_01.SM_top_module_01"), O + FVector(X + 265.f, -2400.f + i * 960.f, 2600.f), 90.f, FVector(0.96f, 1.f, 1.2f)); }
			HidePlain(O + FVector(X, 0.f, 2685.f));
		}
	}
	// The classroom: a real house behind its lit door and windows.
	if (Dress(PW_OLD TEXT("Building/SM_building_06.SM_building_06"), O + FVector(7800.f, 3900.f, 0.f), 180.f, FVector(0.94f, 0.79f, 0.83f))) { HidePlain(O + FVector(7800.f, 3900.f, 700.f)); }
	// The petition boards: planked panels.
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector At = O + FVector(10500.f + i * 700.f, -900.f, 130.f);
		if (Dress(PW_VIL TEXT("Kit/SM_module_front.SM_module_front"), At + FVector(-250.f, -7.f, -110.f), 0.f, FVector(500.f / 484.f, 2.f, 220.f / 258.f))) { HidePlain(At); }
	}
	// The lever monument: a paved plinth and a timber lever.
	if (Dress(PW_OLD TEXT("Floor/SM_large_floor.SM_large_floor"), O + FVector(15050.f, -450.f, 0.f), 0.f, FVector(0.6f, 0.6f, 300.f / 180.f))) { HidePlain(O + FVector(15500.f, 0.f, 150.f)); }
	if (UStaticMeshComponent* Lever = Dress(PW_VIL TEXT("Wood_modules/SM_beam_circular.SM_beam_circular"), O + FVector(15500.f, 0.f, 300.f) - FRotator(18.f, 0.f, 0.f).RotateVector(FVector(0.f, 0.f, 50.f)), 0.f, FVector(4.f, 4.f, 2500.f / 376.f)))
	{
		Lever->SetRelativeRotation(FRotator(18.f, 0.f, 0.f));
		HidePlain(O + FVector(15500.f, 0.f, 1500.f));
	}
	// The roof landing by the second gate.
	if (Dress(PW_OLD TEXT("Floor/SM_large_floor.SM_large_floor"), O + FVector(3180.f, -3050.f, 0.f), 0.f, FVector(0.6f, 0.6f, 132.f / 180.f))) { HidePlain(O + FVector(3630.f, -2600.f, 66.f)); }
#undef PW_OLD
#undef PW_VIL
#undef PW_SUN
}

void APWArchive::DressCustoms()
{
	// Customs as a working freight hall: a plated floor and a panelled roof, ribs up both walls, strip lights down the
	// middle and the Survey's record stacks along the quiet wall.
	const float Long = 9600.f, Half = 2400.f, High = 3200.f;
	for (int32 i = 0; i < 10; ++i)
	{
		for (int32 j = 0; j < 5; ++j)
		{
			const FVector At(FMath::Min(i * 1000.f, Long - 1000.f), FMath::Min(-Half + (j + 1) * 1000.f, Half), 0.f);
			Dress(PW_BAR TEXT("Floor/SM_Floor.SM_Floor"), At + FVector(0.f, 0.f, -49.5f), 0.f, FVector(1.f));
			Dress((i + j) % 3 ? PW_BAR TEXT("Ceiling/SM_ceiling_01.SM_ceiling_01") : PW_BAR TEXT("Ceiling/SM_ceiling_04.SM_ceiling_04"), At + FVector(0.f, 0.f, High), 0.f, FVector(1.f));
		}
	}
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = 500.f + i * 1600.f;
		Dress(PW_BASE TEXT("Module_interior/SM_big_pillar_02.SM_big_pillar_02"), FVector(X, -Half, 0.f), 0.f, FVector(1.f, 1.f, High / 1700.f));
		Dress(PW_BASE TEXT("Module_interior/SM_big_pillar_02.SM_big_pillar_02"), FVector(X + 700.f, Half, 0.f), 180.f, FVector(1.f, 1.f, High / 1700.f));
	}
	for (int32 i = 0; i < 7; ++i) { Dress(PW_BASE TEXT("Lamp/SM_lamp.SM_lamp"), FVector(900.f + i * 1300.f, 0.f, High - 140.f), 0.f, FVector(1.5f)); }
	for (int32 i = 0; i < 8; ++i) { Dress(PW_BASE TEXT("Servers/SM_server_01.SM_server_01"), FVector(1500.f + i * 420.f, -Half + 110.f, 0.f), 0.f, FVector(1.f)); }
	for (int32 i = 0; i < 3; ++i) { Dress(PW_BASE TEXT("Computer/SM_computer_03.SM_computer_03"), FVector(5200.f + i * 460.f, -Half + 120.f, 0.f), 0.f, FVector(1.f)); }
}

void APWArchive::DressAcquisitions()
{
	// Acquisitions is an office: a panelled roof, the Survey's stacks in the plan room, and a real desk for the hearing.
	const FVector O = AcqAt;
	const float Long = 11600.f, Half = 2900.f, High = 3000.f;
	for (int32 i = 0; i < 12; ++i)
	{
		for (int32 j = 0; j < 6; ++j)
		{
			Dress((i + j) % 2 ? PW_BAR TEXT("Ceiling/SM_ceiling_03.SM_ceiling_03") : PW_BAR TEXT("Ceiling/SM_ceiling_05.SM_ceiling_05"), O + FVector(FMath::Min(i * 1000.f, Long - 1000.f), FMath::Min(-Half + (j + 1) * 1000.f, Half), High), 0.f, FVector(1.f));
		}
	}
	// The corridor's strip lights, and ribs where it narrows.
	for (int32 i = 0; i < 3; ++i) { Dress(PW_BASE TEXT("Lamp/SM_lamp.SM_lamp"), O + FVector(100.f + i * 900.f, 0.f, High - 140.f), 0.f, FVector(1.f)); }
	// The plan room: stacks round the lit table.
	for (int32 i = 0; i < 6; ++i) { Dress(PW_BASE TEXT("Servers/SM_server_01.SM_server_01"), O + FVector(3000.f + i * 400.f, -Half + 110.f, 0.f), 0.f, FVector(1.f)); }
	Dress(PW_BASE TEXT("Computer/SM_computer_02.SM_computer_02"), O + FVector(4100.f, -1900.f, 0.f), 90.f, FVector(1.f));
	Dress(PW_CORE TEXT("SM_Chair.SM_Chair"), O + FVector(3500.f, -1500.f, 0.f), 90.f, FVector(1.2f));
	// The hearing: chairs behind the desk, stacks behind them, ribs up the far wall.
	for (int32 i = 0; i < 4; ++i) { Dress(PW_BASE TEXT("Chair/SM_chair.SM_chair"), O + FVector(9600.f, -750.f + i * 500.f, 0.f), 180.f, FVector(1.f)); }
	for (const float Side : { -1.f, 1.f })
	{
		for (int32 i = 0; i < 3; ++i) { Dress(PW_BASE TEXT("Servers/SM_server_01.SM_server_01"), O + FVector(Long - 110.f, Side * (900.f + i * 420.f), 0.f), 90.f, FVector(1.f)); }
		for (int32 i = 0; i < 4; ++i) { Dress(PW_BASE TEXT("Module_interior/SM_big_pillar_02.SM_big_pillar_02"), O + FVector(3200.f + i * 2200.f + (Side > 0.f ? 700.f : 0.f), Side * Half, 0.f), Side > 0.f ? 180.f : 0.f, FVector(1.f, 1.f, High / 1700.f)); }
	}
}

void APWArchive::DressEngine()
{
	// The transfer engine is the reactor pack's machine: the core hung over the ring, a band of light round it, a
	// plinth under it, working arms on the four clamps and frames up the walls.
	const FVector O = EngineAt;
	const float Long = 10400.f, Half = 4400.f, High = 4800.f, RingX = 5400.f, Ring = 2700.f;
	const FVector Mid = O + FVector(RingX, 0.f, 0.f);
	Dress(PW_CORE TEXT("SM_Reactor_top.SM_Reactor_top"), Mid + FVector(0.f, 0.f, High), 0.f, FVector(2.2f));
	Dress(PW_CORE TEXT("SM_Ceiling_chandelier.SM_Ceiling_chandelier"), Mid + FVector(0.f, 0.f, High), 0.f, FVector(4.f, 4.f, 2.f));
	for (int32 i = 0; i < 4; ++i)
	{
		const float Turn = 45.f + i * 90.f;
		const FVector Out = FRotator(0.f, Turn, 0.f).Vector();
		Dress(PW_CORE TEXT("SM_robotic_arm_lower.SM_robotic_arm_lower"), Mid + Out * (Ring + 500.f) + FVector(0.f, 0.f, 3200.f), Turn + 90.f, FVector(2.5f));
		Dress(PW_CORE TEXT("SM_Reactor_base.SM_Reactor_base"), Mid + Out * (Ring + 500.f), Turn, FVector(1.f));
	}
	for (int32 i = 0; i < 6; ++i)
	{
		const float X = 900.f + i * 1750.f;
		for (const float Side : { -1.f, 1.f }) { Dress(PW_CORE TEXT("SM_support.SM_support"), O + FVector(X, Side * Half, 0.f), Side > 0.f ? -90.f : 90.f, FVector(2.f, 2.f, High / 1521.f)); }
	}
	// Stacks and a console by the bed, where Kett stands.
	for (int32 i = 0; i < 4; ++i) { Dress(PW_CORE TEXT("SM_Props_Server.SM_Props_Server"), O + FVector(1000.f + i * 260.f, -2600.f, 0.f), 0.f, FVector(1.4f)); }
	Dress(PW_BASE TEXT("Computer/SM_computer_03.SM_computer_03"), O + FVector(1500.f, -1500.f, 0.f), 0.f, FVector(1.f));
}
#undef PW_BASE
#undef PW_BAR
#undef PW_CORE

void APWArchive::ApplyGate()
{
	if (Shutter5)
	{
		Shutter5->SetVisibility(!bAuditOpen);
		Shutter5->SetCollisionEnabled(bAuditOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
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
	if (Id == TEXT("IA612") || Id == TEXT("IADONE")) { return; }
	if (Id.StartsWith(TEXT("IA6"))) { Carry(EngineAt + FVector(500.f, 0.f, 0.f), 0.f, TEXT("The transfer engine"), TEXT("The ring, and one empty bed")); return; }
	if (Id.StartsWith(TEXT("IA5"))) { Carry(AcqAt + FVector(400.f, 0.f, 0.f), 0.f, TEXT("Acquisitions"), TEXT("The sterile corridor")); return; }
	if (Id.StartsWith(TEXT("IA4")) && Id != TEXT("IA400")) { Carry(GardenAt + FVector(600.f, 0.f, 0.f), 0.f, TEXT("The Extinction Garden"), TEXT("The boot wash")); return; }
	if (Id.StartsWith(TEXT("IA3"))) { Carry(LumeAt + FVector(600.f, 0.f, 0.f), 0.f, TEXT("Lume"), TEXT("The street from the rain case, at its own size")); }
	else if (Id == TEXT("IA210") || Id == TEXT("IA400")) { Carry(FVector(TableX - 900.f, 0.f, 0.f), 0.f, TEXT("The Infinite Archive"), TEXT("The Fold Table")); }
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
	const bool bLate = Id.StartsWith(TEXT("IA4")) || Id.StartsWith(TEXT("IA5")) || Id.StartsWith(TEXT("IA6")) || Id == TEXT("IADONE");
	const bool bOpen = Id == TEXT("IA111") || Id.StartsWith(TEXT("IA2")) || Id.StartsWith(TEXT("IA3")) || bLate;
	bGateOpen = Id == TEXT("IA208") || Id == TEXT("IA210") || Id.StartsWith(TEXT("IA3")) || bLate;
	bAuditOpen = (Id.StartsWith(TEXT("IA5")) && Id != TEXT("IA501") && Id != TEXT("IA503")) || Id.StartsWith(TEXT("IA6")) || Id == TEXT("IADONE");
	bIslandUp = bLate && Id != TEXT("IA400") && Id != TEXT("IA401");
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
		if (Crew.IsValid()) { StandCrewDown(); }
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
	else if (Id == TEXT("IA404"))
	{
		ShadeStep = 0;
	}
	else if (Id == TEXT("IA405"))
	{
		SpawnCrew(GardenAt + FVector(6500.f, -1300.f, 0.f), TEXT("the restricted sluice"), 15, nullptr);
		CrewEvent = TEXT("clear:Sluice");
	}
	else if (Id == TEXT("IA407"))
	{
		bSluiceOne = bSluiceTwo = false;
		SpawnCrew(GardenAt + FVector(8800.f, -500.f, 0.f), TEXT("the seed rack"), 16, TEXT("Orchard Warden"));
		CrewEvent = TEXT("clear:Warden");
	}
	else if (Id == TEXT("IA503"))
	{
		SpawnCrew(AcqAt + FVector(2000.f, 0.f, 0.f), TEXT("the records shutter"), 16, nullptr);
		CrewEvent = TEXT("clear:Audit");
	}
	else if (Id == TEXT("IA605"))
	{
		// The frame is a machine; Kett An is a man standing well back from it. Nobody has to be hurt to stop it.
		bPinOne = bPinTwo = false;
		SpawnCrew(EngineAt + FVector(5400.f, 0.f, 0.f), TEXT("the ring"), 17, TEXT("Kett's Custody Frame"));
		CrewEvent = TEXT("clear:Frame");
	}
	else if (Id == TEXT("IA606"))
	{
		bCulture = bPaired = false;
	}
	else if (Id == TEXT("IA608"))
	{
		if (Crew.IsValid()) { StandCrewDown(); }
		Crew = nullptr;
		CrewEvent = NAME_None;
	}
	else if (Id == TEXT("IADONE"))
	{
		Facts.Add(TEXT("XEN.IA.complete"), TEXT("1"));
	}
	else if (Id == TEXT("IA309"))
	{
		bAnchorOne = bAnchorTwo = false;
		SpawnCrew(LumeAt + FVector(14200.f, -1500.f, 0.f), TEXT("the lever monument"), 15, nullptr);
		CrewEvent = TEXT("clear:Sled");
	}
	if (Id == TEXT("IA106") || Id == TEXT("IA111") || Id == TEXT("IA205") || Id == TEXT("IA210") || Id == TEXT("IA305") || Id == TEXT("IA310")
		|| Id == TEXT("IA406") || Id == TEXT("IA408") || Id == TEXT("IA504") || Id == TEXT("IA510") || Id == TEXT("IA605") || Id == TEXT("IA607") || Id == TEXT("IA612") || Id == TEXT("IADONE"))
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
		if (Sent.StartsWith(TEXT("use:Shade"))) { Sent = TEXT("use:Shade"); }
		for (int32 i = 0; Now && !bWanted && i < Now->Exits.Num(); ++i) { bWanted = Sent == Now->Exits[i].Event; }
		if ((Prop.Id == TEXT("HingeLeft") && bHingeLeft) || (Prop.Id == TEXT("HingeRight") && bHingeRight) || (Prop.Id == TEXT("PanOne") && bPanOne) || (Prop.Id == TEXT("PanTwo") && bPanTwo)
			|| (Prop.Id == TEXT("PostOne") && (bPostOne || bGateOpen)) || (Prop.Id == TEXT("PostTwo") && (bPostTwo || bGateOpen)) || (Prop.Id == TEXT("GateSteps") && bGateSteps) || (Prop.Id == TEXT("GateRoof") && bGateRoof)
			|| (Prop.Id == TEXT("AnchorOne") && bAnchorOne) || (Prop.Id == TEXT("AnchorTwo") && bAnchorTwo)
			|| (Prop.Id == TEXT("Shade1") && ShadeStep != 0) || (Prop.Id == TEXT("Shade2") && ShadeStep != 1) || (Prop.Id == TEXT("Shade3") && ShadeStep != 2)
			|| (Prop.Id == TEXT("SluiceOne") && bSluiceOne) || (Prop.Id == TEXT("SluiceTwo") && bSluiceTwo) || ((Prop.Id == TEXT("Hinge5") || Prop.Id == TEXT("Hatch")) && bAuditOpen)
			|| (Prop.Id == TEXT("PinOne") && bPinOne) || (Prop.Id == TEXT("PinTwo") && bPinTwo) || (Prop.Id == TEXT("Culture") && bCulture) || (Prop.Id == TEXT("Release6") && bPaired)) { bWanted = false; }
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
		// Only the Archive's own facts go back, onto whatever the hero's record holds now: nothing learned since is lost.
		TMap<FName, FString> Latest = PS->GetStoryFacts();
		for (const TPair<FName, FString>& Fact : Facts)
		{
			if (Fact.Key.ToString().StartsWith(TEXT("XEN.IA."))) { Latest.Add(Fact.Key, Fact.Value); }
		}
		PS->SetStoryFacts(Latest);
		PS->SaveProgress();
		// The saved end of the story, never merely reaching its last room, is what Zone Mastery counts.
		if (APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>(); Mode && Node == FName(TEXT("IADONE"))) { Mode->MasterySignature(true); }
	}
}

void APWArchive::SpawnCrew(const FVector& Local, const TCHAR* Place, int32 Level, const TCHAR* BossName)
{
	if (Crew.IsValid()) { StandCrewDown(); }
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
	Crew->Destroy();
	Crew = nullptr;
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
	if (Sent.StartsWith(TEXT("use:Shade")) && Sent.Len() > 9)
	{
		// One patch of shade at a time: she is waited for, never pulled.
		ShadeStep = FMath::Clamp(FCString::Atoi(*Sent.RightChop(9)), 1, 3);
		CalfTarget = FVector(6000.f + (ShadeStep - 1) * 1400.f - 200.f, 1500.f, 45.f);
		Sent = TEXT("use:Shade");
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
			if (Sent == TEXT("use:SluiceOne")) { bSluiceOne = true; }
			if (Sent == TEXT("use:SluiceTwo")) { bSluiceTwo = true; }
			if (Sent == TEXT("use:PinOne")) { bPinOne = true; }
			if (Sent == TEXT("use:PinTwo")) { bPinTwo = true; }
			if (Sent == TEXT("use:Culture")) { bCulture = true; }
			if (Sent == TEXT("use:Release6")) { bPaired = true; }
			if (Node == TEXT("IA400") && Sent == TEXT("use:GardenDoor"))
			{
				Carry(GardenAt + FVector(600.f, 0.f, 0.f), 0.f, TEXT("The Extinction Garden"), TEXT("The boot wash"));
				GoTo(TEXT("IA401"));
				return true;
			}
			if (Node == TEXT("IA405") && Sent == TEXT("use:Permit"))
			{
				StandCrewDown();
				CalfTarget = FVector(6500.f, -2200.f, 45.f);
				return Fire(TEXT("herd"));
			}
			if (Node == TEXT("IA408") && Sent == TEXT("use:Receiver"))
			{
				Carry(AcqAt + FVector(400.f, 0.f, 0.f), 0.f, TEXT("Acquisitions"), TEXT("The sterile corridor"));
				GoTo(TEXT("IA501"));
				return true;
			}
			if (Node == TEXT("IA501") && Sent == TEXT("auto"))
			{
				GoTo(GetFact(TEXT("XEN.IA.entry")) == TEXT("Register") ? TEXT("IA502") : TEXT("IA503"));
				return true;
			}
			if (Node == TEXT("IA503") && !bAuditOpen && (Sent == TEXT("use:Hinge5") || Sent == TEXT("use:Hatch") || Sent == TEXT("clear:Audit")))
			{
				StandCrewDown();
				CrewEvent = NAME_None;
				bAuditOpen = true;
				ApplyGate();
				Goal = TEXT("The aisle is open. Walk on to the mock street");
			}
			if (Node == TEXT("IA510") && Sent == TEXT("use:Lock"))
			{
				Carry(EngineAt + FVector(500.f, 0.f, 0.f), 0.f, TEXT("The transfer engine"), TEXT("The ring, and one empty bed"));
				GoTo(TEXT("IA601"));
				return true;
			}
			if ((Node == TEXT("IA610") || Node == TEXT("IA611")) && Sent == TEXT("use:Release"))
			{
				Carry(FVector(1200.f, 600.f, 0.f), 0.f, TEXT("The Infinite Archive"), TEXT("Customs, with the release in your hands"));
				GoTo(TEXT("IA612"));
				return true;
			}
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
				GoTo(TEXT("IA400"));
				return true;
			}
			RefreshProps();
			if (bHingeLeft && bHingeRight && Node == TEXT("IA108")) { StandCrewDown(); return Fire(TEXT("hinges")); }
			if (bPanOne && bPanTwo && Node == TEXT("IA110")) { StandCrewDown(); return Fire(TEXT("pans")); }
			if (bGateSteps && bGateRoof && Node == TEXT("IA304")) { return Fire(TEXT("water")); }
			if (bAnchorOne && bAnchorTwo && Node == TEXT("IA309")) { StandCrewDown(); return Fire(TEXT("anchors")); }
			if (ShadeStep >= 3 && Node == TEXT("IA404")) { return Fire(TEXT("calf")); }
			if (bSluiceOne && bSluiceTwo && Node == TEXT("IA407")) { StandCrewDown(); return Fire(TEXT("drives")); }
			if (bPinOne && bPinTwo && Node == TEXT("IA605")) { return Fire(TEXT("jaws")); }
			if (bCulture && bPaired && Node == TEXT("IA606")) { return Fire(TEXT("gauges")); }
			return true;
		}
		if (Exit.Fact) { Facts.Add(FName(*FString::Printf(TEXT("XEN.IA.%s"), Exit.Fact)), Exit.Value); }
		if (Sent.StartsWith(TEXT("clear:")) || Sent == TEXT("hinges") || Sent == TEXT("pans") || Sent == TEXT("anchors") || Sent == TEXT("herd") || Sent == TEXT("drives")) { CrewEvent = NAME_None; }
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
	// The island gets to its feet once it has been found; the calf goes where she has been waited for.
	const float Lift = FMath::FInterpConstantTo(IslandLift, bIslandUp ? 520.f : 0.f, DeltaSeconds, 70.f);
	if (Lift != IslandLift)
	{
		IslandLift = Lift;
		for (int32 i = 0; i < IslandParts.Num(); ++i) { if (IslandParts[i]) { IslandParts[i]->SetRelativeLocation(IslandBase[i] + FVector(0.f, 0.f, IslandLift)); } }
	}
	if (Calf && !CalfAt.Equals(CalfTarget, 1.f))
	{
		CalfAt = FMath::VInterpConstantTo(CalfAt, CalfTarget, DeltaSeconds, 160.f);
		Calf->SetRelativeLocation(GardenAt + CalfAt);
	}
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
	if (Node == TEXT("IA402") && FVector::Dist2D(Local - GardenAt, FVector(5200.f, 600.f, 0.f)) < 900.f) { Fire(TEXT("at:Calf")); return; }
	const FVector InAcq = Local - AcqAt;
	if ((Node == TEXT("IA502") || Node == TEXT("IA503")) && bAuditOpen && InAcq.X > 5000.f && InAcq.X < 11600.f && FMath::Abs(InAcq.Y) < 3000.f) { Fire(TEXT("at:Street")); return; }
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
