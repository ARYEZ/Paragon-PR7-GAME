#include "Characters/PWPlayerCharacter.h"
#include "Core/PWAssetSettings.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Components/ChildActorComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

bool APWPlayerCharacter::HasAjaxMetaHuman() const
{
	return AjaxVisual.IsValid() && IsValid(AjaxVisual->GetChildActor()) && AjaxBody.IsValid()
		&& AjaxBody->GetAttachParent() == GetMesh() && AjaxBody->GetAnimInstance()
		&& UPWAssetSettings::Get()->AjaxRetarget.Get() && AjaxBody->GetAnimInstance()->IsA(UPWAssetSettings::Get()->AjaxRetarget.Get());
}

void APWPlayerCharacter::SetAjaxComparison(bool bUseAjax)
{
	bAjaxVisible = bUseAjax && HasAjaxMetaHuman();
	if (AjaxVisual.IsValid())
	{
		if (AActor* Model = AjaxVisual->GetChildActor()) { Model->SetActorHiddenInGame(!bAjaxVisible); }
	}
	GetMesh()->SetHiddenInGame(bAjaxVisible, false);
}

void APWPlayerCharacter::PrepareAjaxMetaHuman()
{
#if !UE_BUILD_SHIPPING
	if (!FParse::Param(FCommandLine::Get(), TEXT("PWAjaxMH"))) { return; }
	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	UClass* ModelClass = Settings->AjaxAssembly.LoadSynchronous();
	UClass* PoseClass = Settings->AjaxRetarget.LoadSynchronous();
	USkeletalMeshComponent* Driver = GetMesh();
	if (!Driver || !Driver->GetSkeletalMeshAsset() || !ModelClass || !PoseClass || ModelClass->IsChildOf(APawn::StaticClass()))
	{
		UE_LOG(LogTemp, Warning, TEXT("Ajax MH unavailable. Check local visual assembly, Phase and retarget class."));
		return;
	}
	auto* Child = NewObject<UChildActorComponent>(this);
	Child->SetupAttachment(Driver);
	Child->SetChildActorClass(ModelClass);
	Child->RegisterComponent();
	AActor* Model = Child->GetChildActor();
	USkeletalMeshComponent* TargetBody = nullptr;
	if (Model)
	{
		Model->SetActorEnableCollision(false);
		TInlineComponentArray<USkeletalMeshComponent*> Parts(Model);
		for (USkeletalMeshComponent* Part : Parts)
		{
			if (Part->GetFName() == FName(TEXT("Body")) && Part->GetSkeletalMeshAsset()) { TargetBody = Part; break; }
		}
	}
	if (!TargetBody || !TargetBody->AttachToComponent(Driver, FAttachmentTransformRules::SnapToTargetIncludingScale))
	{
		Child->DestroyComponent();
		UE_LOG(LogTemp, Warning, TEXT("Ajax MH requires an assembled Body component."));
		return;
	}
	TargetBody->AddTickPrerequisiteComponent(Driver);
	TargetBody->SetAnimInstanceClass(PoseClass);
	AjaxBody = TargetBody;
	AjaxVisual = Child;
	if (!HasAjaxMetaHuman())
	{
		AjaxBody.Reset();
		AjaxVisual.Reset();
		Child->DestroyComponent();
		UE_LOG(LogTemp, Warning, TEXT("Ajax MH incompatible retarget class. Keeping Phase."));
		return;
	}
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	SetAjaxComparison(true);
	UE_LOG(LogTemp, Display, TEXT("Ajax MH body connected. Backslash compares with Phase."));
#endif
}
