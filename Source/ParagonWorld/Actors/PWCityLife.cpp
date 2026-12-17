#include "Actors/PWCityLife.h"
#include "Core/PWSound.h"
#include "Components/AudioComponent.h"
#include "ParagonWorld.h"
#include "Actors/PWCityLook.h"
#include "Actors/PWPowerVisual.h"
#include "AI/PWEnemyAIController.h"
#include "Characters/PWCharacterBase.h"
#include "Characters/PWEnemyCharacter.h"
#include "Core/PWAssetSettings.h"
#include "Core/PWLook.h"
#include "UI/PWHUD.h"
#include "Algo/Reverse.h"
#include "Algo/BinarySearch.h"
#include "Animation/AnimSequenceBase.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The "CityCar" object channel (Config/DefaultEngine.ini): everything ignores it except the hero.
	constexpr ECollisionChannel CityCarChannel = ECC_GameTraceChannel1;

	constexpr float CitySampleStep = 300.f;
	constexpr float CarHalfLength = 272.f;
	constexpr float CarHalfWidth = 108.f;

	// The lights: one direction, a moment with everything red, the other direction, all red again.
	constexpr float CityGreenTime = 20.f;
	constexpr float CityClearTime = 4.f;
	constexpr float CityAmberTime = 3.f;
	constexpr float CityCycleTime = 2.f * (CityGreenTime + CityClearTime);

	constexpr float CarRange = 15000.f;
	constexpr float PeopleRange = 8500.f;
	constexpr float CityRunSpeed = 430.f;
	constexpr float CityCrossSpeed = 190.f;

	FVector2D Flat(const FVector& V) { return FVector2D(V.X, V.Y); }

	TArray<FVector2D> RightOf(const TArray<FVector2D>& Line)
	{
		TArray<FVector2D> Right;
		for (int32 i = 0; i < Line.Num(); ++i)
		{
			const FVector2D Along = (Line[FMath::Min(i + 1, Line.Num() - 1)] - Line[FMath::Max(i - 1, 0)]).GetSafeNormal();
			Right.Add(FVector2D(-Along.Y, Along.X));
		}
		return Right;
	}

	void TrimEnds(TArray<FVector2D>& Line, float FromStart, float FromEnd)
	{
		const FVector2D A = Line[0], B = Line.Last();
		Line.RemoveAll([&](const FVector2D& P) { return FVector2D::Distance(P, A) < FromStart || FVector2D::Distance(P, B) < FromEnd; });
	}
}

// ---------------------------------------------------------------------------
// Paths
// ---------------------------------------------------------------------------

void FPWCityPath::Set(TArray<FVector>&& InPoints)
{
	Points = MoveTemp(InPoints);
	Starts.Reset(Points.Num());
	Length = 0.f;
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		if (i > 0) { Length += FVector::Dist2D(Points[i - 1], Points[i]); }
		Starts.Add(Length);
	}
}

FVector FPWCityPath::At(float Distance) const
{
	if (Points.Num() < 2) { return Points.Num() ? Points[0] : FVector::ZeroVector; }
	const int32 i = FMath::Clamp((int32)Algo::UpperBound(Starts, Distance), 1, Points.Num() - 1);
	const float Span = FMath::Max(1.f, Starts[i] - Starts[i - 1]);
	return FMath::Lerp(Points[i - 1], Points[i], FMath::Clamp((Distance - Starts[i - 1]) / Span, 0.f, 1.f));
}

FVector FPWCityPath::DirectionAt(float Distance) const
{
	const float Near = FMath::Clamp(Distance, 0.f, Length);
	const FVector D = At(FMath::Min(Length, Near + 120.f)) - At(FMath::Max(0.f, Near - 120.f));
	return FVector(D.X, D.Y, 0.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
}

FPWCityPath FPWCityPath::Curve(const FVector& From, const FVector& FromDir, const FVector& To, const FVector& ToDir)
{
	const float Reach = FVector::Dist2D(From, To);
	// Going back the other way needs a wide sweep; everything else leans on the distance.
	const float Pull = FVector::DotProduct(FromDir, ToDir) < -0.5f ? FMath::Max(700.f, Reach * 0.7f) : Reach * 0.42f;
	TArray<FVector> Out;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Reach / 100.f), 12, 60);
	for (int32 i = 0; i <= Steps; ++i)
	{
		Out.Add(FMath::CubicInterp(From, FromDir * (Pull * 3.f), To, ToDir * (Pull * 3.f), float(i) / Steps));
	}
	FPWCityPath Path;
	Path.Set(MoveTemp(Out));
	return Path;
}

// ---------------------------------------------------------------------------
// A car
// ---------------------------------------------------------------------------

APWCityCar::APWCityCar()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetupAttachment(RootComponent);
	Box->SetBoxExtent(FVector(CarHalfLength, CarHalfWidth, 62.f));
	Box->SetRelativeLocation(FVector(0.f, 0.f, 80.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionObjectType(CityCarChannel);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Box->SetGenerateOverlapEvents(false);
	Box->SetCanEverAffectNavigation(false);

	Body = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCanEverAffectNavigation(false);

	Headlight = CreateDefaultSubobject<USpotLightComponent>(TEXT("Headlight"));
	Headlight->SetupAttachment(RootComponent);
	Headlight->SetRelativeLocationAndRotation(FVector(CarHalfLength + 15.f, 0.f, 75.f), FRotator(-7.f, 0.f, 0.f));
	Headlight->SetAttenuationRadius(2200.f);
	Headlight->SetOuterConeAngle(34.f);
	Headlight->SetInnerConeAngle(12.f);
	Headlight->SetLightColor(FLinearColor(1.f, 0.93f, 0.8f));
	Headlight->SetCastShadows(false);
	Headlight->SetVolumetricScatteringIntensity(0.3f);
	Headlight->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Lamp = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Lamp%d"), i));
		Lamp->SetupAttachment(RootComponent);
		if (Sphere.Succeeded()) { Lamp->SetStaticMesh(Sphere.Object); }
		const bool bFront = i < 2;
		const float Side = (i % 2) ? 1.f : -1.f;
		Lamp->SetRelativeLocation(FVector(bFront ? 250.f : -258.f, Side * (bFront ? 72.f : 64.f), bFront ? 66.f : 86.f));
		Lamp->SetRelativeScale3D(FVector(0.1f, 0.24f, 0.12f));
		Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lamp->SetCastShadow(false);
		Lamp->SetCanEverAffectNavigation(false);
		Lamps.Add(Lamp);
	}
}

void APWCityCar::SetEngine(float Speed, float Distance)
{
	EngineSpeed = FMath::FInterpTo(EngineSpeed, Speed, GetWorld()->GetDeltaSeconds(), 3.f);
	const bool bHeard = Distance < 3300.f;
	if (!bHeard && !Engine) { return; }
	if (!Engine)
	{
		Engine = PWSound::MakeLoop(this, TEXT("CarLoop"), RootComponent);
		EngineTone = FMath::FRandRange(0.88f, 1.14f);
	}
	const float Pace = FMath::Clamp(EngineSpeed / 950.f, 0.f, 1.3f);
	PWSound::DriveLoop(Engine, TEXT("CarLoop"), bHeard ? 0.4f + 0.6f * Pace : 0.f, EngineTone * (0.75f + 0.6f * Pace));
}

void APWCityCar::Setup(const FPWCityCarLook& Look)
{
	if (USkeletalMesh* Model = Look.Mesh.LoadSynchronous())
	{
		for (int32 i = 0; i < Look.Materials.Num(); ++i) { Body->SetMaterial(i, Look.Materials[i].LoadSynchronous()); }
		Body->SetSkinnedAssetAndUpdate(Model);
		for (int32 i = 0; i < Body->GetNumBones(); ++i)
		{
			const FName Bone = Body->GetBoneName(i);
			if (Bone.ToString().Contains(TEXT("Wheel")))
			{
				WheelBones.Add(Bone);
				WheelRest.Add(Body->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace));
			}
		}
	}
	for (int32 i = 0; i < Lamps.Num(); ++i)
	{
		LampMIDs.Add(APWPowerVisual::ApplyGlow(Lamps[i], FLinearColor::White, 1.f));
	}
}

