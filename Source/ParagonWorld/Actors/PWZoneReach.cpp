// Mercy's Reach: the eleven districts built round Thornwind Canyon, each from the packs that suit it. Everything here
// stands on the pack level's flat floor, and none of it is there without its pack: the country is then rock and scrub.
#include "Actors/PWZoneBuilder.h"
#include "Actors/PWCityLife.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PWAssetSettings.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/Paths.h"
#include "ParagonWorld.h"

namespace
{
	// The pack level's floor (its top).
	const float ReachFloor = 100.f;

	// Ground the districts are built on, which loose rock, mesas and buttes keep off: X, Y, radius.
	const float ReachBuilt[][3] = {
		{ -18000.f, -38000.f, 12500.f },	// Northbank
		{ -44000.f, -42000.f, 6500.f },		// Juniper Flats' drive-in
		{ -60000.f, -51000.f, 9500.f },		// Ironwood
		{ 17500.f, -78500.f, 11000.f },		// The Old Works
		{ 43000.f, -36500.f, 9500.f }, { 56000.f, -37000.f, 6000.f },	// Blackglass Station and its line
		{ -6000.f, -87000.f, 10500.f },		// The Drowned Mile
		{ 46000.f, -75000.f, 10500.f },		// Crown Mesa
	};

	const TCHAR* const BayKit = TEXT("/Game/Waterfront_Baywalk/Meshes/");
	const TCHAR* const DamKit = TEXT("/Game/Dam_city/Meshes/");
	const TCHAR* const BrutKit = TEXT("/Game/Abandonned_Brutalist/Meshes/");
	const TCHAR* const BaseKit = TEXT("/Game/Mountain_base/Meshes/");
	const TCHAR* const MillKit = TEXT("/Game/Old_Windmill/Meshes/");
	const TCHAR* const BunkKit = TEXT("/Game/Bunker/Meshes/");
	const TCHAR* const AlpKit = TEXT("/Game/Alpine_Mountains_Villa/Meshes/");
	const TCHAR* const WoodKit = TEXT("/Game/Forest_village/Meshes/");
}

bool APWZoneCanyon::IsBuiltOn(float X, float Y, float Margin)
{
	for (const float* Place : ReachBuilt)
	{
		if (FMath::Square(Place[0] - X) + FMath::Square(Place[1] - Y) < FMath::Square(Place[2] + Margin)) { return true; }
	}
	return false;
}

