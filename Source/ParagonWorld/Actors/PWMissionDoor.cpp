#include "Actors/PWMissionDoor.h"
#include "Core/PWSound.h"
#include "Actors/PWPowerVisual.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// The same warm gold as the things a mission asks the hero to find.
	const FLinearColor DoorColor(1.f, 0.8f, 0.25f);
	const float DoorWide = 170.f, DoorHigh = 270.f, Post = 22.f;
}

APWMissionDoor::APWMissionDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Frame.Add(AddPart(TEXT("PostLeft"), FVector(Post * 0.5f, -(DoorWide + Post) * 0.5f, DoorHigh * 0.5f), FVector(Post, Post, DoorHigh)));
	Frame.Add(AddPart(TEXT("PostRight"), FVector(Post * 0.5f, (DoorWide + Post) * 0.5f, DoorHigh * 0.5f), FVector(Post, Post, DoorHigh)));
	Frame.Add(AddPart(TEXT("Lintel"), FVector(Post * 0.5f, 0.f, DoorHigh + Post * 0.5f), FVector(Post, DoorWide + Post * 2.f, Post)));
	Frame.Add(AddPart(TEXT("Step"), FVector(40.f, 0.f, 3.f), FVector(80.f, DoorWide + Post * 2.f, 6.f)));
	Panel = AddPart(TEXT("Panel"), FVector(5.f, 0.f, DoorHigh * 0.5f), FVector(6.f, DoorWide, DoorHigh));

	// The real door. Its shapes are loaded in Setup: until then, and if they are not there, the blocks above stand in.
	ModelFrame = AddModelPart(TEXT("ModelFrame"));
	ModelTrim = AddModelPart(TEXT("ModelTrim"));
	ModelShutter = AddModelPart(TEXT("ModelShutter"));
	ModelShutter->SetRelativeLocation(FVector(0.f, 0.f, 250.f));
	ModelLights = AddModelPart(TEXT("ModelLights"));
	ModelPortal = AddModelPart(TEXT("ModelPortal"));
	ModelDepth = AddModelPart(TEXT("ModelDepth"));

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetRelativeLocation(FVector(90.f, 0.f, DoorHigh * 0.6f));
	Light->SetLightColor(DoorColor);
	Light->SetIntensity(5000.f);
	Light->SetAttenuationRadius(700.f);
	Light->SetCastShadows(false);
}

UStaticMeshComponent* APWMissionDoor::AddPart(const TCHAR* Name, const FVector& Centre, const FVector& Size)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Root);
	if (Cube.Succeeded())
	{
		Part->SetStaticMesh(Cube.Object);
	}
	Part->SetRelativeLocation(Centre);
	Part->SetRelativeScale3D(Size / 100.f);
	// A marker, not a wall: nothing bumps into it and it is never in the way of a fight.
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetCastShadow(false);
	return Part;
}

UStaticMeshComponent* APWMissionDoor::AddModelPart(const TCHAR* Name)
{
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(Root);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetVisibility(false);
	return Part;
}

void APWMissionDoor::Setup(const FString& InPlace, bool bInExit)
{
	PlaceName = InPlace;
	bExit = bInExit;

	struct FPiece { UStaticMeshComponent* Part; const TCHAR* Path; FLinearColor Color; float Rough; };
	const FPiece Pieces[] = {
		{ ModelFrame, TEXT("/Game/PW/Doors/SM_DoorFrame.SM_DoorFrame"), FLinearColor(0.022f, 0.024f, 0.03f), 0.45f },
		{ ModelTrim, TEXT("/Game/PW/Doors/SM_DoorTrim.SM_DoorTrim"), FLinearColor(0.16f, 0.15f, 0.14f), 0.55f },
		{ ModelShutter, TEXT("/Game/PW/Doors/SM_DoorShutter.SM_DoorShutter"), FLinearColor(0.07f, 0.075f, 0.085f), 0.36f },
		{ ModelLights, TEXT("/Game/PW/Doors/SM_DoorLights.SM_DoorLights"), DoorColor, 0.f },
		{ ModelPortal, TEXT("/Game/PW/Doors/SM_DoorPortal.SM_DoorPortal"), FLinearColor(0.5f, 0.2f, 0.04f), 0.f },
		{ ModelDepth, TEXT("/Game/PW/Doors/SM_DoorDepth.SM_DoorDepth"), FLinearColor(1.f, 0.62f, 0.2f), 0.f } };
	bModel = true;
	for (const FPiece& Piece : Pieces)
	{
		UStaticMesh* Shape = LoadObject<UStaticMesh>(nullptr, Piece.Path);
		bModel = bModel && Shape != nullptr;
		Piece.Part->SetStaticMesh(Shape);
	}
	if (bModel)
	{
		for (const FPiece& Piece : Pieces)
		{
			Piece.Part->SetVisibility(true);
			UMaterialInstanceDynamic* Paint = Piece.Part->CreateAndSetMaterialInstanceDynamic(0);
			if (!Paint) { continue; }
			Paint->SetVectorParameterValue(TEXT("Color"), Piece.Color);
			if (Piece.Rough > 0.f) { Paint->SetScalarParameterValue(TEXT("Rough"), Piece.Rough); }
			if (Piece.Part == ModelLights) { LightsPaint = Paint; }
			if (Piece.Part == ModelPortal) { PortalPaint = Paint; }
			if (Piece.Part == ModelDepth) { DepthPaint = Paint; }
		}
		for (UStaticMeshComponent* Part : Frame) { if (Part) { Part->SetVisibility(false); } }
		Panel->SetVisibility(false);
		// The lamp over the door lights the step.
		Light->SetRelativeLocation(FVector(60.f, 0.f, 285.f));
		BaseLight = bExit ? 2500.f : 6000.f;
		// (Inside, the hero arrives a few steps from the way out: near enough to see it, not so near that E leaves at once.)
		if (bExit) { InteractRange = 240.f; }
		return;
	}
	for (UStaticMeshComponent* Part : Frame)
	{
		if (UMaterialInstanceDynamic* Paint = Part ? Part->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.025f));
		}
	}
	// Inside, the camera is often right beside the way out: a faint sheet of light there, not a wall of it.
	APWPowerVisual::ApplyGlow(Panel, FLinearColor(0.3f, 0.2f, 0.04f), bExit ? 0.2f : 0.8f);
	BaseLight = bExit ? 1500.f : 5000.f;
}