void APWCityCar::Drive(const FVector& Location, const FVector& Direction, float Distance, float Steer)
{
	SetActorLocationAndRotation(Location, Direction.Rotation());
	if (Distance <= 0.f) { return; }
	Roll = FMath::Fmod(Roll + Distance / 36.f, 2.f * UE_PI); // the wheels are about 36 cm in radius
	for (int32 i = 0; i < WheelBones.Num(); ++i)
	{
		FTransform T = WheelRest[i];
		FQuat Spin(FVector::YAxisVector, Roll);
		if (WheelBones[i].ToString().Contains(TEXT("Front"))) { Spin = FQuat(FVector::ZAxisVector, Steer) * Spin; }
		T.SetRotation(Spin * T.GetRotation());
		Body->SetBoneTransformByName(WheelBones[i], T, EBoneSpaces::ComponentSpace);
	}
}

void APWCityCar::SetLamps(bool bHeadlights, bool bBraking, float Glow)
{
	const int32 State = (bHeadlights ? 1 : 0) + (bBraking ? 2 : 0);
	if (State == LampState) { return; }
	LampState = State;
	Headlight->SetVisibility(bHeadlights);
	Headlight->SetIntensityUnits(ELightUnits::Candelas);
	Headlight->SetIntensity(110.f);
	for (int32 i = 0; i < LampMIDs.Num(); ++i)
	{
		const bool bFront = i < 2;
		Lamps[i]->SetVisibility(bHeadlights || (!bFront && bBraking));
		if (LampMIDs[i])
		{
			FLinearColor C = bFront ? FLinearColor(6.f, 5.6f, 4.8f) : FLinearColor(1.f, 0.02f, 0.01f) * (bBraking ? 6.f : 1.8f);
			C *= Glow;
			C.A = 1.f;
			LampMIDs[i]->SetVectorParameterValue(TEXT("Color"), C);
		}
	}
}

// ---------------------------------------------------------------------------
// A person
// ---------------------------------------------------------------------------

APWPedestrian::APWPedestrian()
{
	PrimaryActorTick.bCanEverTick = false;
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(36.f, 88.f);
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision); // a crowd must never wall the hero in
	Capsule->SetCanEverAffectNavigation(false);
	RootComponent = Capsule;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Capsule);
	Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -88.f), FRotator(0.f, -90.f, 0.f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->bEnableUpdateRateOptimizations = true;
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
}

void APWPedestrian::Setup(const FPWCostume& Look, float SizeScale)
{
	PWLook::Wear(Mesh, Look, SizeScale);
	Idle = Look.IdleAnim.LoadSynchronous();
	Walk = Look.WalkAnim.LoadSynchronous();
	Run = Look.MoveAnim.LoadSynchronous();
	if (!Walk) { Walk = Run; }
	SetPace(0.f);
}

void APWPedestrian::SetPace(float Speed)
{
	const int32 Want = Speed < 5.f ? 0 : Speed < 260.f ? 1 : 2;
	if (Want != Playing)
	{
		Playing = Want;
		if (UAnimSequenceBase* Anim = Want == 0 ? Idle : Want == 1 ? Walk : Run)
		{
			Mesh->PlayAnimation(Anim, true);
			Mesh->SetPosition(FMath::FRand() * Anim->GetPlayLength(), false); // nobody marches in step
		}
	}
	Mesh->SetPlayRate(Want == 1 ? Speed / 150.f : Want == 2 ? Speed / 430.f : 1.f);
}

// ---------------------------------------------------------------------------
// The city: setting up
// ---------------------------------------------------------------------------

APWCityLife::APWCityLife()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

APWCityLife* APWCityLife::Get(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World) { return nullptr; }
	for (TActorIterator<APWCityLife> It(World); It; ++It) { return *It; }
	return nullptr;
}

void APWCityLife::BeginPlay()
{
	Super::BeginPlay();
	const double Began = FPlatformTime::Seconds();
	BuildStreets();
	ClearParkedCars();
	BuildLanes();
	BuildTracks();
	BuildSignals();
	BuildVents();
	UE_LOG(LogParagonWorld, Log, TEXT("City life ready in %.0f ms: %d streets, %d lanes, %d sidewalks, %d signals, %d vents, %d parked cars put away"),
		(FPlatformTime::Seconds() - Began) * 1000.0, Streets.Num(), Lanes.Num(), Tracks.Num(), Signals.Num(), Vents.Num(), HiddenCars);
}

void APWCityLife::BuildStreets()
{
	for (const FPWCityStreet& Given : UPWAssetSettings::Get()->CityLife.Streets)
	{
		FStreet Street;
		Street.HalfWidth = Given.HalfWidth;
		// Even steps along the line, then the corners rounded off.
		for (int32 i = 0; i + 1 < Given.Points.Num(); ++i)
		{
			const int32 Steps = FMath::Max(1, FMath::RoundToInt(FVector2D::Distance(Given.Points[i], Given.Points[i + 1]) / CitySampleStep));
			for (int32 k = 0; k < Steps; ++k) { Street.Line.Add(FMath::Lerp(Given.Points[i], Given.Points[i + 1], double(k) / Steps)); }
		}
		if (Given.Points.Num()) { Street.Line.Add(Given.Points.Last()); }
		for (int32 Pass = 0; Pass < 4; ++Pass)
		{
			const TArray<FVector2D> Old = Street.Line;
			for (int32 i = 1; i + 1 < Old.Num(); ++i) { Street.Line[i] = (Old[i - 1] + Old[i] * 2.0 + Old[i + 1]) * 0.25; }
		}
		const int32 Index = Streets.Num();
		for (int32 End = 0; End < 2 && Street.Line.Num() > 1; ++End)
		{
			const FVector2D Where = End ? Street.Line.Last() : Street.Line[0];
			const FVector2D Inner = End ? Street.Line.Last(1) : Street.Line[1];
			Street.Axis[End] = FMath::Abs(Where.X - Inner.X) > FMath::Abs(Where.Y - Inner.Y) ? 0 : 1;
			int32 Node = Nodes.IndexOfByPredicate([&Where](const FNode& N) { return FVector2D::Distance(N.Where, Where) < 300.0; });
			if (Node == INDEX_NONE)
			{
				Node = Nodes.AddDefaulted();
				Nodes[Node].Where = Where;
				Nodes[Node].Clock = Node * 11.f; // the junctions do not all change at once
			}
			Nodes[Node].Streets.Add(Index);
			Nodes[Node].bJunction = Nodes[Node].Streets.Num() > 1;
			Street.Nodes[End] = Node;
		}
		Streets.Add(MoveTemp(Street)); // (kept even when useless, so the numbers match the settings)
	}
}

float APWCityLife::GetTrim(int32 Street, int32 End) const
{
	const int32 Node = Streets[Street].Nodes[End];
	float Widest = 0.f;
	for (const int32 Other : Nodes[Node].Streets)
	{
		const FStreet& S = Streets[Other];
		if (Other != Street && S.Axis[S.Nodes[0] == Node ? 0 : 1] != Streets[Street].Axis[End]) { Widest = FMath::Max(Widest, S.HalfWidth); }
	}
	return Widest;
}

void APWCityLife::ClearParkedCars()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->FindComponentByClass<UStaticMeshComponent>();
		if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("Vehicle_"))) { continue; }
		const FVector2D Where = Flat(It->GetActorLocation());
		bool bInTheWay = false;
		for (const FNode& Node : Nodes) { bInTheWay |= Node.bJunction && FVector2D::Distance(Node.Where, Where) < 1500.0; }
		for (const FStreet& Street : Streets)
		{
			double Nearest = 1e9;
			for (const FVector2D& P : Street.Line) { Nearest = FMath::Min(Nearest, FVector2D::Distance(P, Where)); }
			// Cars at the kerb stay where the artist parked them.
			bInTheWay |= Nearest < Street.HalfWidth - 420.f;
		}
		if (bInTheWay)
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
			++HiddenCars;
		}
	}
}

