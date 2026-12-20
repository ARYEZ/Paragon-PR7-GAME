#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWPsychicFX.generated.h"

class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UPoseableMeshComponent;
class UMaterialInstanceDynamic;

enum class EPWPsi : uint8
{
	Bolt, Hit, Glance, Lance, Burst, Lift, Mend, Scream, Storm, Barrier, Lock,
	Drain, Dread, Nightmare, Focus, Echo, Aura, Flare, Turn, Hush, Dream, Familiar, Veil, Break
};

/** Cosmetic only. All positions are world space. No traces, gameplay callbacks or random rolls. */
UCLASS(Transient, NotBlueprintable)
class APWPsychicFX : public AActor
{
	GENERATED_BODY()

public:
	APWPsychicFX();
	static APWPsychicFX* Play(AActor* Context, EPWPsi Style, FVector Origin, float Seconds,
		float Size = 1.f, FVector Destination = FVector::ZeroVector, AActor* Follow = nullptr, float HalfAngle = 0.f);
	virtual void Tick(float DeltaSeconds) override;
	bool HasStrokes() const;
	EPWPsi GetStyle() const { return Kind; }

private:
	void Draw();
	void DrawV2(float U, float Fast, float Fade, float H);
	void StartAccents();
	void UpdateAccents(float Fade);
	FLinearColor Palette() const;
	FVector BoltAxis() const;
	FVector Rift() const;

	UPROPERTY() TObjectPtr<class UNiagaraComponent> Beam;
	UPROPERTY() TObjectPtr<class UNiagaraComponent> Pulse;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Impact;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Membrane;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GlassTint;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Fragments;
	bool bV2 = false;
	bool bDual = false;
	bool bSpell = false;
	bool bHitPulse = false;
	void Line(FVector A, FVector B, float Width, bool bCore = false);
	void Arc(FVector Center, FVector X, FVector Y, float Radius, float Width, bool bCore = false,
		float Start = 0.f, float Sweep = 2.f * PI);
	void Spray(FVector Center, float Distance, float Phase, int32 Count, float Rise);
	void CapturePose();

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ink;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Core;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Ghost;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Wash;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Hot;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Silhouette;
	TWeakObjectPtr<AActor> Anchor;
	TWeakObjectPtr<class APWPlayerCharacter> Caster;
	TWeakObjectPtr<class UAnimMontage> CastMontage;
	FVector Palm = FVector::ZeroVector, OtherPalm = FVector::ZeroVector;
	float AccentTime = 0.f;
	float HandBeat = 0.f;
	bool bOneHand = false;
	bool bTrackingHands = false;
	void SampleCastHands();
	FVector BoltTail() const;
	EPWPsi Kind = EPWPsi::Hit;
	TArray<FTransform> OuterLines, InnerLines;
	FVector Here = FVector::ZeroVector;
	FVector OriginPoint = FVector::ZeroVector;
	FVector EndPoint = FVector::ZeroVector;
	FVector LastPose = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
	float Radius = 1.f;
	float Angle = 0.f;
	FVector RippleNormal = FVector::ForwardVector;
	float PreviousHealth = 0.f;
	float RippleAge = 10.f;
	float PoseAge = 10.f;
	bool bEnergy = false;
	bool bFollowing = false;
	bool bAirborne = false;
	bool bFine = true;
};