void APWMissionDoor::SetOpen(bool bInOpen)
{
	bOpen = bInOpen;
}

void APWMissionDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// A slow breath of light when open, a low steady glow while the inside is not ready.
	const float Pulse = bOpen ? 0.75f + 0.25f * FMath::Sin(Age * 2.4f) : 0.2f;
	Light->SetIntensity(BaseLight * Pulse);
	if (!bModel)
	{
		return;
	}
	// The shutter rolls up when someone who may go through comes near, and down again behind them.
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const bool bNear = bOpen && Hero && FVector::DistSquared(Hero->GetActorLocation(), GetActorLocation() + FVector(0.f, 0.f, 90.f)) < FMath::Square(750.f);
	// (Not in the first moments: the way out stands right behind a hero who has just come in.)
	if (bNear && !bWasNear && Age > 2.f) { PWSound::Play(this, TEXT("Shutter"), GetActorLocation()); }
	bWasNear = bNear;
	Shutter = FMath::FInterpConstantTo(Shutter, bNear ? 1.f : 0.f, DeltaSeconds, 1.6f);
	// (Eased: it starts with a jerk and settles.)
	const float Eased = 1.f - FMath::Square(1.f - Shutter);
	ModelShutter->SetRelativeScale3D(FVector(1.f, 1.f, FMath::Lerp(1.f, 0.07f, Eased)));
	// Indoors the eye is used to the dark: the same light would be a white wall there.
	const float Dim = bExit ? 0.35f : 1.f;
	if (LightsPaint) { LightsPaint->SetScalarParameterValue(TEXT("Strength"), Dim * (bOpen ? 2.4f + 0.8f * FMath::Sin(Age * 2.4f) : 0.4f)); }
	// The way in is a dim passage with lit ribs, not a sheet of light.
	if (PortalPaint) { PortalPaint->SetScalarParameterValue(TEXT("Strength"), Dim * (0.02f + 0.07f * Eased)); }
	if (DepthPaint) { DepthPaint->SetScalarParameterValue(TEXT("Strength"), Dim * (0.1f + 1.5f * Eased)); }
	// The camera often ends up right beside the way out, just after coming in: the door steps out of its way.
	const APlayerController* PC = bExit ? UGameplayStatics::GetPlayerController(this, 0) : nullptr;
	// ...and so does one that is seen from behind, where there is only its back plate to look at.
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const bool bInTheWay = PC && PC->PlayerCameraManager && (FVector::DistSquared(Eye, GetActorLocation() + FVector(0.f, 0.f, 150.f)) < FMath::Square(260.f) || FVector::DotProduct(Eye - GetActorLocation(), GetActorForwardVector()) < 40.f);
	if (bInTheWay != bHidden)
	{
		bHidden = bInTheWay;
		for (UStaticMeshComponent* Part : { ModelFrame.Get(), ModelTrim.Get(), ModelShutter.Get(), ModelLights.Get(), ModelPortal.Get(), ModelDepth.Get() }) { Part->SetVisibility(!bHidden); }
	}
}

bool APWMissionDoor::IsInRange(const AActor* Other) const
{
	return Other && FVector::DistSquared(Other->GetActorLocation(), GetStandPoint() + FVector(0.f, 0.f, 90.f)) <= FMath::Square(InteractRange);
}