int32 APWCityLife::FitLine(const TArray<FVector2D>& Centre, const TArray<FVector2D>& Right, float Want, float Slack, const FVector& HalfBox, TArray<FVector>& Out) const
{
	// Every place along the line can be shifted to one of a few sides; the cheapest chain of shifts wins.
	const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CityLine), false);
	constexpr float Step = 60.f;
	constexpr float BlockedCost = 10000.f;
	const int32 Side = FMath::RoundToInt(Slack / Step);
	const int32 Choices = Side * 2 + 1;
	const int32 Num = Centre.Num();
	TArray<float> Cost, Ground;
	TArray<int32> From;
	Cost.SetNum(Num * Choices);
	Ground.SetNum(Num * Choices);
	From.SetNum(Num * Choices);

	for (int32 i = 0; i < Num; ++i)
	{
		const FVector2D Along(Right[i].Y, -Right[i].X);
		const FQuat Turn = FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X)), 0.f).Quaternion();
		for (int32 c = 0; c < Choices; ++c)
		{
			const float Shift = (c - Side) * Step;
			const FVector2D P = Centre[i] + Right[i] * (Want + Shift);
			FHitResult Hit;
			float Here = FMath::Square(Shift / 60.f) * 0.6f;
			float Z = 5.f;
			const bool bGround = GetWorld()->LineTraceSingleByObjectType(Hit, FVector(P, 170.f), FVector(P, -200.f), Solid, Params) && Hit.ImpactPoint.Z < 60.f;
			if (bGround) { Z = Hit.ImpactPoint.Z; }
			if (!bGround || GetWorld()->OverlapAnyTestByObjectType(FVector(P, Z + 25.f + HalfBox.Z), Turn, Solid, FCollisionShape::MakeBox(HalfBox), Params)) { Here += BlockedCost; }
			Ground[i * Choices + c] = Z;
			float Best = i == 0 ? 0.f : TNumericLimits<float>::Max();
			int32 BestFrom = c;
			for (int32 k = 0; i > 0 && k < Choices; ++k)
			{
				const float Try = Cost[(i - 1) * Choices + k] + FMath::Square(float(k - c)) * 2.f;
				if (Try < Best) { Best = Try; BestFrom = k; }
			}
			Cost[i * Choices + c] = Best + Here;
			From[i * Choices + c] = BestFrom;
		}
	}
	int32 Pick = 0;
	for (int32 c = 1; c < Choices; ++c) { if (Cost[(Num - 1) * Choices + c] < Cost[(Num - 1) * Choices + Pick]) { Pick = c; } }
	const int32 StillBlocked = FMath::FloorToInt(Cost[(Num - 1) * Choices + Pick] / BlockedCost);
	Out.SetNum(Num);
	for (int32 i = Num - 1; i >= 0; --i)
	{
		Out[i] = FVector(Centre[i] + Right[i] * (Want + (Pick - Side) * Step), Ground[i * Choices + Pick]);
		const int32 Before = From[i * Choices + Pick];
		if (StillBlocked > 0 && Cost[i * Choices + Pick] - (i > 0 ? Cost[(i - 1) * Choices + Before] : 0.f) >= BlockedCost) { UE_LOG(LogParagonWorld, Verbose, TEXT("City life: blocked at %s"), *Out[i].ToCompactString()); }
		Pick = Before;
	}
	return StillBlocked;
}

void APWCityLife::BuildLanes()
{
	const TArray<FPWCityStreet>& Given = UPWAssetSettings::Get()->CityLife.Streets;
	for (int32 s = 0; s < Streets.Num(); ++s)
	{
		const FStreet& Street = Streets[s];
		if (Street.Line.Num() < 2) { continue; }
		for (const int32 Dir : { 1, -1 })
		{
			const int32 Start = Dir > 0 ? 0 : 1;
			const int32 End = 1 - Start;
			TArray<FVector2D> Line = Street.Line;
			if (Dir < 0) { Algo::Reverse(Line); }
			// Lanes stop short of the crosswalks.
			TrimEnds(Line, Nodes[Street.Nodes[Start]].bJunction ? GetTrim(s, Start) + 560.f : 150.f, Nodes[Street.Nodes[End]].bJunction ? GetTrim(s, End) + 560.f : 150.f);
			if (Line.Num() < 4) { continue; }
			const TArray<FVector2D> Right = RightOf(Line); // traffic keeps right
			for (int32 k = 0; k < Given[s].Lanes.Num(); ++k)
			{
				FLane Lane;
				Lane.Street = s;
				Lane.Dir = Dir;
				Lane.Index = k;
				Lane.From = Street.Nodes[Start];
				Lane.To = Street.Nodes[End];
				Lane.ToAxis = Street.Axis[End];
				TArray<FVector> Points;
				const int32 Stuck = FitLine(Line, Right, Given[s].Lanes[k], 180.f, FVector(160.f, CarHalfWidth + 5.f, 50.f), Points);
				Lane.bOpen = Stuck == 0;
				if (!Lane.bOpen) { UE_LOG(LogParagonWorld, Log, TEXT("City life: street %d %s lane %d is blocked in %d of %d places, so no traffic there"), s, Dir > 0 ? TEXT("out") : TEXT("back"), k, Stuck, Points.Num()); }
				Lane.Path.Set(MoveTemp(Points));
				Lanes.Add(MoveTemp(Lane));
			}
		}
	}
}

void APWCityLife::BuildTracks()
{
	for (int32 s = 0; s < Streets.Num(); ++s)
	{
		const FStreet& Street = Streets[s];
		if (Street.Line.Num() < 2) { continue; }
		TArray<FVector2D> Line = Street.Line;
		// Up to the corner, where the crosswalk is.
		TrimEnds(Line, Nodes[Street.Nodes[0]].bJunction ? GetTrim(s, 0) + 260.f : 200.f, Nodes[Street.Nodes[1]].bJunction ? GetTrim(s, 1) + 260.f : 200.f);
		if (Line.Num() < 4) { continue; }
		for (const int32 Side : { 1, -1 })
		{
			TArray<FVector2D> Right = RightOf(Line);
			for (FVector2D& R : Right) { R *= Side; }
			FTrack Track;
			Track.Street = s;
			Track.Side = Side;
			TArray<FVector> Points;
			const int32 Stuck = FitLine(Line, Right, Street.HalfWidth + 330.f, 240.f, FVector(60.f, 40.f, 75.f), Points);
			if (Stuck * 8 > Points.Num())
			{
				UE_LOG(LogParagonWorld, Log, TEXT("City life: street %d side %d has no clear sidewalk (%d of %d places blocked)"), s, Side, Stuck, Points.Num());
				continue;
			}
			Track.Path.Set(MoveTemp(Points));
			Tracks.Add(MoveTemp(Track));
		}
	}
}

void APWCityLife::BuildSignals()
{
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!It->GetClass()->GetName().Contains(TEXT("TrafficLight"))) { continue; }
		FVector Middle, Extent;
		It->GetActorBounds(false, Middle, Extent);
		FSignal Signal;
		Signal.Node = INDEX_NONE;
		double Nearest = 4000.0;
		for (int32 n = 0; n < Nodes.Num(); ++n)
		{
			const double D = FVector2D::Distance(Nodes[n].Where, Flat(Middle));
			if (Nodes[n].bJunction && D < Nearest) { Nearest = D; Signal.Node = n; }
		}
		if (Signal.Node == INDEX_NONE) { continue; }
		// It looks along its own X, into the traffic it stops.
		Signal.Front = It->GetActorForwardVector();
		Signal.Axis = FMath::Abs(Signal.Front.X) > FMath::Abs(Signal.Front.Y) ? 0 : 1;
		Signal.Middle = Middle;
		UStaticMeshComponent* Lamp = NewObject<UStaticMeshComponent>(this);
		Lamp->SetupAttachment(RootComponent);
		Lamp->SetStaticMesh(Sphere);
		Lamp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Lamp->SetCastShadow(false);
		Lamp->SetCanEverAffectNavigation(false);
		Lamp->RegisterComponent();
		Lamp->SetWorldScale3D(FVector(0.06f, 0.2f, 0.2f));
		Lamp->SetWorldRotation(Signal.Front.Rotation());
		SignalLamps.Add(Lamp);
		SignalMIDs.Add(APWPowerVisual::ApplyGlow(Lamp, FLinearColor::Red, 1.f));
		Signals.Add(Signal);
	}
}

