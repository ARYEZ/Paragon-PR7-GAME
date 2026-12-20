#include "Game/PWContactNPC.h"
#include "Core/PWLook.h"
#include "Core/PWAssetSettings.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/PWSimpleAnimInstance.h"
#include "ParagonWorld.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "PWContact"

APWContactNPC::APWContactNPC()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(40.f, 92.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));
	// A contact turns to face whoever walks up. Were they part of the walking ground, every turn would have it worked out
	// again around them, in a zone whose walking ground is made while the game runs.
	Capsule->SetCanEverAffectNavigation(false);
	RootComponent = Capsule;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Capsule);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Capsule);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(0.8f, 0.8f, 1.84f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
	}

	ContactName = LOCTEXT("Name", "Agent Veyra Holt");
	// {Boss} and {Location} are filled in from the mission-target spawn group.
	MissionBriefing = LOCTEXT("Briefing2",
		"{Boss} has holed up at {Location} with a scrap gang. Get over there and take them down.");
	MissionReminder = LOCTEXT("Reminder2", "{Boss} is still at {Location}. Watch out for the ground pound.");
	MissionDebrief = LOCTEXT("Debrief2", "{Boss} is finished? Outstanding work, hero. The city owes you one.");
	IdleLine = LOCTEXT("Idle", "Things are quiet for now. Keep the streets clean.");
}

void APWContactNPC::BeginPlay()
{
	Super::BeginPlay();
	HomeYaw = GetActorRotation().Yaw;
	GetWorldTimerManager().SetTimer(NoticeTimer, this, &APWContactNPC::Notice, 0.3f, true, FMath::FRandRange(0.5f, 0.8f));

	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	const FPWCharacterVisual& Visual = (bRiftContact && !Settings->RiftContact.Mesh.IsNull()) ? Settings->RiftContact
		: (bBreachContact && !Settings->BreachContact.Mesh.IsNull()) ? Settings->BreachContact : Settings->Contact;
	if (bWatchContact && Settings->WatchContact.Mesh.LoadSynchronous())
	{
		// Her look is a costume: a model with its hair and clothes as further pieces.
		Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Capsule->GetUnscaledCapsuleHalfHeight()), FRotator(0.f, -90.f, 0.f));
		PaintedParts = PWLook::Wear(Mesh, Settings->WatchContact, 1.f);
		if (UAnimSequenceBase* Idle = Settings->WatchContact.IdleAnim.LoadSynchronous())
		{
			// (Her greeting is fitted to her from another library by Tools/import_mixamo.py: it may not be on this PC.)
			GreetAnim = Cast<UAnimSequence>(Settings->WatchContact.GreetAnim.LoadSynchronous());
			UAnimSequence* IdleSequence = Cast<UAnimSequence>(Idle);
			if (GreetAnim && IdleSequence)
			{
				Mesh->SetAnimInstanceClass(UPWSimpleAnimInstance::StaticClass());
				if (UPWSimpleAnimInstance* Simple = Cast<UPWSimpleAnimInstance>(Mesh->GetAnimInstance())) { Simple->SetLocomotion(IdleSequence, nullptr); }
				for (const TSoftObjectPtr<UAnimSequenceBase>& Gesture : Settings->WatchContact.IdleGestures)
				{
					if (UAnimSequence* Loaded = Cast<UAnimSequence>(Gesture.LoadSynchronous())) { IdleGestures.Add(Loaded); }
				}
			}
			else
			{
				GreetAnim = nullptr;
				Mesh->PlayAnimation(Idle, true);
			}
		}
		PlaceholderBody->SetVisibility(false);
	}
	else if (USkeletalMesh* SkelMesh = Visual.Mesh.LoadSynchronous())
	{
		Mesh->SetSkeletalMeshAsset(SkelMesh);
		PaintedParts = PWLook::Paint(Mesh, Visual.Colors);
		if (UClass* AnimClass = Visual.AnimClass.LoadSynchronous())
		{
			Mesh->SetAnimInstanceClass(AnimClass);
		}
		else if (UAnimSequenceBase* Idle = Visual.IdleAnim.LoadSynchronous())
		{
			GreetAnim = Cast<UAnimSequence>(Visual.GreetAnim.LoadSynchronous());
			UAnimSequence* IdleSequence = Cast<UAnimSequence>(Idle);
			if (GreetAnim && IdleSequence)
			{
				// (With a greeting to give, the idle and the greeting are blended by our own animation class.)
				Mesh->SetAnimInstanceClass(UPWSimpleAnimInstance::StaticClass());
				if (UPWSimpleAnimInstance* Simple = Cast<UPWSimpleAnimInstance>(Mesh->GetAnimInstance())) { Simple->SetLocomotion(IdleSequence, nullptr); }
			}
			else
			{
				GreetAnim = nullptr;
				Mesh->PlayAnimation(Idle, true); // a contact with no greeting only ever stands and waits
			}
		}
		Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Capsule->GetUnscaledCapsuleHalfHeight() + Visual.ZOffset), FRotator(0.f, Visual.YawOffset, 0.f));
		Mesh->SetRelativeScale3D(FVector(Visual.Scale));
		PWLook::Hide(Mesh, Visual.HideBones);
		PlaceholderBody->SetVisibility(false);
	}
	// (The basic shape material is the one with a "Color" parameter; the cylinder's default has none.)
	else if (UMaterialInstanceDynamic* MID = PlaceholderBody->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
	{
		MID->SetVectorParameterValue(TEXT("Color"), PlaceholderColor);
	}
}

