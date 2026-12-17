#include "Actors/PWHostage.h"
#include "Core/PWLook.h"
#include "Core/PWAssetSettings.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

APWHostage::APWHostage()
{
	PrimaryActorTick.bCanEverTick = true;

	// No collision: a hostage must never wall the hero in or get shoved around by a fight.
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(36.f, 88.f);
	Capsule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Capsule;

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Capsule);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Capsule);
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.76f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		PlaceholderBody->SetStaticMesh(Cylinder.Object);
	}
}

void APWHostage::BeginPlay()
{
	Super::BeginPlay();

	// The hostage model from the asset settings (the contact's when none is set), a little smaller.
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	const FPWCharacterVisual& Visual = Settings->Hostage.Mesh.IsNull() ? Settings->Contact : Settings->Hostage;
	if (USkeletalMesh* SkelMesh = Visual.Mesh.LoadSynchronous())
	{
		Mesh->SetSkeletalMeshAsset(SkelMesh);
		if (UClass* AnimClass = Visual.AnimClass.LoadSynchronous())
		{
			Mesh->SetAnimInstanceClass(AnimClass);
		}
		else
		{
			IdleSequence = Visual.IdleAnim.LoadSynchronous();
			MoveSequence = Visual.MoveAnim.LoadSynchronous();
			if (IdleSequence)
			{
				Mesh->PlayAnimation(IdleSequence, true);
			}
		}
		Mesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -Capsule->GetUnscaledCapsuleHalfHeight() + Visual.ZOffset), FRotator(0.f, Visual.YawOffset, 0.f));
		BaseScale = Visual.Scale * 0.92f;
		Mesh->SetRelativeScale3D(FVector(BaseScale));
		PaintedParts = PWLook::Paint(Mesh, Visual.Colors);
		PlaceholderBody->SetVisibility(false);
		Dress();
	}
	else if (UMaterialInstanceDynamic* MID = PlaceholderBody->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.3f, 0.7f, 1.f));
	}
	SetActorLocation(OnGround(GetActorLocation()));
}

void APWHostage::Dress()
{
	// The same citizen always looks the same: the look goes with the name.
	const TArray<FPWCostume>& Looks = UPWAssetSettings::Get()->Civilians;
	if (!Mesh || !Mesh->GetSkeletalMeshAsset() || Looks.Num() == 0)
	{
		return;
	}
	LookIndex = PWLook::PickByName(HostageName, Looks);
	USkeletalMesh* Before = Mesh->GetSkeletalMeshAsset();
	PaintedParts = PWLook::Wear(Mesh, Looks[LookIndex], BaseScale);
	if (Mesh->GetSkeletalMeshAsset() != Before)
	{
		const FPWCharacterVisual& Visual = UPWAssetSettings::Get()->Hostage.Mesh.IsNull() ? UPWAssetSettings::Get()->Contact : UPWAssetSettings::Get()->Hostage;
		UAnimSequenceBase* OwnIdle = Looks[LookIndex].IdleAnim.LoadSynchronous();
		UAnimSequenceBase* OwnMove = Looks[LookIndex].MoveAnim.LoadSynchronous();
		IdleSequence = OwnIdle ? OwnIdle : Visual.IdleAnim.LoadSynchronous();
		MoveSequence = OwnMove ? OwnMove : Visual.MoveAnim.LoadSynchronous();
		// A new model drops the animation that was playing: start it again.
		bMoveAnimPlaying = false;
		if (IdleSequence)
		{
			Mesh->PlayAnimation(IdleSequence, true);
		}
	}
}

bool APWHostage::IsInRange(const AActor* Other) const
{
	return Other && FVector::Dist(Other->GetActorLocation(), GetActorLocation()) <= 320.f;
}

void APWHostage::Free(AActor* InLeader)
{
	if (IsCaptive() && InLeader)
	{
		bFreed = true;
		Leader = InLeader;
	}
}

void APWHostage::MakeSafe()
{
	if (!bSafe)
	{
		bSafe = true;
		Leader = nullptr;
		SetLifeSpan(8.f);
	}
}

FVector APWHostage::OnGround(const FVector& Location) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PWHostageGround), false, this);
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 150.f), Location - FVector(0.f, 0.f, 3000.f), ECC_WorldStatic, Params))
	{
		return FVector(Location.X, Location.Y, Hit.ImpactPoint.Z + HalfHeight);
	}
	return Location;
}

void APWHostage::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const AActor* Lead = Leader.Get();
	if (!IsFollowing() || !Lead)
	{
		SetMoving(false);
		return;
	}

	FVector To = Lead->GetActorLocation() - GetActorLocation();
	To.Z = 0.f;
	const float Dist = To.Size();
	if (Dist > CatchUpDistance)
	{
		// The hero flew, leapt or was carried off: catch up in one go rather than getting lost.
		SetActorLocation(OnGround(Lead->GetActorLocation() - Lead->GetActorForwardVector() * FollowDistance));
		return;
	}
	if (Dist > FollowDistance)
	{
		const FVector Dir = To / Dist;
		const float Step = FMath::Min(FollowSpeed * DeltaSeconds, Dist - FollowDistance);
		SetActorLocation(OnGround(GetActorLocation() + Dir * Step));
		SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
		DistanceWalked += Step;
		SetMoving(Step > 0.5f);
	}
	else
	{
		SetMoving(false);
	}
}

void APWHostage::SetMoving(bool bMoving)
{
	if (bMoving == bMoveAnimPlaying || !IdleSequence || !MoveSequence)
	{
		return;
	}
	bMoveAnimPlaying = bMoving;
	Mesh->PlayAnimation(bMoving ? MoveSequence : IdleSequence, true);
}