void APWCityLife::BuildVents()
{
	const FPWCityLifeSettings& Life = UPWAssetSettings::Get()->CityLife;
	UParticleSystem* Steam = Cast<UParticleSystem>(Life.Steam.TryLoad());
	if (!Steam || Life.SteamEvery < 1) { return; }
	int32 Count = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->FindComponentByClass<UStaticMeshComponent>();
		if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->GetStaticMesh()->GetName().Contains(TEXT("Manhole"))) { continue; }
		if (Count++ % Life.SteamEvery) { continue; }
		UParticleSystemComponent* Vent = NewObject<UParticleSystemComponent>(this);
		Vent->bAutoActivate = false;
		Vent->SetupAttachment(RootComponent);
		Vent->SetTemplate(Steam);
		Vent->RegisterComponent();
		Vent->SetWorldLocation(It->GetActorLocation() + FVector(0.f, 0.f, 4.f));
		Vent->SetWorldScale3D(FVector(Life.SteamScale));
		Vents.Add(Vent);
	}
}

// ---------------------------------------------------------------------------
// Looking things up
// ---------------------------------------------------------------------------

bool APWCityLife::IsGreen(int32 Node, int32 Axis, float* OutLeft) const
{
	const float T = FMath::Fmod(Clock + Nodes[Node].Clock, CityCycleTime) - Axis * (CityGreenTime + CityClearTime);
	if (OutLeft) { *OutLeft = FMath::Max(0.f, CityGreenTime - T); }
	return T >= 0.f && T < CityGreenTime;
}

bool APWCityLife::IsAmber(int32 Node, int32 Axis) const
{
	float Left = 0.f;
	return IsGreen(Node, Axis, &Left) && Left < CityAmberTime;
}

FVector APWCityLife::GetViewer() const
{
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	return Hero ? Hero->GetActorLocation() : FVector::ZeroVector;
}

int32 APWCityLife::CountSpeech() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
	return HUD ? HUD->GetSpeechCount() : 99;
}

bool APWCityLife::IsSeen(const FVector& Where, float SureDistance) const
{
	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Camera) { return true; }
	const FVector Eye = Camera->GetCameraLocation();
	const FVector To = Where + FVector(0.f, 0.f, 120.f) - Eye;
	const float Distance = To.Size();
	if (Distance > SureDistance) { return false; }
	// Anything close might be turned to, or throw a shadow into the picture.
	if (Distance < 2500.f) { return true; }
	if (FVector::DotProduct(To / Distance, Camera->GetCameraRotation().Vector()) < 0.4f) { return false; }
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CitySeen), false, UGameplayStatics::GetPlayerPawn(this, 0));
	return !GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Eye + To * 0.97f, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

FVector APWCityLife::OnGround(const FVector& Where) const
{
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(CityGround), false);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Where + FVector(0.f, 0.f, 60.f), Where - FVector(0.f, 0.f, 200.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		return FVector(Where.X, Where.Y, Hit.ImpactPoint.Z);
	}
	return Where;
}

void APWCityLife::GatherObstacles()
{
	Obstacles.Reset();
	Fights.Reset();
	Gangs.Reset();
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		const APWCityCar* Car = Cars[i].Actor.Get();
		if (!Car) { continue; }
		const FVector Along = Cars[i].Dir * (CarHalfLength - CarHalfWidth);
		const FVector Where = Car->GetActorLocation();
		for (const FVector& Part : { Where + Along, Where, Where - Along }) { Obstacles.Add({ Part, CarHalfWidth, i, false }); }
	}
	for (TActorIterator<APWCharacterBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) { continue; }
		const FVector Where = It->GetActorLocation();
		if (const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(*It))
		{
			const APWEnemyAIController* Mind = Cast<APWEnemyAIController>(Enemy->GetController());
			if (Mind && Mind->GetCombatTarget()) { Fights.Add(Where); }
			else { Gangs.Add(Where); }
		}
		// Whoever is up in the air or on a car's roof is not in the way.
		if (Where.Z - It->GetSimpleCollisionHalfHeight() < 90.f) { Obstacles.Add({ Where, It->GetSimpleCollisionRadius() + 20.f, INDEX_NONE, true }); }
	}
	for (const FPerson& Person : People)
	{
		if (const APWPedestrian* Actor = Person.Actor.Get()) { Obstacles.Add({ Actor->GetActorLocation(), 30.f, INDEX_NONE, false }); }
	}
}

bool APWCityLife::IsLaneFree(const FLane& Lane, float S, float Room, int32 Except) const
{
	const FVector Where = Lane.Path.At(S);
	for (const FObstacle& O : Obstacles)
	{
		if (O.Car != INDEX_NONE && O.Car == Except) { continue; }
		if (FVector::Dist2D(O.Where, Where) < (O.Car != INDEX_NONE ? Room : FMath::Min(Room, 450.f))) { return false; }
	}
	return true;
}

int32 APWCityLife::PickNextLane(int32 LaneIndex) const
{
	const FLane& Lane = Lanes[LaneIndex];
	if (!Nodes[Lane.To].bJunction) { return INDEX_NONE; }
	const FVector Out = Lane.Path.DirectionAt(Lane.Path.Length);
	int32 Best = INDEX_NONE;
	float BestScore = -1e9f;
	for (int32 i = 0; i < Lanes.Num(); ++i)
	{
		const FLane& To = Lanes[i];
		if (To.From != Lane.To || To.Street == Lane.Street || !To.bOpen) { continue; }
		const FVector In = To.Path.DirectionAt(0.f);
		const float Ahead = FVector::DotProduct(Out, In);
		// Straight on mostly, right now and then; no left turns across the traffic.
		if (Ahead < 0.6f && FVector::CrossProduct(Out, In).Z <= 0.f) { continue; }
		float Score = (Ahead > 0.6f ? 1.f : 0.45f) + FMath::FRand() - 0.3f * FMath::Abs(To.Index - Lane.Index);
		// Drivers do not head for a street where a gang stands in the road.
		for (const TArray<FVector>* List : { &Fights, &Gangs })
		{
			for (const FVector& Trouble : *List)
			{
				for (float S = 0.f; S < FMath::Min(To.Path.Length, 6000.f); S += 400.f)
				{
					if (FVector::Dist2D(To.Path.At(S), Trouble) < 260.f) { Score -= 3.f; break; }
				}
			}
		}
		if (Score > BestScore) { BestScore = Score; Best = i; }
	}
	return Best;
}

// ---------------------------------------------------------------------------
// Coming and going
// ---------------------------------------------------------------------------

