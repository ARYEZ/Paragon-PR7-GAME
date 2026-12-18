#include "Game/PWContactNPC.h"
#include "Core/PWLook.h"
#include "Core/PWAssetSettings.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimSequenceBase.h"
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
			Mesh->PlayAnimation(Idle, true);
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
			Mesh->PlayAnimation(Idle, true); // a contact only ever stands and waits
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

void APWContactNPC::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const AActor* Who = Facing.Get();
	if (Who && FVector::Dist2D(Who->GetActorLocation(), GetActorLocation()) > InteractRange * 2.f)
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