static int32 GTotalNotices = 0;
static int32 GTotalGreets = 0;

int32 APWContactNPC::GetTotalNotices()
{
	return GTotalNotices;
}

int32 APWContactNPC::GetTotalGreets()
{
	return GTotalGreets;
}

void APWContactNPC::Face(const AActor* Who)
{
	Facing = Who;
	SetActorTickEnabled(true);
	// (Spoken to in the middle of a greeting: the arm comes down, so the close-up is of a face and not of a salute.)
	if (UPWSimpleAnimInstance* Simple = GreetAnim ? Cast<UPWSimpleAnimInstance>(Mesh->GetAnimInstance()) : nullptr) { Simple->StopAction(GreetAnim); }
}

bool APWContactNPC::PlayIdleGesture()
{
	UPWSimpleAnimInstance* Simple = IdleGestures.Num() > 0 ? Cast<UPWSimpleAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	return Simple && Simple->PlayAction(IdleGestures[FMath::RandRange(0, IdleGestures.Num() - 1)], 0, 0.4f, 0.5f);
}

void APWContactNPC::Notice()
{
	// Waiting about, a contact with gestures shifts their weight or looks away now and then (only with somebody near enough to see).
	GestureTime -= 0.3f;
	if (GestureTime <= 0.f)
	{
		GestureTime = FMath::FRandRange(9.f, 20.f);
		static const bool bAllowed = PWRandomBehavioursEnabled(); // (a scripted test run keeps its contacts still)
		const APawn* Watcher = UGameplayStatics::GetPlayerPawn(this, 0);
		if (bAllowed && !Facing.IsValid() && Watcher && FVector::DistSquared(Watcher->GetActorLocation(), GetActorLocation()) < FMath::Square(4000.f)) { PlayIdleGesture(); }
	}

	// A hero walking up is seen coming: the contact turns to them, with a greeting if they have one. Once per visit.
	const APawn* Hero = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Dist = Hero ? FVector::Dist(Hero->GetActorLocation(), GetActorLocation()) : TNumericLimits<float>::Max();
	if (!bNoticed && Dist < NoticeRange)
	{
		bNoticed = true;
		++GTotalNotices;
		Face(Hero);
		UPWSimpleAnimInstance* Simple = GreetAnim ? Cast<UPWSimpleAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
		if (Simple && Simple->PlayAction(GreetAnim, 0, 0.3f, 0.35f)) { ++GTotalGreets; }
	}
	else if (bNoticed && Dist > NoticeRange * 1.6f)
	{
		bNoticed = false;
	}
}

void APWContactNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AActor* Who = Facing.Get();
	if (Who && FVector::Dist2D(Who->GetActorLocation(), GetActorLocation()) > FMath::Max(InteractRange * 2.f, NoticeRange * 1.4f))
	{
		Facing = nullptr;
		Who = nullptr;
	}
	const float Want = Who ? (Who->GetActorLocation() - GetActorLocation()).Rotation().Yaw : HomeYaw;
	const float Left = FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, Want);
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + Left * FMath::Min(1.f, DeltaSeconds * 6.f), 0.f));
	if (!Who && FMath::Abs(Left) < 0.5f)
	{
		SetActorTickEnabled(false);
	}
}

bool APWContactNPC::IsInRange(const AActor* Other) const
{
	return Other && FVector::Dist(Other->GetActorLocation(), GetActorLocation()) <= InteractRange;
}

#undef LOCTEXT_NAMESPACE