int32 APWCityLife::SpawnCar(int32 LaneIndex, float S)
{
	const TArray<FPWCityCarLook>& Looks = UPWAssetSettings::Get()->CityLife.Cars;
	float Total = 0.f;
	for (const FPWCityCarLook& L : Looks) { Total += L.Share; }
	float Dice = FMath::FRand() * Total;
	int32 Pick = 0;
	while (Pick + 1 < Looks.Num() && Dice > Looks[Pick].Share) { Dice -= Looks[Pick].Share; ++Pick; }
	if (!Looks.IsValidIndex(Pick) || !Looks[Pick].Mesh.LoadSynchronous()) { return INDEX_NONE; } // the city pack is not installed
	for (const TSoftObjectPtr<UMaterialInterface>& Paint : Looks[Pick].Materials)
	{
		if (Paint.LoadSynchronous()) { continue; }
		UE_CLOG(!bToldPaint, LogParagonWorld, Warning, TEXT("No traffic: the cars' paint is missing. Run Tools/make_car_materials.py (its top lines say how)."));
		bToldPaint = true;
		return INDEX_NONE;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Dir = Lanes[LaneIndex].Path.DirectionAt(S);
	APWCityCar* Actor = GetWorld()->SpawnActor<APWCityCar>(APWCityCar::StaticClass(), FTransform(Dir.Rotation(), Lanes[LaneIndex].Path.At(S)), Params);
	if (!Actor) { return INDEX_NONE; }
	Actor->Setup(Looks[Pick]);
	FCar& Car = Cars.AddDefaulted_GetRef();
	Car.Actor = Actor;
	Car.Lane = LaneIndex;
	Car.S = S;
	Car.Cruise = FMath::FRandRange(820.f, 1120.f);
	Car.Speed = Car.Cruise * 0.8f;
	Car.Dir = Dir;
	Car.Next = PickNextLane(LaneIndex);
	return Cars.Num() - 1;
}

bool APWCityLife::AddCar(bool bAnywhere)
{
	const FVector Viewer = GetViewer();
	for (int32 Try = 0; Try < 12 && Lanes.Num(); ++Try)
	{
		const int32 i = FMath::RandHelper(Lanes.Num());
		if (!Lanes[i].bOpen) { continue; }
		const float S = FMath::FRandRange(400.f, FMath::Max(500.f, Lanes[i].Path.Length - 900.f));
		const FVector Where = Lanes[i].Path.At(S);
		const float Distance = FVector::Dist2D(Where, Viewer);
		if (Distance > CarRange * 0.85f || Distance < 1800.f || !IsLaneFree(Lanes[i], S, 1100.f, INDEX_NONE)) { continue; }
		if (!bAnywhere && IsSeen(Where, 11000.f)) { continue; }
		return SpawnCar(i, S) != INDEX_NONE;
	}
	return false;
}

int32 APWCityLife::SpawnPerson(int32 TrackIndex, float S, int32 Dir)
{
	const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->CityLife.People;
	if (Looks.IsEmpty()) { return INDEX_NONE; }
	// Whoever is out least at the moment, so two of the same seldom meet.
	TArray<int32> Out;
	Out.SetNumZeroed(Looks.Num());
	for (const FPerson& P : People) { ++Out[P.Look]; }
	const int32 First = FMath::RandHelper(Looks.Num());
	int32 Pick = First;
	for (int32 k = 1; k < Looks.Num(); ++k)
	{
		const int32 Other = (First + k) % Looks.Num();
		if (Out[Other] < Out[Pick]) { Pick = Other; }
	}
	if (!Looks[Pick].Mesh.LoadSynchronous()) { return INDEX_NONE; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FPWCityPath& Path = Tracks[TrackIndex].Path;
	APWPedestrian* Actor = GetWorld()->SpawnActor<APWPedestrian>(APWPedestrian::StaticClass(), FTransform((Path.DirectionAt(S) * Dir).Rotation(), Path.At(S) + FVector(0.f, 0.f, 88.f)), Params);
	if (!Actor) { return INDEX_NONE; }
	Actor->Setup(Looks[Pick], FMath::FRandRange(0.95f, 1.06f));
	FPerson& Person = People.AddDefaulted_GetRef();
	Person.Actor = Actor;
	Person.Look = Pick;
	Person.Track = TrackIndex;
	Person.Dir = Dir;
	Person.S = S;
	Person.Pace = FMath::FRandRange(125.f, 175.f);
	Person.Offset = FMath::FRandRange(-45.f, 45.f);
	return People.Num() - 1;
}

bool APWCityLife::AddPeople(bool bAnywhere)
{
	const FVector Viewer = GetViewer();
	for (int32 Try = 0; Try < 14 && Tracks.Num(); ++Try)
	{
		const int32 i = FMath::RandHelper(Tracks.Num());
		const float S = FMath::FRandRange(0.f, Tracks[i].Path.Length - 200.f);
		const FVector Where = Tracks[i].Path.At(S);
		const float Distance = FVector::Dist2D(Where, Viewer);
		if (Distance > PeopleRange * 0.65f || Distance < 900.f) { continue; }
		if (!bAnywhere && IsSeen(Where, 6000.f)) { continue; }
		bool bTrouble = false;
		for (const TArray<FVector>* List : { &Fights, &Gangs }) { for (const FVector& T : *List) { bTrouble |= FVector::Dist2D(T, Where) < 1800.f; } }
		if (bTrouble) { continue; }
		const int32 A = SpawnPerson(i, S, FMath::RandBool() ? 1 : -1);
		// Now and then two of them, stopped for a chat.
		const int32 B = A != INDEX_NONE && FMath::FRand() < 0.3f ? SpawnPerson(i, S + 115.f, -People[A].Dir) : INDEX_NONE;
		if (B != INDEX_NONE)
		{
			const float Chat = FMath::FRandRange(25.f, 70.f);
			for (const int32 p : { A, B })
			{
				People[p].State = EWalk::Stand;
				People[p].Offset = 0.f;
				People[p].Timer = Chat;
				People[p].Facing = People[p == A ? B : A].Actor.Get();
			}
		}
		return A != INDEX_NONE;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Every frame
// ---------------------------------------------------------------------------

void APWCityLife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FPWCityLifeSettings& Life = UPWAssetSettings::Get()->CityLife;
	if (Streets.IsEmpty() || !UGameplayStatics::GetPlayerPawn(this, 0)) { return; }
	const float Delta = FMath::Min(DeltaSeconds, 0.1f);
	Clock += Delta;

	GatherObstacles();
	SlowTimer -= Delta;
	if (SlowTimer <= 0.f)
	{
		SlowTimer = 0.5f;
		const APWCityLook* Look = APWCityLook::Get(this);
		bDark = Look && Look->IsDark();
		LampGlow = bDark ? 1.f : 1.8f; // lamps have to outshine the day to be seen in it
		TickVents();
	}

	// The gangs find their corners in the first three seconds; the city comes in after them.
	if (Clock > 4.f)
	{
		if (!bFilled)
		{
			bFilled = true;
			for (int32 i = 0; i < Life.MaxCars * 4 && Cars.Num() < Life.MaxCars; ++i) { AddCar(true); GatherObstacles(); }
			for (int32 i = 0; i < Life.MaxPeople * 4 && People.Num() < Life.MaxPeople; ++i) { AddPeople(true); }
		}
		SpawnTimer -= Delta;
		if (SpawnTimer <= 0.f)
		{
			SpawnTimer = 0.35f;
			if (Cars.Num() < Life.MaxCars) { AddCar(false); }
			if (People.Num() < Life.MaxPeople) { AddPeople(false); }
		}
	}
	TickCars(Delta);
	TickPeople(Delta);
	TickSignals();
	TickTalk(Delta);
}

void APWCityLife::PlaceCar(FCar& Car, float Moved, float Steer)
{
	const FPWCityPath& Path = Car.bTurning ? Car.Turn : Lanes[Car.Lane].Path;
	// Hung between its two axles, so it follows a bend instead of pivoting on a pin.
	constexpr float Axle = 160.f;
	FVector Front = Path.At(Car.S + Axle);
	const float Over = Car.S + Axle - Path.Length;
	if (Over > 0.f) { Front = Car.bTurning ? Lanes[Car.Next].Path.At(Car.NextS + Over) : Path.Points.Last() + Path.DirectionAt(Path.Length) * Over; }
	FVector Back = Path.At(Car.S - Axle);
	if (Car.S < Axle) { Back = Path.Points[0] + Path.DirectionAt(0.f) * (Car.S - Axle); }
	const FVector Dir = (Front - Back).GetSafeNormal(UE_SMALL_NUMBER, Car.Dir);
	Car.Dir = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	Car.Actor->Drive((Front + Back) * 0.5f, Dir, Moved, Steer);
}

bool APWCityLife::TurnBack(int32 CarIndex)
{
	FCar& Car = Cars[CarIndex];
	const FLane& Lane = Lanes[Car.Lane];
	const FVector Where = Lane.Path.At(Car.S);
	for (int32 k = 0; k < Lanes.Num(); ++k)
	{
		const FLane& Back = Lanes[k];
		if (Back.Street != Lane.Street || Back.Dir == Lane.Dir || Back.Index != Lane.Index || !Back.bOpen) { continue; }
		// The place across the road, a little behind.
		float Nearest = 1e9f, Best = 0.f;
		for (float S = 0.f; S < Back.Path.Length; S += 150.f)
		{
			const float D = FVector::Dist2D(Back.Path.At(S), Where);
			if (D < Nearest) { Nearest = D; Best = S; }
		}
		Best = FMath::Min(Best + 350.f, Back.Path.Length - 100.f);
		if (!IsLaneFree(Back, Best, 900.f, CarIndex)) { return false; }
		Car.Turn = FPWCityPath::Curve(Where, Car.Dir, Back.Path.At(Best), Back.Path.DirectionAt(Best));
		Car.bTurning = true;
		Car.TurnSpeed = 260.f;
		Car.Next = k;
		Car.NextS = Best;
		Car.S = 0.f;
		Car.Blocked = 0.f;
		return true;
	}
	return false;
}

void APWCityLife::TickCars(float DeltaSeconds)
{
	const FVector Viewer = GetViewer();
	for (int32 i = Cars.Num() - 1; i >= 0; --i)
	{
		APWCityCar* Actor = Cars[i].Actor.Get();
		const FVector Where = Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
		if (!Actor || FVector::Dist2D(Where, Viewer) > CarRange || (Cars[i].Blocked > 25.f && !IsSeen(Where, 9000.f)))
		{
			if (Actor) { Actor->Destroy(); }
			Cars.RemoveAt(i);
			GatherObstacles();
			continue;
		}

		FCar& Car = Cars[i];
		const FLane& Lane = Lanes[Car.Lane];
		const FPWCityPath& Path = Car.bTurning ? Car.Turn : Lane.Path;
		const bool bJunction = Nodes[Lane.To].bJunction;
		float Want = Car.bTurning ? Car.TurnSpeed : Car.Cruise;
		auto SlowTo = [&Want](float Speed, float Room) { Want = FMath::Min(Want, FMath::Sqrt(FMath::Square(Speed) + 2.f * 450.f * FMath::Max(0.f, Room))); };

		// The end of the lane: a junction to cross, or the edge of the city.
		const float Left = Path.Length - Car.S;
		bool bRed = false;
		if (!Car.bTurning && Left < 3500.f)
		{
			if (bJunction && Car.Next == INDEX_NONE) { Car.Next = PickNextLane(Car.Lane); }
			if (bJunction && Car.Next != INDEX_NONE)
			{
				if (FVector::DotProduct(Car.Dir, Lanes[Car.Next].Path.DirectionAt(0.f)) < 0.6f) { SlowTo(430.f, Left); }
				const float ToLine = Left - CarHalfLength;
				const bool bCanStop = Car.Speed < 120.f || ToLine > FMath::Square(Car.Speed) / (2.f * 700.f);
				const bool bGo = IsGreen(Lane.To, Lane.ToAxis) && !(IsAmber(Lane.To, Lane.ToAxis) && bCanStop);
				// Never into a junction without a place to come out.
				if (ToLine > -60.f && bCanStop && (!bGo || !IsLaneFree(Lanes[Car.Next], 350.f, 620.f, i)))
				{
					bRed = true;
					SlowTo(0.f, ToLine - 30.f);
				}
			}
			else { SlowTo(330.f, Left - 200.f); }
		}

		// Whatever is on the road ahead, along the way the car is going to take.
		float Gap = 1e9f;
		bool bPawn = false;
		const float LookAhead = FMath::Clamp(500.f + FMath::Square(Car.Speed) / 700.f, 700.f, 2600.f);
		for (float Ahead = CarHalfLength; Ahead < CarHalfLength + LookAhead && Gap > 1e8f; Ahead += 90.f)
		{
			const float Over = Car.S + Ahead - Path.Length;
			FVector P = Path.At(Car.S + Ahead);
			if (Over > 0.f)
			{
				if (Car.bTurning) { P = Lanes[Car.Next].Path.At(Car.NextS + Over); }
				else if (!bRed && Car.Next != INDEX_NONE && Over < 500.f) { P = Path.Points.Last() + Path.DirectionAt(Path.Length) * Over; }
				else { break; }
			}
			for (const FObstacle& O : Obstacles)
			{
				const float Reach = O.Radius + CarHalfWidth + (O.Car == INDEX_NONE ? 25.f : 10.f);
				if (O.Car != i && FVector::DistSquared2D(O.Where, P) < Reach * Reach) { Gap = Ahead - CarHalfLength; bPawn = O.bPawn; break; }
			}
		}
		if (Gap < 1e8f) { SlowTo(0.f, Gap - (bPawn ? 220.f : 130.f)); }

		const float Before = Car.Speed;
		Car.Speed = Want > Car.Speed ? FMath::Min(Want, Car.Speed + 260.f * DeltaSeconds) : FMath::Max(Want, Car.Speed - 1600.f * DeltaSeconds);
		if (Car.Speed < 8.f && Want < 8.f) { Car.Speed = 0.f; }
		const bool bHeldUp = Car.Speed < 20.f && Gap < 1e8f && !bRed;
		Car.Blocked = bHeldUp ? Car.Blocked + DeltaSeconds : 0.f;
		Car.bBlockedByPawn = bHeldUp && bPawn;
		if (Car.Blocked <= 0.f) { Car.Patience = 1.5f; }
		else if (Car.bBlockedByPawn && Car.Blocked > Car.Patience)
		{
			Car.Patience = Car.Blocked + FMath::FRandRange(2.5f, 5.f);
			PWSound::Play(this, TEXT("Horn"), Where + FVector(0.f, 0.f, 80.f));
		}
		const float Moved = Car.Speed * DeltaSeconds;
		Car.S += Moved;
		DistanceDriven += Moved;

		// The edge of the city, a fight, or a hero who will not move: turn round and take another way.
		const bool bEdge = !Car.bTurning && Left < 80.f && (!bJunction || Car.Next == INDEX_NONE);
		if (bEdge && !IsSeen(Where, 9000.f))
		{
			Actor->Destroy();
			Cars.RemoveAt(i);
			GatherObstacles();
			continue;
		}
		if (bEdge || (!Car.bTurning && Car.bBlockedByPawn && Car.Blocked > 5.f)) { TurnBack(i); }

		const float Length = Car.bTurning ? Car.Turn.Length : Lane.Path.Length;
		if (Car.S >= Length)
		{
			const float Over = Car.S - Length;
			if (Car.bTurning)
			{
				Car.S = Car.NextS + Over;
				Car.Lane = Car.Next;
				Car.bTurning = false;
				Car.Next = PickNextLane(Car.Lane);
			}
			else if (Car.Next != INDEX_NONE)
			{
				RedRuns += IsGreen(Lane.To, 1 - Lane.ToAxis) ? 1 : 0;
				++JunctionsCrossed;
				const FPWCityPath& To = Lanes[Car.Next].Path;
				const FVector OutDir = Lane.Path.DirectionAt(Length);
				const FVector InDir = To.DirectionAt(0.f);
				Car.Turn = FPWCityPath::Curve(Lane.Path.Points.Last(), OutDir, To.Points[0], InDir);
				Car.TurnSpeed = FVector::DotProduct(OutDir, InDir) < 0.6f ? 430.f : Car.Cruise;
				Car.bTurning = true;
				Car.NextS = 0.f;
				Car.S = Over;
			}
			else { Car.S = Length; Car.Speed = 0.f; }
		}
		const FPWCityPath& Now = Car.bTurning ? Car.Turn : Lanes[Car.Lane].Path;
		const float Bend = FVector::CrossProduct(Car.Dir, Now.DirectionAt(Car.S + 300.f)).Z;
		PlaceCar(Car, Moved, FMath::Clamp(Bend, -0.55f, 0.55f));
		Actor->SetLamps(bDark, Car.Speed < Before - 1.f || Car.Speed < 5.f, LampGlow);
		Actor->SetEngine(Car.Speed, FVector::Dist(Where, Viewer));
	}
}

void APWCityLife::LeaveTrack(FPerson& P)
{
	const FTrack& Track = Tracks[P.Track];
	const int32 End = P.S <= 0.f ? 0 : 1;
	const FStreet& Street = Streets[Track.Street];
	const int32 Node = Street.Nodes[End];
	const FVector Here = End ? Track.Path.Points.Last() : Track.Path.Points[0];
	int32 Corner = INDEX_NONE, CornerEnd = 0, Across = INDEX_NONE;
	float Nearest = 1800.f;
	for (int32 t = 0; t < Tracks.Num() && Nodes[Node].bJunction; ++t)
	{
		if (Tracks[t].Street == Track.Street) { if (t != P.Track) { Across = t; } continue; }
		for (int32 e = 0; e < 2; ++e)
		{
			if (Streets[Tracks[t].Street].Nodes[e] != Node) { continue; }
			const float D = FVector::Dist2D(Here, e ? Tracks[t].Path.Points.Last() : Tracks[t].Path.Points[0]);
			if (D < Nearest) { Nearest = D; Corner = t; CornerEnd = e; }
		}
	}
	const bool bCross = Across != INDEX_NONE && P.Fear <= 0.f && (Corner == INDEX_NONE || FMath::FRand() < 0.4f);
	if (!bCross && Corner == INDEX_NONE)
	{
		P.Dir *= -1;
		P.S = FMath::Clamp(P.S, 1.f, Track.Path.Length - 1.f);
		return;
	}
	P.NextTrack = bCross ? Across : Corner;
	const int32 ToEnd = bCross ? End : CornerEnd;
	P.NextDir = ToEnd ? -1 : 1;
	const FPWCityPath& To = Tracks[P.NextTrack].Path;
	const FVector There = ToEnd ? To.Points.Last() : To.Points[0];
	TArray<FVector> Line;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Here, There) / 130.f));
	for (int32 k = 0; k <= Steps; ++k) { Line.Add(OnGround(FMath::Lerp(Here, There, float(k) / Steps))); }
	P.Link.Set(MoveTemp(Line));
	P.LinkS = 0.f;
	P.bLinking = true;
	P.bCrossing = bCross;
	P.CrossNode = Node;
	P.CrossAxis = Street.Axis[End];
	if (bCross) { P.State = EWalk::Wait; }
}

