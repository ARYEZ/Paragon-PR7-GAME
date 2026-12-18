#include "Animation/PWSimpleAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

void FPWSimpleAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

	Tracks.Reset();
	if (UPWSimpleAnimInstance* Instance = Cast<UPWSimpleAnimInstance>(InAnimInstance))
	{
		Instance->Advance(DeltaSeconds);
		Tracks.Append(Instance->GetTracks());
		bPinToSpot = Instance->bPinToSpot;
		Overlay = Instance->GetOverlay() ? Instance->GetOverlayTrack() : FPWAnimTrack();
		Overlay.Weight = Instance->GetOverlay() ? Overlay.Weight : 0.f;
	}
}

bool FPWSimpleAnimProxy::Evaluate(FPoseContext& Output)
{
	bool bHavePose = false;
	for (const FPWAnimTrack& Track : Tracks)
	{
		UAnimSequence* Sequence = Track.Sequence;
		if (!Sequence || Sequence->HasAnyFlags(RF_BeginDestroyed))
		{
			continue;
		}
		// (As the engine's single-animation player does: an animation that carries root motion keeps its root at the origin.)
		const FAnimExtractContext Context(static_cast<double>(Track.Time), Sequence->bEnableRootMotion, FDeltaTimeRecord(), Track.bLoop);
		if (!bHavePose)
		{
			FAnimationPoseData PoseData(Output);
			Sequence->GetAnimationPose(PoseData, Context);
			bHavePose = true;
			continue;
		}
		const float Weight = FMath::Clamp(Track.Weight, 0.f, 1.f);
		if (Weight <= ZERO_ANIMWEIGHT_THRESH)
		{
			continue;
		}
		FCompactPose Pose;
		FBlendedCurve Curve;
		UE::Anim::FStackAttributeContainer Attributes;
		Pose.SetBoneContainer(&Output.Pose.GetBoneContainer());
		Curve.InitFrom(Output.Curve);
		FAnimationPoseData Over(Pose, Curve, Attributes);
		Sequence->GetAnimationPose(Over, Context);

		FAnimationPoseData Under(Output);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(Under, Over, 1.f - Weight);
	}
	if (!bHavePose)
	{
		Output.ResetToRefPose();
		return true;
	}
	Output.Pose.NormalizeRotations();
	if (bPinToSpot)
	{
		// The root goes back to where the model stands, and the hips stay above it (they may still rise and sink).
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Root(0);
		Output.Pose[Root] = Bones.GetRefPoseTransform(Root);
		static const FName Hips(TEXT("pelvis"));
		const int32 HipsIndex = Bones.GetPoseBoneIndexForBoneName(Hips);
		const FCompactPoseBoneIndex HipsBone = HipsIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(HipsIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
		if (HipsBone.GetInt() != INDEX_NONE && HipsBone.GetInt() != 0)
		{
			const FVector Home = Bones.GetRefPoseTransform(HipsBone).GetTranslation();
			const FVector Now = Output.Pose[HipsBone].GetTranslation();
			Output.Pose[HipsBone].SetTranslation(FVector(Home.X, Home.Y, Now.Z));
		}
	}

	UAnimSequence* Additive = Overlay.Sequence;
	if (Additive && Overlay.Weight > ZERO_ANIMWEIGHT_THRESH && !Additive->HasAnyFlags(RF_BeginDestroyed) && Additive->IsValidAdditive())
	{
		const FAnimExtractContext Context(static_cast<double>(Overlay.Time), Additive->bEnableRootMotion, FDeltaTimeRecord(), false);
		FCompactPose Pose;
		FBlendedCurve Curve;
		UE::Anim::FStackAttributeContainer Attributes;
		Pose.SetBoneContainer(&Output.Pose.GetBoneContainer());
		Curve.InitFrom(Output.Curve);
		FAnimationPoseData Delta(Pose, Curve, Attributes);
		Additive->GetAnimationPose(Delta, Context);

		FAnimationPoseData Base(Output);
		FAnimationRuntime::AccumulateAdditivePose(Base, Delta, FMath::Clamp(Overlay.Weight, 0.f, 1.f), Additive->AdditiveAnimType);
		Output.Pose.NormalizeRotations();
	}
	return true;
}

FAnimInstanceProxy* UPWSimpleAnimInstance::CreateAnimInstanceProxy()
{
	return new FPWSimpleAnimProxy(this);
}

void UPWSimpleAnimInstance::SetLocomotion(UAnimSequence* InIdle, UAnimSequence* InMove)
{
	Idle = InIdle;
	Move = InMove;
}

bool UPWSimpleAnimInstance::PlayAction(UAnimSequence* Anim, int32 Priority, float BlendIn, float BlendOut, bool bLoop, bool bHoldEnd, float Rate)
{
	if (!Anim || Anim->GetPlayLength() <= 0.f)
	{
		return false;
	}
	if (Anim->IsValidAdditive())
	{
		// A layer, not a pose: it goes over whatever is playing (but nothing twitches once the character is down).
		if (bActionActive && bActionHold)
		{
			return false;
		}
		Overlay = FPWAnimTrack();
		Overlay.Sequence = Anim;
		Overlay.bLoop = false;
		Overlay.BlendTime = BlendIn;
		Overlay.Rate = Rate;
		Overlay.Weight = BlendIn > 0.f ? 0.f : 1.f;
		OverlayBlendOut = BlendOut;
		bOverlayActive = true;
		++ActionsPlayed;
		return true;
	}
	if (bActionActive && Priority < ActionPriority)
	{
		return false;
	}
	if (bHoldEnd)
	{
		bOverlayActive = false;
	}
	Action = Anim;
	ActionPriority = Priority;
	ActionBlendIn = BlendIn;
	ActionBlendOut = BlendOut;
	ActionRate = Rate;
	bActionLoop = bLoop;
	bActionHold = bHoldEnd;
	bActionActive = true;
	bActionRestart = true;
	++ActionsPlayed;
	return true;
}

void UPWSimpleAnimInstance::StopAction(const UAnimSequence* Anim)
{
	if (bActionActive && (!Anim || Anim == Action))
	{
		bActionActive = false;
		NextBlendTime = ActionBlendOut;
	}
}

void UPWSimpleAnimInstance::Push(UAnimSequence* Anim, bool bLoop, float BlendTime, float Rate)
{
	FPWAnimTrack Track;
	Track.Sequence = Anim;
	Track.bLoop = bLoop;
	Track.BlendTime = BlendTime;
	Track.Rate = Rate;
	Track.Weight = (Tracks.Num() == 0 || BlendTime <= 0.f) ? 1.f : 0.f;
	if (Track.Weight >= 1.f)
	{
		Tracks.Reset();
	}
	else if (Tracks.Num() >= 4)
	{
		Tracks.RemoveAt(0); // a fourth cross-fade on top of three: the oldest no longer shows
	}
	Tracks.Add(Track);
}

void UPWSimpleAnimInstance::Advance(float DeltaSeconds)
{
	// Time.
	for (FPWAnimTrack& Track : Tracks)
	{
		const UAnimSequence* Sequence = Track.Sequence;
		if (!Sequence)
		{
			continue;
		}
		const float Length = Sequence->GetPlayLength();
		Track.Time += DeltaSeconds * Track.Rate * Sequence->RateScale;
		Track.Time = (Track.bLoop && Length > 0.f) ? FMath::Fmod(Track.Time, Length) : FMath::Clamp(Track.Time, 0.f, Length);
	}

	// The additive layer: in, hold, out.
	if (bOverlayActive)
	{
		const UAnimSequence* Sequence = Overlay.Sequence;
		const float Speed = Sequence ? FMath::Max(0.01f, Overlay.Rate * Sequence->RateScale) : 1.f;
		const float Left = Sequence ? (Sequence->GetPlayLength() - Overlay.Time - DeltaSeconds * Speed) / Speed : 0.f;
		if (!Sequence || Left <= 0.f)
		{
			bOverlayActive = false;
			Overlay.Weight = 0.f;
		}
		else
		{
			Overlay.Time += DeltaSeconds * Speed;
			const float In = Overlay.BlendTime > 0.f ? FMath::Min(1.f, Overlay.Weight + DeltaSeconds / Overlay.BlendTime) : 1.f;
			Overlay.Weight = OverlayBlendOut > 0.f ? FMath::Min(In, Left / OverlayBlendOut) : In;
		}
	}

	// A one-shot hands back to idle/move a little before its end, so the two overlap.
	if (bActionActive && !bActionLoop && !bActionHold && !bActionRestart && Action && Tracks.Num() > 0 && Tracks.Last().Sequence == Action)
	{
		const float Left = (Action->GetPlayLength() - Tracks.Last().Time) / FMath::Max(0.01f, ActionRate * Action->RateScale);
		if (Left <= ActionBlendOut)
		{
			bActionActive = false;
			NextBlendTime = ActionBlendOut;
		}
	}

	// What should be on top.
	if (const ACharacter* Owner = Cast<ACharacter>(GetOwningActor()))
	{
		const UCharacterMovementComponent* Movement = Owner->GetCharacterMovement();
		const FVector Velocity = Owner->GetVelocity();
		const float Speed = (Movement && Movement->IsFlying()) ? Velocity.Size() : Velocity.Size2D();
		bMoving = Speed > (bMoving ? 25.f : 45.f); // a little slack so it does not flicker at walking pace
	}
	if (bActionActive && Action)
	{
		if (bActionRestart || Tracks.Num() == 0 || Tracks.Last().Sequence != Action)
		{
			Push(Action, bActionLoop, ActionBlendIn, ActionRate);
		}
	}
	else
	{
		UAnimSequence* Wanted = (bMoving && Move) ? Move.Get() : Idle.Get();
		if (Wanted && (Tracks.Num() == 0 || Tracks.Last().Sequence != Wanted))
		{
			Push(Wanted, true, NextBlendTime, 1.f);
			NextBlendTime = 0.2f;
		}
	}
	bActionRestart = false;

	// Fade the top track in; once it is all that shows, drop what is underneath.
	if (Tracks.Num() > 0)
	{
		FPWAnimTrack& Top = Tracks.Last();
		Top.Weight = Top.BlendTime > 0.f ? FMath::Min(1.f, Top.Weight + DeltaSeconds / Top.BlendTime) : 1.f;
		if (Top.Weight >= 1.f && Tracks.Num() > 1)
		{
			Tracks.RemoveAt(0, Tracks.Num() - 1);
		}
	}
}
