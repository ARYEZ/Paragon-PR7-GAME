#include "Actors/PWCrossing.h"
#include "Actors/PWCityLife.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Misc/Paths.h"
#include "ParagonWorld.h"

namespace
{
	const TCHAR* const BayHouse = TEXT("/Game/Waterfront_Baywalk/Meshes/Small_house/SM_small_house.SM_small_house");
	const TCHAR* const BayPier = TEXT("/Game/Waterfront_Baywalk/Meshes/Pier/SM_pier.SM_pier");
	const TCHAR* const BayPlanks = TEXT("/Game/Waterfront_Baywalk/Meshes/Wood_floor/SM_wood_plank_floor_02.SM_wood_plank_floor_02");
	const TCHAR* const BayDeck = TEXT("/Game/Waterfront_Baywalk/Meshes/Wood_floor/SM_wood_plank_floor_03.SM_wood_plank_floor_03");
	const TCHAR* const BayWater = TEXT("/Game/Waterfront_Baywalk/Meshes/Water/SM_water_plane.SM_water_plane");
	const TCHAR* const BayRail = TEXT("/Game/Waterfront_Baywalk/Meshes/Fence/SM_small_metal_fence.SM_small_metal_fence");
	const TCHAR* const BayShelter = TEXT("/Game/Waterfront_Baywalk/Meshes/Arbour/SM_arbour_05.SM_arbour_05");
	const TCHAR* const BayLongShelter = TEXT("/Game/Waterfront_Baywalk/Meshes/Arbour/SM_arbour_06.SM_arbour_06");
	const TCHAR* const BayBench = TEXT("/Game/Waterfront_Baywalk/Meshes/Bench/SM_bench_01.SM_bench_01");
	const TCHAR* const BayTable = TEXT("/Game/Waterfront_Baywalk/Meshes/Chair/SM_table_02.SM_table_02");
	const TCHAR* const BayChair = TEXT("/Game/Waterfront_Baywalk/Meshes/Chair/SM_chair_01.SM_chair_01");
	const TCHAR* const BayLamp = TEXT("/Game/Waterfront_Baywalk/Meshes/Lamp/SM_streetlamp.SM_streetlamp");
	const TCHAR* const BayBollard = TEXT("/Game/Waterfront_Baywalk/Meshes/Pier/SM_bollard.SM_bollard");
	const TCHAR* const DamShip = TEXT("/Game/Dam_city/Meshes/Ship/SM_ship.SM_ship");
	const TCHAR* const DamMast = TEXT("/Game/Dam_city/Meshes/Antennas/SM_antenna_02.SM_antenna_02");
	const TCHAR* const Crates = TEXT("/Game/Forest_village/Meshes/Door/SM_crate_group.SM_crate_group");

	/** The bank: north of it is the landing, south of it the river. */
	const float BankY = -2300.f;
}

FString APWCrossing::DataDir()
{
	return FPaths::ProjectDir() / TEXT("Docs/Zones/MercysReach/LastCrossing/Data");
}

FVector APWCrossing::At(float X, float Y, float Z) const
{
	return OnGround(Origin + FVector(X, Y, 0.f)) + FVector(0.f, 0.f, Z);
}

bool APWCrossing::FindRoom()
{
	// Open plain at the edge of Thornwind Canyon, clear of the town's ring of houses and of every camp.
	static const FVector2D Tries[] = { FVector2D(19000.f, -40500.f), FVector2D(21000.f, -36000.f), FVector2D(17500.f, -45000.f), FVector2D(20500.f, -30000.f), FVector2D(-4500.f, -40500.f) };
	UWorld* World = GetWorld();
	for (const FVector2D& Try : Tries)
	{
		float Low = TNumericLimits<float>::Max(), High = TNumericLimits<float>::Lowest();
		bool bClear = true;
		for (int32 i = 0; bClear && i < 6; ++i)
		{
			for (int32 j = 0; bClear && j < 6; ++j)
			{
				const FVector Spot(Try.X - 4800.f + i * 1920.f, Try.Y - 5800.f + j * 1600.f, 0.f);
				FHitResult Ground;
				FCollisionQueryParams Query(FName(TEXT("CrossingRoom")), false, this);
				if (!World->LineTraceSingleByChannel(Ground, Spot + FVector(0.f, 0.f, 6000.f), Spot - FVector(0.f, 0.f, 6000.f), ECC_WorldStatic, Query)) { bClear = false; break; }
				Low = FMath::Min(Low, Ground.ImpactPoint.Z);
				High = FMath::Max(High, Ground.ImpactPoint.Z);
				// (Level ground, and nothing standing on it.)
				bClear = High - Low < 90.f;
			}
		}
		if (bClear)
		{
			Origin = FVector(Try.X, Try.Y, Low);
			return true;
		}
	}
	return false;
}