void APWCityLife::TickPeople(float DeltaSeconds)
{
	const FVector Viewer = GetViewer();
	for (int32 i = People.Num() - 1; i >= 0; --i)
	{
		FPerson& P = People[i];
		APWPedestrian* Actor = P.Actor.Get();
		const FVector Where = Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
		const float Away = FVector::Dist2D(Where, Viewer);
		if (!Actor || Away > PeopleRange || (Away > PeopleRange * 0.7f && !IsSeen(Where, PeopleRange)))
		{
			if (Actor) { Actor->Destroy(); }
			People.RemoveAt(i);
			continue;
		}

		P.TurnBackTimer -= DeltaSeconds;
		P.Fear = FMath::Max(0.f, P.Fear - DeltaSeconds);
		const FVector Going = P.bLinking ? P.Link.DirectionAt(P.LinkS) : Tracks[P.Track].Path.DirectionAt(P.S) * P.Dir;
		// A fight close by: run.
		for (const FVector& Fight : Fights)
		{
			if (FVector::Dist2D(Fight, Where) > 2200.f) { continue; }
			if (P.Fear <= 0.f && Away < 2500.f && FMath::FRand() < 0.35f && CountSpeech() < 2)
			{
				static const TCHAR* const Cries[] = { TEXT("Run!"), TEXT("Somebody help!"), TEXT("Not again!"), TEXT("Get off the street!") };
				APWHUD::AddSpeech(Actor, Cries[FMath::RandHelper(UE_ARRAY_COUNT(Cries))], 2.5f);
			}
			P.Fear = 6.f;
			P.State = EWalk::Walk;
			P.Facing = nullptr;
			if (!P.bLinking && P.TurnBackTimer <= 0.f && FVector::DotProduct(Going, Fight - Where) > 0.f) { P.Dir *= -1; P.TurnBackTimer = 3.f; }
			break;
		}
		// A gang hanging about: do not walk past it.
		if (P.Fear <= 0.f && !P.bLinking && P.TurnBackTimer <= 0.f)
		{
			for (const FVector& Gang : Gangs)
			{
				if (FVector::Dist2D(Gang, Where) < 1300.f && FVector::DotProduct(Going, Gang - Where) > 0.f) { P.Dir *= -1; P.TurnBackTimer = 6.f; P.State = EWalk::Walk; break; }
			}
		}

		if (P.State == EWalk::Stand)
		{
			P.Timer -= DeltaSeconds;
			if (P.Timer <= 0.f) { P.State = EWalk::Walk; P.Facing = nullptr; }
		}
		else if (P.State == EWalk::Wait)
		{
			// They may go once the cars on this street are held, with time enough to reach the other side.
			float Left = 0.f;
			if (IsGreen(P.CrossNode, 1 - P.CrossAxis, &Left) && Left + CityClearTime > P.Link.Length / CityCrossSpeed) { P.State = EWalk::Walk; }
		}

		const float Pace = P.State != EWalk::Walk ? 0.f : P.Fear > 0.f ? CityRunSpeed : P.bCrossing ? FMath::Max(P.Pace, CityCrossSpeed) : P.Pace;
		const float Step = Pace * DeltaSeconds;
		FVector Spot = Where - FVector(0.f, 0.f, 88.f);
		FVector Face = Going;
		if (Pace > 0.f)
		{
			DistanceWalked += Step;
			if (P.bLinking)
			{
				P.LinkS += Step;
				Spot = P.Link.At(P.LinkS);
				Face = P.Link.DirectionAt(P.LinkS);
				if (P.LinkS >= P.Link.Length)
				{
					P.bLinking = false;
					P.bCrossing = false;
					P.Track = P.NextTrack;
					P.Dir = P.NextDir;
					P.S = P.Dir > 0 ? 1.f : Tracks[P.Track].Path.Length - 1.f;
				}
			}
			else
			{
				const FPWCityPath& Path = Tracks[P.Track].Path;
				P.S += P.Dir * Step;
				Face = Path.DirectionAt(P.S) * P.Dir;
				// Each keeps to a line of their own, but comes back to the middle near the ends, where the corners join on.
				const FVector Right = FVector(-Face.Y, Face.X, 0.f) * P.Dir;
				const float Ease = FMath::Clamp(FMath::Min(P.S, Path.Length - P.S) / 400.f, 0.f, 1.f);
				// Round the hero, on whichever side is nearer.
				float Want = 0.f;
				const FVector ToHero = Viewer - Path.At(P.S);
				const float Ahead = FVector::DotProduct(ToHero, Face), Aside = FVector::DotProduct(ToHero, Right);
				if (Ahead > -90.f && Ahead < 280.f && FMath::Abs(ToHero.Z) < 250.f && FMath::Abs(P.Offset - Aside) < 90.f) { Want = Aside + (P.Offset >= Aside ? 90.f : -90.f) - P.Offset; }
				P.Dodge = FMath::FInterpConstantTo(P.Dodge, Want, DeltaSeconds, 110.f);
				Spot = Path.At(P.S) + Right * (P.Offset + P.Dodge) * Ease;
				if (P.S <= 0.f || P.S >= Path.Length) { LeaveTrack(P); }
			}
		}
		if (const AActor* Partner = P.Facing.Get()) { Face = (Partner->GetActorLocation() - Where).GetSafeNormal2D(); }
		Actor->SetPace(Pace);
		const FRotator Turned = FMath::RInterpConstantTo(Actor->GetActorRotation(), FRotator(0.f, Face.Rotation().Yaw, 0.f), DeltaSeconds, 300.f);
		Actor->SetActorLocationAndRotation(Spot + FVector(0.f, 0.f, 88.f), Turned);
	}
}

