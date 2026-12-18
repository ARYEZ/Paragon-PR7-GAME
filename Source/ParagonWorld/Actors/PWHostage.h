#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWHostage.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * A citizen held by a gang. Once the captors are down the hero frees them (E), and they then
 * follow the hero on foot until they are back with the contact.
 */
UCLASS()
class APWHostage : public AActor
{
	GENERATED_BODY()

public:
	APWHostage();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Setup(const FString& InName) { HostageName = InName; Dress(); }
	/** Which citizen look this one wears (-1 for the plain hostage model), and how many parts were recoloured. */
	int32 GetLookIndex() const { return LookIndex; }
	int32 GetPaintedParts() const { return PaintedParts; }
	USkeletalMeshComponent* GetBodyMesh() const { return Mesh; }
	const FString& GetHostageName() const { return HostageName; }

	bool IsCaptive() const { return !bFreed && !bSafe; }
	bool IsFollowing() const { return bFreed && !bSafe; }
	bool IsSafe() const { return bSafe; }
	bool IsInRange(const AActor* Other) const;

	/** Starts following Leader. */
	void Free(AActor* Leader);
	/** Home and dry: stops following and leaves after a few seconds. */
	void MakeSafe();
	/** Through a mission door with the hero: straight to Location, feet on the ground there. */
	void JumpTo(const FVector& Location) { SetActorLocation(OnGround(Location)); }

	/** Ground covered on foot since being freed, in cm (for the self-test). */
	float GetDistanceWalked() const { return DistanceWalked; }

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PlaceholderBody;

	FString HostageName = TEXT("A citizen");
	/** Picks the citizen look that goes with the name and puts it on. */
	void Dress();
	int32 LookIndex = -1;
	int32 PaintedParts = 0;
	float BaseScale = 1.f;
	TWeakObjectPtr<AActor> Leader;
	bool bFreed = false;
	bool bSafe = false;
	float DistanceWalked = 0.f;

	/** Simple animation: idle while waiting, a jog while following. */
	UPROPERTY(Transient) TObjectPtr<class UAnimSequenceBase> IdleSequence;
	UPROPERTY(Transient) TObjectPtr<class UAnimSequenceBase> MoveSequence;
	bool bMoveAnimPlaying = false;
	void SetMoving(bool bMoving);

	/** Keeps this far behind the hero, runs at this speed, and catches up in one step past this distance. */
	float FollowDistance = 260.f;
	float FollowSpeed = 700.f;
	float CatchUpDistance = 2500.f;

	/** Puts the feet on whatever ground is under Location. */
	FVector OnGround(const FVector& Location) const;
};
