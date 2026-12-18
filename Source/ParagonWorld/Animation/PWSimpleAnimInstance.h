#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "PWSimpleAnimInstance.generated.h"

class UAnimSequence;

/** One animation in the cross-fade stack: later tracks are blended over earlier ones by their weight. */
USTRUCT()
struct FPWAnimTrack
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> Sequence;

	float Time = 0.f;
	float Weight = 1.f;
	float BlendTime = 0.2f;
	float Rate = 1.f;
	bool bLoop = true;
};

/** Worker-thread side: a copy of the tracks, turned into a pose. */
USTRUCT()
struct FPWSimpleAnimProxy : public FAnimInstanceProxy
{
	GENERATED_BODY()

	FPWSimpleAnimProxy() = default;
	explicit FPWSimpleAnimProxy(UAnimInstance* InInstance) : FAnimInstanceProxy(InInstance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual void UpdateAnimationNode(const FAnimationUpdateContext& InContext) override {}
	virtual bool Evaluate(FPoseContext& Output) override;

	TArray<FPWAnimTrack, TInlineAllocator<4>> Tracks;
	/** An additive animation (a flinch, a recoil) laid over whatever the tracks show. */
	FPWAnimTrack Overlay;
	bool bPinToSpot = false;
};

/**
 * Animation for characters whose asset pack ships plain sequences and no Animation Blueprint (the villains).
 * It cross-fades between an idle and a move loop by the owner's speed, and plays one "action" on top
 * (attack, hit reaction, stun loop, knock-up, death) that fades in and out instead of snapping.
 * Additive animations (most flinches, some recoils) are layered over all of that instead of replacing it.
 */
UCLASS(Transient, NotBlueprintable)
class UPWSimpleAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	void SetLocomotion(UAnimSequence* InIdle, UAnimSequence* InMove);
	/**
	 * Keeps the body over its feet whatever the animation does: for animations made to carry the character along
	 * (a lunge, a roll) on a character that the game moves itself.
	 */
	bool bPinToSpot = false;
	bool HasLocomotion() const { return Idle != nullptr; }

	/**
	 * Plays Anim over the idle/move loop. A running action is only replaced by one of the same or a higher priority.
	 * bHoldEnd keeps the last frame (deaths); bLoop keeps it going until StopAction (stuns).
	 */
	bool PlayAction(UAnimSequence* Anim, int32 Priority, float BlendIn = 0.12f, float BlendOut = 0.2f, bool bLoop = false, bool bHoldEnd = false, float Rate = 1.f);
	/** Fades the action out if it is Anim (or whatever it is, when Anim is null). */
	void StopAction(const UAnimSequence* Anim = nullptr);

	bool IsActionPlaying() const { return bActionActive; }
	const UAnimSequence* GetAction() const { return bActionActive ? Action.Get() : nullptr; }
	/** The additive animation being layered on top right now, if any. */
	const UAnimSequence* GetOverlay() const { return bOverlayActive ? Overlay.Sequence.Get() : nullptr; }
	const FPWAnimTrack& GetOverlayTrack() const { return Overlay; }
	/** The animation on top of the stack: what the character is mostly showing right now. */
	const UAnimSequence* GetCurrentSequence() const { return Tracks.Num() > 0 ? Tracks.Last().Sequence.Get() : nullptr; }
	int32 GetNumTracks() const { return Tracks.Num(); }
	int32 GetActionsPlayed() const { return ActionsPlayed; }

	/** Game thread, once a frame (from the proxy): moves time on and decides what should be showing. */
	void Advance(float DeltaSeconds);
	const TArray<FPWAnimTrack>& GetTracks() const { return Tracks; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

	void Push(UAnimSequence* Anim, bool bLoop, float BlendTime, float Rate);

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Move;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Action;
	UPROPERTY(Transient) TArray<FPWAnimTrack> Tracks;
	UPROPERTY(Transient) FPWAnimTrack Overlay;
	bool bOverlayActive = false;
	float OverlayBlendOut = 0.2f;

	bool bActionActive = false;
	bool bActionLoop = false;
	bool bActionHold = false;
	bool bActionRestart = false;
	int32 ActionPriority = 0;
	float ActionBlendIn = 0.12f;
	float ActionBlendOut = 0.2f;
	float ActionRate = 1.f;
	float NextBlendTime = 0.2f;
	bool bMoving = false;
	int32 ActionsPlayed = 0;
};