void APWCityLife::TickSignals()
{
	for (int32 i = 0; i < Signals.Num(); ++i)
	{
		FSignal& Signal = Signals[i];
		const int32 Colour = IsAmber(Signal.Node, Signal.Axis) ? 1 : IsGreen(Signal.Node, Signal.Axis) ? 2 : 0;
		const int32 Show = Colour + (bDark ? 3 : 0);
		if (Show == Signal.Showing) { continue; }
		Signal.Showing = Show;
		SignalLamps[i]->SetWorldLocation(Signal.Middle + Signal.Front * 15.f + FVector(0.f, 0.f, 30.f - 30.f * Colour));
		if (SignalMIDs[i])
		{
			FLinearColor C = Colour == 0 ? FLinearColor(1.f, 0.02f, 0.01f) : Colour == 1 ? FLinearColor(1.f, 0.45f, 0.02f) : FLinearColor(0.03f, 1.f, 0.25f);
			C *= 4.f * LampGlow;
			C.A = 1.f;
			SignalMIDs[i]->SetVectorParameterValue(TEXT("Color"), C);
		}
	}
}

void APWCityLife::TickVents()
{
	const FVector Viewer = GetViewer();
	for (UParticleSystemComponent* Vent : Vents)
	{
		const bool bNear = FVector::Dist2D(Vent->GetComponentLocation(), Viewer) < 9000.f;
		if (bNear && !Vent->IsActive()) { Vent->Activate(true); }
		else if (!bNear && Vent->IsActive()) { Vent->Deactivate(); }
	}
}