bool APWCrossing::BuildSet()
{
	if (!FindRoom())
	{
		return false;
	}
	SetActorLocation(Origin);
	const FVector One(1.f);

	// The river, and the far bank with the boat that is due at six.
	if (UStaticMeshComponent* River = AddPiece(BayWater, At(0.f, BankY - 1750.f, 10.f), FRotator::ZeroRotator, FVector(1.5f, 0.35f, 1.f), false))
	{
		River->SetCastShadow(false);
		// Wherever the pack's water has its middle, its near edge is the bank.
		River->AddWorldOffset(FVector(0.f, Origin.Y + BankY - 30.f - (River->Bounds.Origin.Y + River->Bounds.BoxExtent.Y), 0.f));
	}
	FarFerry = AddPiece(DamShip, At(-500.f, BankY - 2900.f, 95.f), FRotator(0.f, 90.f, 0.f), FVector(1.8f), false);
	AddPiece(BayDeck, At(-500.f, BankY - 3900.f, 6.f), FRotator::ZeroRotator, FVector(1.6f, 1.f, 1.f), false);
	AddPiece(BayHouse, At(900.f, BankY - 4500.f), FRotator(0.f, 180.f, 0.f), One, false);
	AddPiece(BayLamp, At(-1300.f, BankY - 3600.f), FRotator::ZeroRotator, One, false);

	// This bank: the rail, the landing ramp, the service pier.
	for (int32 i = -4; i < 4; ++i)
	{
		// (Open at the ramp and at the pier.)
		if (i == 1 || i == -3) { continue; }
		AddPiece(BayRail, At(i * 966.f + 483.f, BankY), FRotator::ZeroRotator, One, false);
	}
	AddPiece(BayPlanks, At(1920.f, BankY + 60.f, 8.f), FRotator(-3.f, 180.f, 0.f), FVector(1.f, 0.55f, 1.f), true);
	AddPiece(BayPier, At(-1960.f, BankY + 60.f, 8.f), FRotator(0.f, 180.f, 0.f), FVector(1.f, 0.6f, 1.f), true);
	AddPiece(BayBollard, At(1000.f, BankY + 140.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayBollard, At(1980.f, BankY + 140.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayBollard, At(-1900.f, BankY + 140.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayBollard, At(-2940.f, BankY + 140.f), FRotator::ZeroRotator, One, false);
	for (int32 i = 0; i < 5; ++i) { AddPiece(BayLamp, At(-3600.f + i * 1800.f, BankY + 320.f), FRotator::ZeroRotator, One, false); }

	// What the story brings and takes away.
	Wreck = AddPiece(DamShip, At(1480.f, BankY - 1500.f, 80.f), FRotator(-4.f, 12.f, 9.f), FVector(1.8f), false);
	BentRail = AddPiece(BayRail, At(1000.f, BankY - 30.f, 18.f), FRotator(0.f, 14.f, 38.f), One, false);
	Float = AddPiece(DamShip, At(-2420.f, BankY - 1900.f, 60.f), FRotator(0.f, 6.f, 0.f), FVector(0.9f), false);
	Barricade.Add(AddPiece(Crates, At(1300.f, BankY + 260.f), FRotator(0.f, 20.f, 0.f), One, true));
	Barricade.Add(AddPiece(Crates, At(1620.f, BankY + 300.f), FRotator(0.f, -35.f, 0.f), One, true));
	Barricade.Add(AddPiece(BayRail, At(980.f, BankY + 420.f), FRotator::ZeroRotator, One, false));

	// The dispatch booth and the signal shelter, facing the water.
	AddPiece(BayHouse, At(-880.f, -1250.f), FRotator::ZeroRotator, One, true);
	AddPiece(BayTable, At(330.f, -980.f), FRotator(0.f, 90.f, 0.f), One, false);
	AddPiece(BayShelter, At(-820.f, BankY + 480.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayShelter, At(2500.f, BankY + 560.f), FRotator::ZeroRotator, One, false);
	AddPiece(Crates, At(2760.f, BankY + 900.f), FRotator(0.f, 40.f, 0.f), One, true);

	// The ice plant, west.
	AddPiece(BayHouse, At(-4500.f, -900.f), FRotator::ZeroRotator, FVector(1.15f), true);
	AddPiece(Crates, At(-3320.f, -640.f), FRotator(0.f, 10.f, 0.f), One, true);
	AddPiece(Crates, At(-3560.f, -860.f), FRotator(0.f, 70.f, 0.f), One, true);
	AddPiece(BayTable, At(-2900.f, 60.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayLamp, At(-2760.f, 220.f), FRotator::ZeroRotator, One, false);

	// The diner, east, with its tables outside; the bus shelter beyond it.
	AddPiece(BayHouse, At(2500.f, 560.f), FRotator::ZeroRotator, FVector(1.1f), true);
	AddPiece(BayLongShelter, At(2950.f, 80.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayTable, At(2700.f, 60.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayTable, At(3250.f, 90.f), FRotator::ZeroRotator, One, false);
	for (int32 i = 0; i < 4; ++i) { AddPiece(BayChair, At(2620.f + i * 260.f, -80.f), FRotator(0.f, 90.f + i * 25.f, 0.f), One, false); }
	AddPiece(BayLongShelter, At(4300.f, -1000.f), FRotator(0.f, 90.f, 0.f), One, false);
	AddPiece(BayBench, At(4300.f, -1000.f), FRotator(0.f, 90.f, 0.f), One, false);
	AddPiece(BayLamp, At(3980.f, -1480.f), FRotator::ZeroRotator, One, false);
	AddPiece(Crates, At(4080.f, -640.f), FRotator(0.f, 15.f, 0.f), One, true);

	// KMRV, north, under its mast.
	AddPiece(BayHouse, At(-1900.f, 1500.f), FRotator::ZeroRotator, One, true);
	AddPiece(DamMast, At(-2300.f, 1900.f, 2226.f), FRotator::ZeroRotator, One, false);
	AddPiece(BayTable, At(-700.f, 1250.f), FRotator::ZeroRotator, One, false);

	// Where each scene stands. (The script's own outdoor fallback, wherever it names a room.)
	SetSite(FName(TEXT("Booth")), At(260.f, -1300.f));
	SetSite(FName(TEXT("Dock")), At(1150.f, BankY + 170.f));
	SetSite(FName(TEXT("Signal")), At(-640.f, BankY + 230.f));
	SetSite(FName(TEXT("RampEdge")), At(2100.f, BankY + 190.f));
	SetSite(FName(TEXT("Ramp")), At(2600.f, BankY + 420.f));
	SetSite(FName(TEXT("Pier")), At(-2400.f, BankY + 190.f));
	SetSite(FName(TEXT("Cold")), At(-3200.f, -260.f));
	SetSite(FName(TEXT("Freezer")), At(-3260.f, -1000.f));
	SetSite(FName(TEXT("Lamp")), At(-2700.f, -100.f));
	SetSite(FName(TEXT("Diner")), At(2700.f, -260.f));
	SetSite(FName(TEXT("Till")), At(3300.f, -160.f));
	SetSite(FName(TEXT("Depot")), At(3900.f, -1000.f));
	SetSite(FName(TEXT("Studio")), At(-760.f, 1000.f));

	// Who waits there.
	AddPerson(TEXT("J"), At(420.f, -1180.f), -135.f, 3);
	AddPerson(TEXT("F"), At(1330.f, BankY + 230.f), 160.f, 6);
	AddPerson(TEXT("C"), At(-3340.f, -130.f), -40.f, 9);
	AddPerson(TEXT("B"), At(2860.f, -140.f), -140.f, 4);
	AddPerson(TEXT("L"), At(2760.f, BankY + 520.f), -150.f, 12);
	AddPerson(TEXT("D"), At(-900.f, 1130.f), -45.f, 7);
	UE_LOG(LogParagonWorld, Display, TEXT("The Last Crossing: the landing stands at %s"), *Origin.ToCompactString());
	return true;
}

int32 APWCrossing::Chapter() const
{
	if (State.IsDone()) { return Arc.MissionIds.Num(); }
	const FPWArcNode* Node = Arc.FindNode(State.Node);
	return Node ? Arc.MissionIds.IndexOfByKey(Node->Mission) : 0;
}

FName APWCrossing::ResolveAnchor(FName Anchor) const
{
	// Longstrike waits at the winch when the ramp was saved, at the bus shelter when it was not.
	if (Anchor == FName(TEXT("Meeting"))) { return State.Get(TEXT("ramp")) == TEXT("braced") ? FName(TEXT("Ramp")) : FName(TEXT("Depot")); }
	return Anchor;
}

bool APWCrossing::IsWreckShown() const
{
	return Wreck && Wreck->IsVisible();
}

bool APWCrossing::IsRampShut() const
{
	const FString Ramp = State.Get(TEXT("ramp"));
	return Ramp == TEXT("cargo") || Ramp == TEXT("timeout");
}

void APWCrossing::OnNode(FName NodeId, bool bFresh)
{
	const int32 Now = Chapter();
	static const FName Before[] = { FName(TEXT("offer")), FName(TEXT("later")) };
	const bool bHit = IsStarted() && (Now > 0 || !(NodeId == Before[0] || NodeId == Before[1]));
	// The empty boat is on the ramp from the moment it hits until the minute turns; what it bent stays bent.
	const bool bGone = Now > 1 || NodeId == FName(TEXT("dent"));
	if (Wreck) { Wreck->SetVisibility(bHit && !bGone); }
	if (BentRail) { BentRail->SetVisibility(bHit); }
	if (Float) { Float->SetVisibility(State.Get(TEXT("ramp")) == TEXT("cargo")); }
	for (UStaticMeshComponent* Piece : Barricade)
	{
		if (!Piece) { continue; }
		Piece->SetVisibility(IsRampShut());
		Piece->SetCollisionEnabled(IsRampShut() && Piece->GetStaticMesh() && Piece != Barricade.Last() ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
	// One of each person, wherever the story has them.
	const bool bRail = NodeId == FName(TEXT("close"));
	MovePerson(TEXT("J"), bRail ? At(1000.f, BankY + 260.f) : At(420.f, -1180.f), bRail ? -60.f : -135.f);
	if (Now >= 3) { MovePerson(TEXT("F"), At(3440.f, -40.f), -150.f); }
	else { MovePerson(TEXT("F"), At(1330.f, BankY + 230.f), 160.f); }
	if (APWPedestrian* Pilot = ByKey.FindRef(TEXT("L")).Get())
	{
		const bool bHere = Now >= 4 && NodeId != FName(TEXT("tool"));
		Pilot->SetActorHiddenInGame(!bHere);
		if (IsRampShut()) { MovePerson(TEXT("L"), At(4060.f, -1120.f), 170.f); }
		else { MovePerson(TEXT("L"), At(2760.f, BankY + 520.f), -150.f); }
	}
}

void APWCrossing::OnCut(FName Sequence, int32 Cut)
{
	// "Six": the boat that was never there is gone between one shot and the next.
	if (Sequence == FName(TEXT("C03")) && Cut >= 1 && Wreck) { Wreck->SetVisibility(false); }
}

bool APWCrossing::StageShot(FName Sequence, int32 Cut, FVector& Eye, FVector& Aim) const
{
	const FVector Boat = At(1480.f, BankY - 1300.f, 160.f);
	if (Sequence == FName(TEXT("C01")) && Cut == 1)
	{
		// The impact, from the locked shore side.
		Eye = At(600.f, BankY + 520.f, 230.f);
		Aim = Boat;
		return true;
	}
	if (Sequence == FName(TEXT("C01")) && Cut == 2)
	{
		// And across the water, the same boat, whole.
		Eye = At(-300.f, BankY + 300.f, 260.f);
		Aim = At(-500.f, BankY - 2900.f, 200.f);
		return true;
	}
	if (Sequence == FName(TEXT("C03")) && Cut <= 1)
	{
		Eye = At(Cut == 0 ? 520.f : 900.f, BankY + 440.f, Cut == 0 ? 260.f : 190.f);
		Aim = Boat;
		return true;
	}
	return false;
}

bool APWCrossing::IsCueDue(const FPWArcAmbient& Cue, const AActor* Hero) const
{
	const FName Node = State.Node;
	const int32 Now = Chapter();
	const bool bWaiting = IsStarted() && AreLinesDone();
	if (Cue.Trigger == TEXT("near_idle")) { return bWaiting && Node == FName(TEXT("near")) && GetIdle() > 16.f; }
	if (Cue.Trigger == TEXT("idle_before_interview")) { return bWaiting && Node == FName(TEXT("counter")) && GetIdle() > 12.f; }
	if (Cue.Trigger == TEXT("idle_pilot")) { return bWaiting && (Node == FName(TEXT("onRamp")) || Node == FName(TEXT("atBus"))) && GetIdle() > 12.f; }
	if (Cue.Trigger == TEXT("idle_before_decision")) { return bWaiting && Node == FName(TEXT("decision")) && GetIdle() > 12.f; }
	if (Cue.Trigger == TEXT("reenter_until_consent")) { return bWaiting && Now == 4 && State.Get(TEXT("ratchet")) == TEXT("returned") && GetIdle() > 20.f; }
	// Once a place's part is played, the people there have something else to say to a hero who comes by.
	if (Cue.Trigger == TEXT("idle_after")) { return Now > (Cue.Anchor == FName(TEXT("Cold")) ? 2 : 3); }
	if (Cue.Trigger == TEXT("kmrv_before")) { return IsStarted() && Now < 5; }
	if (Cue.Trigger == TEXT("return_after") || Cue.Trigger == TEXT("kmrv_after") || Cue.Trigger == TEXT("after_A01")) { return State.IsDone(); }
	// (Not played: the two public-event waits, and the retry lines for a miss the game does not yet let the hero make.)
	return false;
}