void APWZoneCanyon::Districts(TFunctionRef<bool(float X, float Y, float Room)> Taken)
{
	UWorld* World = GetWorld();
	FRandomStream Dice(9051);
	FCollisionObjectQueryParams Solid;
	Solid.AddObjectTypesToQuery(ECC_WorldStatic);
	// Only the bare floor is built on: never the pack's own massif.
	auto OnFloor = [this, World, &Solid](float X, float Y)
	{
		FHitResult Hit;
		return World->LineTraceSingleByObjectType(Hit, FVector(X, Y, 60000.f), FVector(X, Y, -2000.f), Solid, FCollisionQueryParams(NAME_None, false, this)) && Hit.ImpactPoint.Z < ReachFloor + 60.f;
	};
	TMap<FString, UHierarchicalInstancedStaticMeshComponent*> Kits;
	TMap<FString, UStaticMesh*> Shapes;
	auto Shape = [&Shapes](const TCHAR* Pack, const TCHAR* Name) -> UStaticMesh*
	{
		const FString Path = FString(Pack) + Name;
		if (UStaticMesh** Have = Shapes.Find(Path)) { return *Have; }
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetCleanFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
		Shapes.Add(Path, Mesh);
		return Mesh;
	};
	// One piece, by the middle of its box: its foot stands Lift above the floor. Nothing is set down off the floor.
	auto Put = [this, &Kits, &Shape, &OnFloor](const TCHAR* Pack, const TCHAR* Name, float X, float Y, float Yaw, const FVector& Scale, float Lift, bool bSolid) -> bool
	{
		UStaticMesh* Mesh = Shape(Pack, Name);
		if (!Mesh || !OnFloor(X, Y)) { return false; }
		const FString Key = FString(Pack) + Name + (bSolid ? TEXT("+") : TEXT("-"));
		UHierarchicalInstancedStaticMeshComponent* Kit = Kits.FindRef(Key);
		if (!Kit)
		{
			Kit = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Kit->SetStaticMesh(Mesh);
			Kit->SetMobility(EComponentMobility::Movable);
			Kit->SetupAttachment(RootComponent);
			Kit->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
			Kit->SetCanEverAffectNavigation(bSolid);
			if (!bSolid) { Kit->SetCullDistances(30000, 42000); }
			Kit->RegisterComponent();
			Kits.Add(Key, Kit);
		}
		const FBox Box = Mesh->GetBoundingBox();
		const FRotator Turn(0.f, Yaw, 0.f);
		const FVector Middle = Turn.RotateVector(FVector(Box.GetCenter().X * Scale.X, Box.GetCenter().Y * Scale.Y, 0.f));
		Kit->AddInstance(FTransform(Turn, FVector(X - Middle.X, Y - Middle.Y, ReachFloor + Lift - Scale.Z * Box.Min.Z), Scale), true);
		++DistrictPieces;
		return true;
	};
	// A sheet of water, by its middle and size in centimetres. Nobody stands on it: the floor under it is the bed.
	auto Water = [this, &Shape](float X, float Y, float Yaw, float Long, float Wide, float Lift)
	{
		UStaticMesh* Mesh = Shape(MillKit, TEXT("Water/SM_water_plane"));
		if (!Mesh) { Mesh = Shape(BayKit, TEXT("Water/SM_water_plane")); }
		if (!Mesh) { return; }
		UStaticMeshComponent* Sheet = NewObject<UStaticMeshComponent>(this);
		Sheet->SetStaticMesh(Mesh);
		Sheet->SetMobility(EComponentMobility::Movable);
		Sheet->SetupAttachment(RootComponent);
		Sheet->SetCollisionProfileName(TEXT("NoCollision"));
		Sheet->SetCanEverAffectNavigation(false);
		Sheet->SetCastShadow(false);
		Sheet->RegisterComponent();
		Sheet->SetWorldTransform(FTransform(FRotator(0.f, Yaw, 0.f), FVector(X, Y, ReachFloor + Lift), FVector(Long / 10000.f, Wide / 10000.f, 1.f)));
		++Pools;
	};
	const FVector One(1.f);

	// --- Northbank: a street of houses with the council cinema at its west end. ---
	{
		const float Street = -38000.f;
		for (int32 i = 0; i < 7; ++i)
		{
			const float X = -10500.f - i * 2300.f;
			Put(BayKit, TEXT("Small_house/SM_small_house"), X, Street + 1750.f, 180.f, FVector(1.6f), 0.f, true);
			Put(BayKit, TEXT("Small_house/SM_small_house"), X - 600.f, Street - 1750.f, 0.f, FVector(1.6f), 0.f, true);
			Put(BayKit, TEXT("Lamp/SM_streetlamp"), X + 1150.f, Street + ((i % 2) ? 560.f : -560.f), 0.f, FVector(1.5f), 0.f, false);
			Put(BayKit, (i % 2) ? TEXT("Pot/SM_pot_01") : TEXT("Pot/SM_pot_04"), X + 1150.f, Street + ((i % 2) ? -620.f : 620.f), i * 40.f, FVector(1.2f), 0.f, true);
			if (i % 2) { Put(BayKit, TEXT("Bench/SM_bench_01"), X - 1100.f, Street + 600.f, 180.f, One, 0.f, true); }
			Put(BayKit, (i % 2) ? TEXT("Tree/SM_palm_tree_01") : TEXT("Tree/SM_palm_tree_02"), X + 1150.f, Street + ((i % 2) ? 2500.f : -2500.f), i * 70.f, FVector(1.1f), -10.f, false);
		}
		// (The road itself: boards, since the floor cannot be painted.)
		for (int32 i = 0; i < 14; ++i) { Put(BayKit, TEXT("Wood_floor/SM_wood_plank_floor_03"), -9200.f - i * 1275.f, Street, 0.f, FVector(1.f, 0.9f, 1.f), 0.f, false); }
		Put(AlpKit, TEXT("Modules/SM_House_body"), -29500.f, Street, 90.f, FVector(0.55f), 0.f, true);
		Put(BayKit, TEXT("Arbour/SM_arbour_04"), -27000.f, Street, 90.f, FVector(1.5f), 0.f, true);
		Put(DamKit, TEXT("Plant_pot/SM_circular_garden"), -7000.f, Street, 0.f, FVector(0.7f), 0.f, true);
		Put(BayKit, TEXT("Tree/SM_palm_tree_02"), -7000.f, Street, 0.f, FVector(1.3f), 20.f, false);
	}

	// --- Juniper Flats: the drive-in south of the mill, and junipers over the flats. ---
	{
		const FVector2D Lot(-44000.f, -41500.f);
		Put(BrutKit, TEXT("Modules/Walls/SM_large_wall"), Lot.X, Lot.Y - 4200.f, 0.f, FVector(0.5f, 1.5f, 0.7f), 0.f, true);
		for (int32 Row = 0; Row < 4; ++Row)
		{
			for (int32 i = 0; i < 7; ++i)
			{
				Put(MillKit, TEXT("Beam/SM_beam_04"), Lot.X - 3000.f + i * 1000.f + 190.f, Lot.Y - 2200.f + Row * 1100.f, 0.f, FVector(1.f, 1.f, 0.45f), 0.f, false);
			}
		}
		// Cars left in the rows since the last night (the city pack's; none without it).
		const TArray<FPWCityCarLook>& Looks = UPWAssetSettings::Get()->CityLife.Cars;
		for (int32 i = 0; Looks.Num() > 0 && i < 9; ++i)
		{
			const FPWCityCarLook& Look = Looks[i % Looks.Num()];
			bool bPaint = Look.Mesh.LoadSynchronous() != nullptr;
			for (const TSoftObjectPtr<UMaterialInterface>& Paint : Look.Materials) { bPaint = bPaint && Paint.LoadSynchronous() != nullptr; }
			const float X = Lot.X - 3000.f + ((i * 3) % 7) * 1000.f - 260.f, Y = Lot.Y - 2200.f + (i % 4) * 1100.f;
			if (!bPaint || !OnFloor(X, Y)) { continue; }
			FActorSpawnParameters How;
			How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (APWCityCar* Car = World->SpawnActor<APWCityCar>(APWCityCar::StaticClass(), FTransform(FRotator(0.f, -90.f + Dice.FRandRange(-6.f, 6.f), 0.f), FVector(X, Y, ReachFloor)), How))
			{
				Car->Setup(Look);
				Car->SetLamps(false, false, 0.f);
				++ParkedCars;
			}
		}
		Put(BayKit, TEXT("Small_house/SM_small_house"), Lot.X + 4300.f, Lot.Y + 3000.f, 180.f, One, 0.f, true);
		for (int32 i = 0; i < 30; ++i)
		{
			// (The lot's fence, open on the north side where the track comes in.)
			const float Along = (-4600.f + i * 235.f) * 0.75f;
			Put(MillKit, TEXT("Woodplank/SM_fence_01"), Lot.X - 4700.f, Lot.Y + Along, 90.f, One, 0.f, true);
			Put(MillKit, TEXT("Woodplank/SM_fence_02"), Lot.X + 5200.f, Lot.Y + Along - 600.f, 90.f, One, 0.f, true);
		}
		for (int32 i = 0; i < 46; ++i)
		{
			const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = FMath::Sqrt(Dice.FRand()) * 13000.f;
			const float X = -41000.f + FMath::Cos(Turn) * Out, Y = -33000.f + FMath::Sin(Turn) * Out;
			if (FVector2D::Distance(FVector2D(X, Y), Lot) < 5600.f) { continue; }
			Put(BrutKit, (i % 2) ? TEXT("Tree/SM_pine_tree_Var_02") : TEXT("Tree/SM_pine_tree_Var_01"), X, Y, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(0.55f, 0.85f)), -10.f, false);
		}
	}

	// --- Copper Ridge: two fences from the grazing war, and the one gate both crews used. ---
	{
		for (int32 Line = 0; Line < 2; ++Line)
		{
			const float Y = -13200.f - Line * 620.f;
			for (float X = -69000.f; X < -37000.f; X += 235.f)
			{
				if (FMath::Abs(X + 52300.f) < 520.f) { continue; }
				Put(MillKit, Line ? TEXT("Woodplank/SM_fence_03") : TEXT("Woodplank/SM_fence_01"), X, Y, 0.f, One, 0.f, true);
			}
			Put(MillKit, TEXT("Beam/SM_beam_03"), -52850.f, Y, 0.f, FVector(1.f, 1.f, 0.5f), 0.f, true);
			Put(MillKit, TEXT("Beam/SM_beam_03"), -51750.f, Y, 0.f, FVector(1.f, 1.f, 0.5f), 0.f, true);
		}
		Put(WoodKit, TEXT("Kit/SM_small_wood_building"), -63500.f, -17500.f, 30.f, FVector(1.3f), 0.f, true);
		Put(MillKit, TEXT("Small_props/SM_barrel_group_01"), -62000.f, -16600.f, 0.f, FVector(1.4f), 0.f, true);
		Put(MillKit, TEXT("Small_props/SM_barrel_group_01"), -51500.f, -14400.f, 80.f, FVector(1.4f), 0.f, true);
	}

	// --- The Narrows: the river down the draw, the rescue hut at its mouth, and Mercy Dam shutting its head. ---
	{
		static const FVector2D Path[] = { FVector2D(-18000.f, -50000.f), FVector2D(-30000.f, -58000.f), FVector2D(-28000.f, -72000.f), FVector2D(-40000.f, -82000.f), FVector2D(-54000.f, -80000.f), FVector2D(-62000.f, -90000.f) };
		// The river: short sheets laid along a curve through the draw's turns, so it bends instead of cornering,
		// with reeds on its banks.
		{
			TArray<FVector2D> Bed;
			const int32 Turns = UE_ARRAY_COUNT(Path);
			for (int32 Leg = 0; Leg + 1 < Turns; ++Leg)
			{
				const FVector2D A = Path[Leg], B = Path[Leg + 1];
				const FVector2D TA = (B - Path[FMath::Max(Leg - 1, 0)]) * 0.5f, TB = (Path[FMath::Min(Leg + 2, Turns - 1)] - A) * 0.5f;
				const int32 Steps = FMath::Max(2, FMath::RoundToInt32(FVector2D::Distance(A, B) / 2200.f));
				for (int32 k = 0; k < Steps; ++k) { Bed.Add(FMath::CubicInterp(A, TA, B, TB, float(k) / Steps)); }
			}
			Bed.Add(Path[Turns - 1]);
			// Our own water, in one piece from the pool under Mercy Dam down to the rescue hut. (Without it, the pack's sheets.)
			bool bOurs = false;
			{
				TArray<FVector> Line;
				for (int32 i = 0; i + 2 < Bed.Num(); ++i)
				{
					const FVector2D Dir = (Bed[i + 1] - Bed[i]).GetSafeNormal(), Mid = (Bed[i] + Bed[i + 1]) * 0.5f + FVector2D(-Dir.Y, Dir.X) * 2500.f;
					Line.Add(FVector(Mid, 750.f));
				}
				const FVector2D Mouth = FVector2D(Line[0]) - (FVector2D(Line[1]) - FVector2D(Line[0])).GetSafeNormal() * 900.f;
				Line.Insert(FVector(Mouth, -200.f), 0);
				const FVector2D Up = (Path[5] - Path[4]).GetSafeNormal(), Pool = Path[5] + FVector2D(-Up.Y, Up.X) * 1500.f;
				Line.Add(FVector(Pool, 2100.f));
				Line.Add(FVector(Pool + Up * 2300.f, 1900.f));
				Line.Add(FVector(Pool + Up * 3300.f, -200.f));
				bOurs = Ribbon(Line, ReachFloor + 7.f, -110.f, 1.f);
				Pools += bOurs ? 1 : 0;
			}
			for (int32 i = 0; i + 1 < Bed.Num(); ++i)
			{
				const FVector2D Along = Bed[i + 1] - Bed[i];
				const float Length = Along.Size();
				if (Length < 1.f) { continue; }
				const FVector2D Dir = Along / Length, Across(-Dir.Y, Dir.X);
				const FVector2D Mid = (Bed[i] + Bed[i + 1]) * 0.5f + Across * 2500.f;
				if (!bOurs) { Water(Mid.X, Mid.Y, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), Length + 900.f, 1500.f, 7.f); }
				for (int32 Side = -1; Side <= 1; Side += 2)
				{
					const FVector2D Bank = Mid + Across * (Side * Dice.FRandRange(820.f, 1050.f)) + Dir * Dice.FRandRange(-900.f, 900.f);
					Put(BayKit, (i % 3) ? TEXT("Beach_Plants/SM_Plant_02") : TEXT("Beach_Plants/SM_Plant_01"), Bank.X, Bank.Y, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(1.1f, 1.8f)), 0.f, false);
				}
			}
		}
		// The still pool at its mouth: a rounded one, of our own water.
		{
			static const FVector2D Round[] = { FVector2D(-1980.f, -225.f), FVector2D(-1530.f, 825.f), FVector2D(-900.f, 1320.f), FVector2D(0.f, 1500.f), FVector2D(900.f, 1320.f), FVector2D(1530.f, 825.f), FVector2D(1980.f, -225.f) };
			TArray<FVector> Line;
			for (const FVector2D& Bit : Round) { Line.Add(FVector(-15500.f + Bit.X, -47500.f, Bit.Y)); }
			if (Ribbon(Line, ReachFloor + 7.f, 0.f, 0.45f)) { ++Pools; }
			else { Water(-15500.f, -47500.f, 0.f, 3600.f, 3000.f, 7.f); }
		}
		// The rescue hut, on the bank across from the water, with its boat pulled up.
		{
			const FVector2D Dir = (Path[1] - Path[0]).GetSafeNormal(), Across(-Dir.Y, Dir.X);
			const FVector2D Hut = Path[0] + Dir * 5200.f - Across * 2500.f, Slip = Path[0] + Dir * 5200.f + Across * 1500.f;
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			Put(BayKit, TEXT("Small_house/SM_small_house"), Hut.X, Hut.Y, Yaw, FVector(1.2f), 0.f, true);
			Put(BayKit, TEXT("Boat/SM_boat"), Slip.X, Slip.Y, Yaw + 90.f, FVector(0.8f), 0.f, true);
			Put(BayKit, TEXT("Lamp/SM_streetlamp"), Hut.X + Across.X * 900.f, Hut.Y + Across.Y * 900.f, 0.f, FVector(1.5f), 0.f, false);
			Put(DamKit, TEXT("Small_props/Sm_crate_group"), Hut.X + Dir.X * 900.f, Hut.Y + Dir.Y * 900.f, Yaw, FVector(1.2f), 0.f, true);
		}
		// Mercy Dam.
		{
			const FVector2D Dir = (Path[5] - Path[4]).GetSafeNormal(), Across(-Dir.Y, Dir.X);
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
			const FVector2D Wall = Path[5] + Dir * 4200.f;
			if (UStaticMesh* Mesh = Shape(DamKit, TEXT("Dam/SM_dam_02")))
			{
				// (Set down whole, without the floor's edge check: it is the country's wall here.)
				UStaticMeshComponent* Big = NewObject<UStaticMeshComponent>(this);
				Big->SetStaticMesh(Mesh);
				Big->SetMobility(EComponentMobility::Movable);
				Big->SetupAttachment(RootComponent);
				Big->SetCollisionProfileName(TEXT("BlockAll"));
				Big->SetCanEverAffectNavigation(false);
				Big->RegisterComponent();
				const float Scale = 0.32f;
				Big->SetWorldTransform(FTransform(FRotator(0.f, Yaw - 90.f, 0.f), FVector(Wall.X, Wall.Y, ReachFloor - Scale * Mesh->GetBoundingBox().Min.Z - 600.f), FVector(Scale)));
				++DistrictPieces;
				++Dams;
			}
			// (Our own river already widens into the pool under the wall.)
			if (WaterPieces == 0) { Water(Path[5].X + Across.X * 1500.f, Path[5].Y + Across.Y * 1500.f, Yaw, 5200.f, 4200.f, 7.f); }
			for (int32 i = -3; i <= 3; ++i)
			{
				const FVector2D Foot = Path[5] + Dir * 2300.f + Across * (i * 1700.f);
				Put(BaseKit, TEXT("Module_interior/SM_big_pillar"), Foot.X, Foot.Y, Yaw, FVector(0.9f, 0.9f, 0.75f), 0.f, true);
				if (i % 2) { Put(DamKit, TEXT("Column/SM_column_light"), Foot.X - Dir.X * 900.f, Foot.Y - Dir.Y * 900.f, Yaw + 180.f, FVector(0.4f), 0.f, true); }
			}
			const FVector2D Keeper = Path[5] - Dir * 2600.f - Across * 3000.f;
			Put(WoodKit, TEXT("Kit/SM_small_wood_building"), Keeper.X, Keeper.Y, Yaw + 20.f, FVector(1.4f), 0.f, true);
			Put(MillKit, TEXT("Small_props/SM_barrel_group_01"), Keeper.X + Dir.X * 800.f, Keeper.Y + Dir.Y * 800.f, Yaw, FVector(1.3f), 0.f, true);
			const FVector2D Lift = Path[4] + Dir * 9000.f - Across * 2700.f;
			Put(DamKit, TEXT("Lift/SM_lift_entrance_02"), Lift.X, Lift.Y, Yaw + 90.f, FVector(0.6f), 0.f, true);
			Put(DamKit, TEXT("Column/SM_column_light"), Lift.X + Dir.X * 1500.f, Lift.Y + Dir.Y * 1500.f, Yaw, FVector(0.5f), 0.f, true);
			Put(DamKit, TEXT("Pipes/SM_pipe_09"), Lift.X - Dir.X * 2200.f, Lift.Y - Dir.Y * 2200.f, Yaw + 90.f, One, 0.f, true);
		}
	}

	// --- Ironwood: the landing strip, the seed sheds and the grove. ---
	{
		const float StripX = -61000.f;
		for (int32 i = 0; i < 17; ++i)
		{
			const float Y = -43000.f - i * 1000.f;
			// (Weathered boards, as the town's street is laid: the concrete floor read as pale blue under this sky.)
			if (i % 2 == 0 && !Put(BayKit, TEXT("Wood_floor/SM_wood_plank_floor_03"), StripX, Y - 500.f, 90.f, FVector(1.05f, 1.55f, 1.f), 0.f, false))
			{
				for (int32 k = 0; k < 4; ++k) { Put(BrutKit, TEXT("Modules/Floor/SM_floor_01"), StripX + ((k & 1) ? 500.f : -500.f), Y - ((k & 2) ? 1000.f : 0.f), 0.f, One, -292.f, true); }
			}
			Put(BayKit, TEXT("Lamp/SM_small_lamp"), StripX - 1120.f, Y, 0.f, FVector(3.f), 0.f, false);
			Put(BayKit, TEXT("Lamp/SM_small_lamp"), StripX + 1120.f, Y, 0.f, FVector(3.f), 0.f, false);
		}
		Put(BaseKit, TEXT("Small_ship/SM_ship_02"), StripX, -57500.f, 180.f, One, 10.f, true);
		Put(DamKit, TEXT("Antennas/SM_antenna_04"), StripX + 2600.f, -42500.f, 0.f, FVector(0.6f), 0.f, true);
		for (int32 i = 0; i < 3; ++i)
		{
			const float Y = -45500.f - i * 2700.f;
			Put(WoodKit, TEXT("Kit/SM_small_wood_building"), -56500.f, Y, 90.f + i * 12.f, FVector(1.9f), 0.f, true);
			Put(BaseKit, (i % 2) ? TEXT("Crates_props/SM_crate_group_02") : TEXT("Crates_props/SM_crate_group_03"), -58000.f, Y + 500.f, i * 50.f, FVector(1.2f), 0.f, true);
			Put(BaseKit, TEXT("Crates_props/SM_crate_07"), -58100.f, Y - 800.f, 90.f + i * 20.f, One, 0.f, true);
		}
		for (int32 i = 0; i < 14; ++i)
		{
			const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = 800.f + FMath::Sqrt(Dice.FRand()) * 3300.f;
			Put(BrutKit, (i % 3) ? TEXT("Tree/SM_tree_01") : TEXT("Tree/SM_tree_02"), -54000.f + FMath::Cos(Turn) * Out, -55500.f + FMath::Sin(Turn) * Out, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(0.8f, 1.2f)), -15.f, false);
		}
	}

	// --- The Old Works: two roofless halls, the stacks, the pipe run and the union kitchen. ---
	{
		// A hall of ten-metre wall pieces: where its middle is, which way it runs, and how many pieces long.
		auto Hall = [&Put, &One](float X, float Y, float Yaw, int32 Long)
		{
			const FRotator Turn(0.f, Yaw, 0.f);
			auto At = [&Turn, X, Y](float Along, float Side) { const FVector Off = Turn.RotateVector(FVector(Along, Side, 0.f)); return FVector2D(X + Off.X, Y + Off.Y); };
			static const TCHAR* const Walls[] = { TEXT("Modules/Walls/SM_wall_05"), TEXT("Modules/Walls/SM_wall_04"), TEXT("Modules/Walls/SM_wall_06"), TEXT("Modules/Walls/SM_wall_03") };
			for (int32 i = 0; i < Long; ++i)
			{
				const float Along = (i - (Long - 1) * 0.5f) * 1000.f;
				// (A piece missing here and there: the works have stood empty a long time.)
				if (i != 1) { const FVector2D P = At(Along, 1000.f); Put(BrutKit, Walls[i % 4], P.X, P.Y, Yaw, One, 0.f, true); }
				if (i != Long - 2) { const FVector2D P = At(Along, -1000.f); Put(BrutKit, Walls[(i + 2) % 4], P.X, P.Y, Yaw + 180.f, One, 0.f, true); }
				if (i % 2 == 0) { const FVector2D P = At(Along, 0.f); Put(BrutKit, TEXT("Modules/Pillars/SM_pillar_03"), P.X, P.Y, Yaw, FVector(1.5f, 1.5f, 1.f), 0.f, true); }
			}
			const FVector2D End = At(-Long * 500.f, 0.f), Door = At(Long * 500.f, 0.f);
			Put(BrutKit, TEXT("Modules/Walls/SM_wall_03"), End.X, End.Y, Yaw + 90.f, FVector(2.f, 1.f, 1.f), 0.f, true);
			Put(BrutKit, TEXT("Modules/Entrance/SM_entrance_01"), Door.X, Door.Y, Yaw + 90.f, FVector(2.f, 1.f, 1.f), 0.f, true);
			static const TCHAR* const Machines[] = { TEXT("Machines/SM_machine_05"), TEXT("Machines/SM_machine_16"), TEXT("Machines/SM_machine_06") };
			for (int32 i = 0; i < Long - 1; i += 2)
			{
				const FVector2D P = At((i - (Long - 2) * 0.5f) * 1000.f + 500.f, (i % 4) ? 450.f : -450.f);
				Put(BunkKit, Machines[(i / 2) % 3], P.X, P.Y, Yaw, FVector(1.4f), 0.f, true);
			}
		};
		Hall(10000.f, -81500.f, 0.f, 5);
		Hall(22500.f, -73000.f, 90.f, 4);
		Put(BrutKit, TEXT("Modules/Walls/SM_large_wall"), 17500.f, -87200.f, 0.f, FVector(0.62f, 1.f, 0.62f), 0.f, true);
		Put(BrutKit, TEXT("Modules/Walls/SM_large_wall"), 27800.f, -79500.f, 90.f, FVector(0.5f, 1.f, 0.55f), 0.f, true);
		Put(BaseKit, TEXT("Tower/SM_tower"), 27000.f, -86000.f, 0.f, FVector(0.2f, 0.2f, 0.26f), 0.f, true);
		Put(BaseKit, TEXT("Tower/SM_tower"), 17800.f, -84200.f, 40.f, FVector(0.15f, 0.15f, 0.22f), 0.f, true);
		for (int32 i = 0; i < 5; ++i) { Put(DamKit, TEXT("Pipes/SM_pipe_09"), 12500.f + i * 1966.f, -78300.f, 90.f, One, 0.f, true); }
		Put(DamKit, TEXT("Antennas/SM_antenna_04"), 9500.f, -85500.f, 0.f, FVector(0.8f), 0.f, true);
		// The union kitchen, with its tables out front.
		Put(BayKit, TEXT("Small_house/SM_small_house"), 17500.f, -69500.f, 0.f, FVector(1.5f), 0.f, true);
		for (int32 i = 0; i < 4; ++i)
		{
			Put(BayKit, TEXT("Chair/SM_table_02"), 15400.f + i * 1300.f, -71200.f, 0.f, FVector(1.3f), 0.f, true);
			Put(BayKit, TEXT("Bench/SM_bench_02"), 15400.f + i * 1300.f, -71580.f, 0.f, One, 0.f, true);
		}
		static const TCHAR* const Stores[] = { TEXT("Crates_props/SM_crate_group_02"), TEXT("Crates_props/SM_crate_07"), TEXT("Crates_props/SM_crate_group_03"), TEXT("Crates_props/SM_crate_05") };
		static const FVector2D Yards[] = { FVector2D(14000.f, -76000.f), FVector2D(23000.f, -82000.f) };
		for (int32 i = 0; i < 26; ++i)
		{
			const float X = Dice.FRandRange(8500.f, 26500.f), Y = Dice.FRandRange(-86000.f, -70500.f);
			if (FVector2D::Distance(FVector2D(X, Y), Yards[0]) < 2300.f || FVector2D::Distance(FVector2D(X, Y), Yards[1]) < 2300.f) { continue; }
			Put(BaseKit, Stores[i % 4], X, Y, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(1.f, 1.5f)), 0.f, true);
		}
		for (int32 i = 0; i < 9; ++i) { Put(BrutKit, TEXT("Tree/SM_pine_tree_Var_01"), Dice.FRandRange(7000.f, 28000.f), Dice.FRandRange(-88500.f, -68000.f), Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(0.6f, 0.9f)), -10.f, false); }
	}

	// --- Blackglass Station: the line, the platform and its shelters, the signal posts and the freight yard. ---
	{
		const float Line = -37000.f;
		for (int32 Track = 0; Track < 2; ++Track)
		{
			const float Y = Line - Track * 2300.f, From = Track ? 36000.f : 30000.f, To = Track ? 56000.f : 61500.f;
			for (float X = From; X < To; X += 929.f)
			{
				Put(MillKit, TEXT("Beam/SM_beam_02"), X, Y + 75.f, 90.f, One, 14.f, false);
				Put(MillKit, TEXT("Beam/SM_beam_02"), X, Y - 75.f, 90.f, One, 14.f, false);
			}
			for (float X = From; X < To; X += 160.f) { Put(MillKit, TEXT("Wood_plank/SM_wood_planks_small"), X, Y, 0.f, FVector(0.3f, 1.1f, 1.4f), 0.f, false); }
		}
		for (int32 i = 0; i < 12; ++i)
		{
			const float X = 37500.f + i * 1000.f;
			Put(BayKit, TEXT("Baywalk_ground/SM_floor_02"), X, Line + 730.f, 0.f, One, -960.f, true);
			if (i % 3 == 1) { Put(BayKit, TEXT("Lamp/SM_streetlamp"), X, Line + 1120.f, 0.f, FVector(1.5f), 40.f, false); }
			if (i % 4 == 2) { Put(BayKit, TEXT("Bench/SM_double_bench"), X + 500.f, Line + 800.f, 0.f, One, 40.f, true); }
		}
		for (int32 i = 0; i < 3; ++i) { Put(BayKit, TEXT("Arbour/SM_arbour_04"), 39500.f + i * 3500.f, Line + 780.f, 0.f, FVector(1.f, 0.9f, 1.f), 40.f, true); }
		Put(BayKit, TEXT("Small_house/SM_small_house"), 41000.f, Line + 2700.f, 0.f, FVector(1.8f), 0.f, true);
		Put(BayKit, TEXT("Small_house/SM_small_house"), 45500.f, Line + 2700.f, 0.f, FVector(1.8f), 0.f, true);
		Put(DamKit, TEXT("Column/SM_column_light"), 36200.f, Line + 700.f, 90.f, FVector(0.45f), 0.f, true);
		Put(DamKit, TEXT("Column/SM_column_light"), 50600.f, Line - 1150.f, -90.f, FVector(0.45f), 0.f, true);
		Put(BrutKit, TEXT("Modules/Entrance/SM_entrance_01"), 60800.f, Line, 90.f, FVector(1.2f, 1.6f, 1.f), 0.f, true);
		// (Freight left standing in the yard, two high in places.)
		for (int32 i = 0; i < 7; ++i)
		{
			const float X = 37500.f + i * 2600.f;
			if (FMath::Abs(X - 48000.f) < 2700.f) { continue; }
			Put(BaseKit, TEXT("Crates_props/SM_crate_07"), X, Line - 4100.f, (i % 2) ? 4.f : -3.f, FVector(2.5f), 0.f, true);
			if (i % 3 == 0) { Put(BaseKit, TEXT("Crates_props/SM_crate_07"), X + 200.f, Line - 4100.f, 8.f, FVector(2.5f), 518.f, true); }
		}
		for (int32 i = 0; i < 8; ++i) { Put(DamKit, (i % 2) ? TEXT("Small_props/SM_group_03") : TEXT("Small_props/Sm_crate_group"), 37000.f + i * 1700.f, Line + 1900.f + (i % 3) * 300.f, i * 35.f, FVector(1.3f), 0.f, true); }
	}

	// --- The Drowned Mile: a street standing in the water, boards laid down its middle, the survey office on the dry end. ---
	{
		const float Street = -87000.f;
		Water(-6000.f, Street, 0.f, 15000.f, 8000.f, 30.f);
		for (int32 i = 0; i < 5; ++i)
		{
			const float X = -12000.f + i * 2800.f;
			Put(BayKit, TEXT("Small_house/SM_small_house"), X, Street + 1750.f, 180.f, FVector(1.5f), -45.f, true);
			Put(BayKit, TEXT("Small_house/SM_small_house"), X + 700.f, Street - 1750.f, 0.f, FVector(1.5f), -45.f, true);
			Put(BayKit, TEXT("Lamp/SM_streetlamp"), X + 1400.f, Street + ((i % 2) ? 650.f : -650.f), 0.f, FVector(1.5f), -30.f, false);
			Put(BayKit, TEXT("Wood_floor/SM_wood_plank_floor_02"), X + 200.f, Street, 90.f, FVector(0.45f, 1.02f, 1.f), -30.f, true);
		}
		Put(BayKit, TEXT("Boat/SM_boat"), -9500.f, Street - 3000.f, 25.f, FVector(0.7f), 5.f, true);
		Put(DamKit, TEXT("Ship/SM_ship"), -3000.f, Street + 3000.f, 70.f, One, 25.f, true);
		Put(DamKit, TEXT("Ship/SM_ship"), 400.f, Street - 2900.f, -20.f, One, 25.f, true);
		Put(DamKit, TEXT("Buildings/SM_building_module_03"), 6000.f, Street + 1500.f, 0.f, FVector(0.3f), 0.f, true);
		Put(DamKit, TEXT("Antennas/SM_antenna_04"), 6000.f, Street - 1300.f, 0.f, FVector(0.5f), 0.f, true);
		for (int32 i = 0; i < 60; ++i)
		{
			// (Reeds along the waterline.)
			const bool bSide = (i % 2) != 0;
			const float X = bSide ? ((i % 4) == 1 ? -13600.f : 1600.f) + Dice.FRandRange(-250.f, 250.f) : Dice.FRandRange(-13500.f, 1500.f);
			const float Y = bSide ? Street + Dice.FRandRange(-4000.f, 4000.f) : Street + ((i % 4) ? 4050.f : -4050.f) + Dice.FRandRange(-250.f, 250.f);
			Put(BayKit, (i % 3) ? TEXT("Beach_Plants/SM_Plant_02") : TEXT("Beach_Plants/SM_Plant_01"), X, Y, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(1.2f, 2.f)), 0.f, false);
		}
	}

	// --- Crown Mesa: the volunteers' ground. A ring of pylons, the watch tower, barracks and the flight line. ---
	{
		const FVector2D Mesa(46000.f, -75000.f);
		for (int32 i = 0; i < 12; ++i)
		{
			// (Open to the north, where the trail comes in.)
			if (i == 2 || i == 3 || i == 4) { continue; }
			const float Turn = FMath::DegreesToRadians(i * 30.f);
			Put(BaseKit, TEXT("Module_interior/SM_big_pillar"), Mesa.X + FMath::Cos(Turn) * 9300.f, Mesa.Y + FMath::Sin(Turn) * 9300.f, i * 30.f + 90.f, FVector(0.7f), 0.f, true);
		}
		Put(BaseKit, TEXT("Tower/SM_tower"), Mesa.X, Mesa.Y - 1500.f, 0.f, FVector(0.26f, 0.26f, 0.3f), 0.f, true);
		static const float Barracks[][3] = { { 40500.f, -75700.f, 0.f }, { 40500.f, -78600.f, 0.f }, { 52500.f, -77500.f, 90.f } };
		for (const float* Block : Barracks)
		{
			// (Two of the base's blocks end to end; the blank block stands in only when that pack is missing.)
			const FVector Off = FRotator(0.f, Block[2], 0.f).RotateVector(FVector(0.f, 1150.f, 0.f));
			const bool bA = Put(BaseKit, TEXT("Exterior_module/SM_exterior_module_03"), Block[0] - Off.X, Block[1] - Off.Y, Block[2], FVector(1.5f), 0.f, true);
			const bool bB = Put(BaseKit, TEXT("Exterior_module/SM_exterior_module_03"), Block[0] + Off.X, Block[1] + Off.Y, Block[2] + 180.f, FVector(1.5f), 0.f, true);
			if (!bA && !bB) { Put(DamKit, TEXT("Buildings/SM_building_module_01"), Block[0], Block[1], Block[2], FVector(0.36f, 0.2f, 0.36f), 0.f, true); }
		}
		for (int32 i = 0; i < 3; ++i)
		{
			const float X = 45500.f + i * 3200.f;
			Put(BaseKit, TEXT("Stairs/SM_plateform_02"), X, -66500.f, 0.f, FVector(4.f, 4.f, 2.f), 0.f, true);
			Put(BaseKit, TEXT("Small_ship/SM_ship_02"), X, -66500.f, 180.f + i * 8.f, One, 16.f, true);
			Put(BaseKit, TEXT("Exterior_module/SM_antenna"), X + 1600.f, -64800.f, 0.f, One, 0.f, true);
		}
		Put(DamKit, TEXT("Column/SM_column_light"), 43000.f, -72000.f, 0.f, FVector(0.5f), 0.f, true);
		Put(DamKit, TEXT("Column/SM_column_light"), 49500.f, -79500.f, 180.f, FVector(0.5f), 0.f, true);
		static const TCHAR* const Stores[] = { TEXT("Crates_props/SM_crate_group_02"), TEXT("Crates_props/SM_crate_07"), TEXT("Crates_props/SM_crate_group_03"), TEXT("IRM/SM_IRM_02") };
		static const FVector2D Yards[] = { FVector2D(40000.f, -70000.f), FVector2D(52000.f, -70500.f), FVector2D(47000.f, -82000.f) };
		for (int32 i = 0; i < 24; ++i)
		{
			const float Turn = Dice.FRandRange(0.f, 2.f * UE_PI), Out = FMath::Sqrt(Dice.FRand()) * 8200.f;
			const FVector2D P(Mesa.X + FMath::Cos(Turn) * Out, Mesa.Y + FMath::Sin(Turn) * Out);
			if (FVector2D::Distance(P, Yards[0]) < 2300.f || FVector2D::Distance(P, Yards[1]) < 2300.f || FVector2D::Distance(P, Yards[2]) < 2300.f || P.Y > -68500.f) { continue; }
			Put(BaseKit, Stores[i % 4], P.X, P.Y, Dice.FRandRange(0.f, 360.f), FVector(Dice.FRandRange(1.f, 1.4f)), 0.f, true);
		}
	}

	// --- Stormbreak Peak: the relay mast, up on the ledge where the level's own start is. ---
	if (!CampsRound.IsZero())
	{
		UStaticMesh* Mast = Shape(DamKit, TEXT("Antennas/SM_antenna_04"));
		FVector Feet;
		if (Mast && GroundUnder(CampsRound + FVector(700.f, 500.f, 600.f), Feet))
		{
			UStaticMeshComponent* Relay = NewObject<UStaticMeshComponent>(this);
			Relay->SetStaticMesh(Mast);
			Relay->SetMobility(EComponentMobility::Movable);
			Relay->SetupAttachment(RootComponent);
			Relay->SetCollisionProfileName(TEXT("BlockAll"));
			Relay->SetCanEverAffectNavigation(false);
			Relay->RegisterComponent();
			Relay->SetWorldTransform(FTransform(FRotator::ZeroRotator, Feet - FVector(0.f, 0.f, 20.f), FVector(1.3f)));
			++DistrictPieces;
		}
	}
	// --- The country between: a homestead, a grove, a camp of travellers, a ruin or a garden wherever the floor
	// would otherwise lie bare, so that a walk from one district to the next always has something on it. ---
	{
		const TCHAR* const CampKit = TEXT("/Game/Cave_Camp/Meshes/");
		FRandomStream Lots(4417);
		auto Free = [this, World, &Solid, &OnFloor, &Taken](float X, float Y, float Room)
		{
			if (Taken(X, Y, Room)) { return false; }
			for (int32 Corner = 0; Corner < 5; ++Corner)
			{
				if (!OnFloor(X + ((Corner & 1) ? Room : -Room) * (Corner < 4 ? 1.f : 0.f), Y + ((Corner & 2) ? Room : -Room) * (Corner < 4 ? 1.f : 0.f))) { return false; }
			}
			// (Nothing already standing there: a butte, a camp's tents, a house.)
			return !World->OverlapAnyTestByObjectType(FVector(X, Y, ReachFloor + Room + 250.f), FQuat::Identity, Solid, FCollisionShape::MakeSphere(Room), FCollisionQueryParams(NAME_None, false, this));
		};
		for (float GridY = -97000.f; GridY < 20000.f; GridY += 4600.f)
		{
			for (float GridX = -70000.f; GridX < 60000.f; GridX += 4600.f)
			{
				const float X = GridX + Lots.FRandRange(-1300.f, 1300.f), Y = GridY + Lots.FRandRange(-1300.f, 1300.f);
				const int32 Sort = Lots.RandRange(0, 11);
				const float Yaw = Lots.FRandRange(0.f, 360.f);
				if (!Free(X, Y, 1500.f)) { continue; }
				const FRotator Turn(0.f, Yaw, 0.f);
				// A piece of the lot, by how far along and across it stands from the lot's middle.
				auto Set = [&Put, &Turn, X, Y, Yaw](const TCHAR* Pack, const TCHAR* Name, float Along, float Side, float Spin, float Scale, bool bSolid, float Lift = 0.f)
				{
					const FVector Off = Turn.RotateVector(FVector(Along, Side, 0.f));
					return Put(Pack, Name, X + Off.X, Y + Off.Y, Yaw + Spin, FVector(Scale), Lift, bSolid);
				};
				auto Fence = [&Set](float Along, float FromSide, int32 Count, bool bAcross)
				{
					for (int32 i = 0; i < Count; ++i)
					{
						if (bAcross) { Set(MillKit, (i % 3) ? TEXT("Woodplank/SM_fence_01") : TEXT("Woodplank/SM_fence_03"), Along, FromSide + i * 235.f, 90.f, 1.f, true); }
						else { Set(MillKit, (i % 3) ? TEXT("Woodplank/SM_fence_01") : TEXT("Woodplank/SM_fence_03"), FromSide + i * 235.f, Along, 0.f, 1.f, true); }
					}
				};
				auto Trees = [&Set, &Lots](int32 Count, float Out, bool bPines)
				{
					for (int32 i = 0; i < Count; ++i)
					{
						const float Angle = Lots.FRandRange(0.f, 2.f * UE_PI), Far = FMath::Sqrt(Lots.FRand()) * Out;
						Set(BrutKit, bPines && (i % 2) ? TEXT("Tree/SM_pine_tree_Var_01") : (i % 3) ? TEXT("Tree/SM_tree_01") : TEXT("Tree/SM_tree_02"), FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, Lots.FRandRange(0.f, 360.f),
							bPines && (i % 2) ? Lots.FRandRange(0.55f, 0.85f) : Lots.FRandRange(0.8f, 1.25f), false, -12.f);
					}
				};
				bool bMade = false;
				switch (Sort)
				{
				case 0: case 1:
					// A farm: the house, its yard fenced on two sides, stores by the door and shade trees.
					bMade = Set(WoodKit, TEXT("Kit/SM_small_wood_building"), 0.f, 0.f, 0.f, 1.5f, true);
					Fence(-1150.f, -1100.f, 9, false);
					Fence(-1100.f, -1150.f, 9, true);
					Set(MillKit, TEXT("Small_props/SM_barrel_group_01"), 620.f, 520.f, 40.f, 1.3f, true);
					Set(BaseKit, TEXT("Crates_props/SM_crate_05"), 700.f, -420.f, 15.f, 1.f, true);
					Set(BrutKit, TEXT("Tree/SM_tree_01"), -700.f, 900.f, 0.f, 1.1f, false, -12.f);
					Set(BrutKit, TEXT("Tree/SM_tree_02"), 300.f, 1150.f, 90.f, 0.9f, false, -12.f);
					break;
				case 2:
					// A home on its own: the bungalow, a lamp at its gate, pots and a palm.
					bMade = Set(BayKit, TEXT("Small_house/SM_small_house"), 0.f, 0.f, 0.f, 1.4f, true);
					Set(BayKit, TEXT("Lamp/SM_streetlamp"), 1150.f, -700.f, 0.f, 1.4f, false);
					Set(BayKit, TEXT("Pot/SM_pot_01"), 950.f, 300.f, 0.f, 1.2f, true);
					Set(BayKit, TEXT("Pot/SM_pot_04"), 950.f, -250.f, 60.f, 1.2f, true);
					Set(BayKit, TEXT("Bench/SM_bench_01"), 1000.f, 800.f, 90.f, 1.f, true);
					Set(BayKit, TEXT("Tree/SM_palm_tree_02"), -1100.f, 900.f, 0.f, 1.1f, false, -10.f);
					Fence(1350.f, -1100.f, 4, true);
					break;
				case 3:
					// Round timber houses, a pair, as in the town by the gate.
					bMade = Set(WoodKit, TEXT("Kit/SM_round_house02"), -500.f, -300.f, 0.f, 0.85f, true);
					Set(WoodKit, TEXT("Kit/SM_small_circular_building"), 700.f, 650.f, 120.f, 1.1f, true);
					Set(MillKit, TEXT("Small_props/SM_barrel_group_01"), 650.f, -500.f, 0.f, 1.2f, true);
					Set(BrutKit, TEXT("Tree/SM_tree_01"), -200.f, 1200.f, 0.f, 1.f, false, -12.f);
					break;
				case 4:
					// A rest on the way: shade, a table, benches and a lamp.
					bMade = Set(BayKit, TEXT("Arbour/SM_arbour_04"), 0.f, 0.f, 0.f, 1.1f, true);
					Set(BayKit, TEXT("Chair/SM_table_02"), 0.f, 0.f, 0.f, 1.3f, true);
					Set(BayKit, TEXT("Bench/SM_bench_02"), 0.f, -380.f, 0.f, 1.f, true);
					Set(BayKit, TEXT("Bench/SM_bench_02"), 0.f, 380.f, 180.f, 1.f, true);
					Set(BayKit, TEXT("Lamp/SM_streetlamp"), 700.f, 500.f, 0.f, 1.4f, false);
					Set(BayKit, TEXT("Pot/SM_pot_04"), -650.f, -450.f, 0.f, 1.3f, true);
					Trees(3, 1400.f, false);
					break;
				case 5:
					// Travellers camped: two tents, their stores and a lamp.
					bMade = Set(CampKit, TEXT("Props_02/SM_tent_02"), -450.f, 0.f, 20.f, 1.f, true);
					Set(CampKit, TEXT("Props_02/SM_tent_13"), 500.f, 350.f, 200.f, 1.f, true);
					Set(BaseKit, TEXT("Crates_props/SM_crate_group_02"), 100.f, -700.f, 30.f, 1.f, true);
					Set(MillKit, TEXT("Small_props/SM_barrel_group_01"), -800.f, 650.f, 0.f, 1.f, true);
					Set(BayKit, TEXT("Lamp/SM_small_lamp"), 0.f, 0.f, 0.f, 2.6f, false);
					break;
				case 6: case 7: case 8:
					// A grove.
					Trees(Sort == 8 ? 8 : 13, 1600.f, Sort == 6);
					bMade = Set(BayKit, TEXT("Bench/SM_bench_01"), 0.f, 0.f, 0.f, 1.f, true) || true;
					break;
				case 9:
					// What is left of a works outbuilding.
					bMade = Set(BrutKit, TEXT("Modules/Walls/SM_small_wall_01"), 0.f, 600.f, 0.f, 1.f, true);
					Set(BrutKit, TEXT("Modules/Walls/SM_small_wall_01"), -600.f, -100.f, 90.f, 1.f, true);
					Set(BrutKit, TEXT("Modules/Pillars/SM_pillar_03"), 650.f, -500.f, 0.f, 1.f, true);
					Set(BaseKit, TEXT("Crates_props/SM_crate_group_03"), 200.f, -100.f, 70.f, 1.1f, true);
					Set(BrutKit, TEXT("Tree/SM_pine_tree_Var_01"), -900.f, 900.f, 0.f, 0.7f, false, -10.f);
					break;
				case 10:
					// A survey post: a mast, its instrument case and a light.
					bMade = Set(DamKit, TEXT("Antennas/SM_antenna_04"), 0.f, 0.f, 0.f, 0.45f, true);
					Set(BaseKit, TEXT("IRM/SM_IRM_02"), 500.f, 300.f, 30.f, 1.f, true);
					Set(BaseKit, TEXT("Crates_props/SM_crate_07"), -450.f, 350.f, 80.f, 1.f, true);
					Set(DamKit, TEXT("Column/SM_column_light"), 300.f, -600.f, 0.f, 0.35f, true);
					break;
				default:
					// A garden somebody still waters: a round bed, palms over it and reeds at its edge.
					Set(DamKit, TEXT("Plant_pot/SM_circular_garden"), 0.f, 0.f, 0.f, 0.9f, true);
					for (int32 i = 0; i < 9; ++i)
					{
						const float Angle = i * 0.7f + Lots.FRandRange(-0.2f, 0.2f);
						Set(BayKit, (i % 3) ? TEXT("Beach_Plants/SM_Plant_02") : TEXT("Beach_Plants/SM_Plant_01"), FMath::Cos(Angle) * 1150.f, FMath::Sin(Angle) * 1150.f, Lots.FRandRange(0.f, 360.f), Lots.FRandRange(1.2f, 1.9f), false);
					}
					Set(BayKit, TEXT("Tree/SM_palm_tree_01"), 300.f, 200.f, 0.f, 1.2f, false, -10.f);
					Set(BayKit, TEXT("Tree/SM_palm_tree_02"), -1350.f, -800.f, 120.f, 1.f, false, -10.f);
					Set(BayKit, TEXT("Bench/SM_bench_01"), 1250.f, 0.f, 90.f, 1.f, true);
					bMade = true;
					break;
				}
				Homesteads += bMade ? 1 : 0;
			}
		}
	}
	UE_LOG(LogParagonWorld, Display, TEXT("Zone Canyon: %d pieces stand in the districts and the country between (%d lots), with %d sheets of water, %d parked cars and %d dam"), DistrictPieces, Homesteads, Pools, ParkedCars, Dams);
}