void APWCityLife::SetNews(const FString& BossName)
{
	News = BossName;
	NewsUntil = GetWorld()->GetTimeSeconds() + 240.0;
	TalkTimer = FMath::Min(TalkTimer, 8.f);
}

void APWCityLife::TickTalk(float DeltaSeconds)
{
	TalkTimer -= DeltaSeconds;
	if (TalkTimer > 0.f) { return; }
	TalkTimer = 1.f;
	if (Fights.Num() > 0 || CountSpeech() > 1) { return; }
	const FVector Viewer = GetViewer();
	// A driver who is being held up by the hero says so.
	for (const FCar& Car : Cars)
	{
		if (Car.bBlockedByPawn && Car.Blocked > 2.f && Car.Actor.IsValid() && FVector::Dist(Car.Actor->GetActorLocation(), Viewer) < 900.f)
		{
			static const TCHAR* const Lines[] = { TEXT("Hey! Some of us have jobs!"), TEXT("Love the costume. Now move!"), TEXT("Save the city from the sidewalk!") };
			APWHUD::AddSpeech(Car.Actor.Get(), Lines[FMath::RandHelper(UE_ARRAY_COUNT(Lines))], 3.f);
			TalkTimer = 9.f;
			return;
		}
	}
	for (const FPerson& P : People)
	{
		const APWPedestrian* Actor = P.Actor.Get();
		if (!Actor || P.Fear > 0.f || FVector::Dist(Actor->GetActorLocation(), Viewer) > 800.f) { continue; }
		static const TCHAR* const Lines[] = { TEXT("Is that... it is! A real hero!"), TEXT("Thanks for looking out for us."), TEXT("I feel safer already."), TEXT("My kid has your poster."), TEXT("Can you really fly?"), TEXT("Watch yourself out there.") };
		const bool bNews = !News.IsEmpty() && GetWorld()->GetTimeSeconds() < NewsUntil && FMath::RandBool();
		APWHUD::AddSpeech(Actor, bNews ? FString::Printf(TEXT("Did you hear? Somebody took down %s!"), *News) : FString(Lines[FMath::RandHelper(UE_ARRAY_COUNT(Lines))]), 3.5f);
		TalkTimer = FMath::FRandRange(14.f, 26.f);
		return;
	}
}

// ---------------------------------------------------------------------------
// For the self-test
// ---------------------------------------------------------------------------

int32 APWCityLife::GetNumFleeing() const
{
	int32 Count = 0;
	for (const FPerson& P : People) { Count += P.Fear > 0.f ? 1 : 0; }
	return Count;
}

float APWCityLife::GetClosestCars() const
{
	float Best = 1e9f;
	for (int32 a = 0; a < Cars.Num(); ++a)
	{
		for (int32 b = a + 1; b < Cars.Num(); ++b)
		{
			if (Cars[a].Actor.IsValid() && Cars[b].Actor.IsValid()) { Best = FMath::Min(Best, (float)FVector::Dist2D(Cars[a].Actor->GetActorLocation(), Cars[b].Actor->GetActorLocation())); }
		}
	}
	return Best;
}

float APWCityLife::GetCarSpeed(const AActor* Actor) const
{
	for (const FCar& Car : Cars) { if (Car.Actor.Get() == Actor) { return Car.Speed; } }
	return -1.f;
}

bool APWCityLife::FindLane(const FVector& Where, FVector& OutPoint, FVector& OutDirection) const
{
	float Nearest = 1e9f;
	for (const FLane& Lane : Lanes)
	{
		for (float S = 2500.f; Lane.bOpen && S < Lane.Path.Length - 1500.f; S += 250.f)
		{
			const FVector P = Lane.Path.At(S);
			const float D = FVector::Dist2D(P, Where);
			if (D < Nearest) { Nearest = D; OutPoint = P; OutDirection = Lane.Path.DirectionAt(S); }
		}
	}
	return Nearest < 1e8f;
}

AActor* APWCityLife::PutCarBefore(const FVector& Where, float Distance)
{
	for (int32 i = 0; i < Lanes.Num(); ++i)
	{
		for (float S = 2500.f; Lanes[i].bOpen && S < Lanes[i].Path.Length; S += 250.f)
		{
			if (FVector::Dist2D(Lanes[i].Path.At(S), Where) > 130.f) { continue; }
			// Anything already in that stretch makes room.
			for (int32 c = Cars.Num() - 1; c >= 0; --c)
			{
				if (Cars[c].Lane == i && Cars[c].Actor.IsValid() && FMath::Abs(Cars[c].S - S) < Distance + 1500.f) { Cars[c].Actor->Destroy(); Cars.RemoveAt(c); }
			}
			const int32 Car = SpawnCar(i, S - Distance);
			return Car == INDEX_NONE ? nullptr : Cars[Car].Actor.Get();
		}
	}
	return nullptr;
}

AActor* APWCityLife::PutPersonNear(const FVector& Where)
{
	float Nearest = 1e9f, BestS = 0.f;
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < Tracks.Num(); ++i)
	{
		for (float S = 0.f; S < Tracks[i].Path.Length; S += 150.f)
		{
			const float D = FVector::Dist2D(Tracks[i].Path.At(S), Where);
			if (D < Nearest) { Nearest = D; Best = i; BestS = S; }
		}
	}
	const int32 Person = Best == INDEX_NONE ? INDEX_NONE : SpawnPerson(Best, BestS, 1);
	return Person == INDEX_NONE ? nullptr : People[Person].Actor.Get();
}

TArray<FString> APWCityLife::Describe() const
{
	TArray<FString> Out;
	int32 Waiting = 0, Turning = 0, Blocked = 0, Standing = 0, Crossing = 0, AtLights = 0, Open = 0;
	for (const FCar& C : Cars) { Waiting += C.Speed < 5.f ? 1 : 0; Turning += C.bTurning ? 1 : 0; Blocked += C.Blocked > 5.f ? 1 : 0; }
	for (const FPerson& P : People) { Standing += P.State == EWalk::Stand ? 1 : 0; Crossing += P.bCrossing && P.State == EWalk::Walk ? 1 : 0; AtLights += P.State == EWalk::Wait ? 1 : 0; }
	for (const FLane& L : Lanes) { Open += L.bOpen ? 1 : 0; }
	Out.Add(FString::Printf(TEXT("%d cars (%d standing, %d in a junction, %d held up), %d of %d lanes open, %.0f m driven, %d junctions crossed, %d on red, closest two %.0f cm apart"),
		Cars.Num(), Waiting, Turning, Blocked, Open, Lanes.Num(), DistanceDriven / 100.f, JunctionsCrossed, RedRuns, GetClosestCars()));
	Out.Add(FString::Printf(TEXT("%d people (%d chatting, %d waiting to cross, %d crossing, %d running) on %d sidewalks, %.0f m walked; %d fighting and %d idle villains"),
		People.Num(), Standing, AtLights, Crossing, GetNumFleeing(), Tracks.Num(), DistanceWalked / 100.f, Fights.Num(), Gangs.Num()));
	return Out;
}
