#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Actor.h"
#include "PWContactNPC.generated.h"

class UCapsuleComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** Mission giver. Walk up and press E. */
UCLASS()
class APWContactNPC : public AActor
{
	GENERATED_BODY()

public:
	APWContactNPC();

	virtual void Tick(float DeltaSeconds) override;
	bool IsInRange(const AActor* Other) const;
	/** Turns round to whoever is speaking to them, and back again once they have gone. */
	void Face(const AActor* Who);
	/** Which way they face when nobody is about (they turn to a hero who comes near). */
	FVector GetHomeForward() const { return HasActorBegunPlay() ? FRotator(0.f, HomeYaw, 0.f).Vector() : GetActorForwardVector(); }
	/** How many times any contact has turned to a hero walking up, and how many of those came with a greeting. */
	static int32 GetTotalNotices();
	static int32 GetTotalGreets();
	int32 GetNumIdleGestures() const { return IdleGestures.Num(); }
	/** Plays one of the waiting gestures now (the self-test's way in); false with none to play. */
	bool PlayIdleGesture();
	const FText& GetContactName() const { return ContactName; }
	/** The model this contact wears and how many of its parts were recoloured (for the self-test). */
	USkeletalMeshComponent* GetBodyMesh() const { return Mesh; }
	int32 GetPaintedParts() const { return PaintedParts; }

	UPROPERTY(EditAnywhere, Category = "Contact")
	FText ContactName;

	UPROPERTY(EditAnywhere, Category = "Contact", meta = (MultiLine = true))
	FText MissionBriefing;

	UPROPERTY(EditAnywhere, Category = "Contact", meta = (MultiLine = true))
	FText MissionReminder;

	UPROPERTY(EditAnywhere, Category = "Contact", meta = (MultiLine = true))
	FText MissionDebrief;

	UPROPERTY(EditAnywhere, Category = "Contact", meta = (MultiLine = true))
	FText IdleLine;

	UPROPERTY(EditAnywhere, Category = "Contact")
	float InteractRange = 300.f;

	/** Heroes below this level are told to come back later. */
	UPROPERTY(EditAnywhere, Category = "Contact")
	int32 MinLevel = 1;

	/** A rift researcher: every job is about the Hollow (beast hunts and rescues, turn about). */
	UPROPERTY(EditAnywhere, Category = "Contact")
	bool bRiftContact = false;

	/** Runs a neighbourhood watch: her jobs are people to bring home and stolen goods to fetch back, turn about. */
	UPROPERTY(EditAnywhere, Category = "Contact")
	bool bWatchContact = false;

	/** Runs the police breach unit: every job of hers is behind a door, inside a building. */
	UPROPERTY(EditAnywhere, Category = "Contact")
	bool bBreachContact = false;

	/** Stands in a safe place and has no jobs of their own: tells a hero which line has work for them (not an editor setting). */
	bool bReferral = false;

	/** Placeholder body colour when no model is configured. */
	FLinearColor PlaceholderColor = FLinearColor(0.2f, 0.9f, 0.4f);

protected:
	virtual void BeginPlay() override;
	int32 PaintedParts = 0;
	TWeakObjectPtr<const AActor> Facing;
	/** Looks for a hero walking up, a few times a second. */
	void Notice();
	FTimerHandle NoticeTimer;
	bool bNoticed = false;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> GreetAnim;
	/** Small things done while waiting, and the time until the next one. */
	UPROPERTY()
	TArray<TObjectPtr<class UAnimSequence>> IdleGestures;
	float GestureTime = 6.f;
	/** From how far a contact turns to a hero coming their way. */
	float NoticeRange = 900.f;
	float HomeYaw = 0.f;

	UPROPERTY(VisibleAnywhere, Category = "Contact")
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Contact")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Contact")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;
};
