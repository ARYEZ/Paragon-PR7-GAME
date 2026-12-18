#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWPsychicFX.generated.h"

class APWCharacterBase;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UPoseableMeshComponent;
class UMaterialInstanceDynamic;

enum class EPWPsi : uint8
{
	Bolt, Hit, Glance, Lance, Burst, Lift, Mend, Scream, Storm, Barrier, Lock,
	Drain, Dread, Nightmare, Focus, Echo, Aura, Flare, Turn, Hush, Dream, Familiar, Veil, Break
};

/** Cosmetic only. All positions are world space. Ground queries only. No gameplay callbacks or random rolls. */
UCLASS(Transient, NotBlueprintable)
class APWPsychicFX : public AActor
{
	GENERATED_BODY()

public:
	APWPsychicFX();
	static APWPsychicFX* Play(AActor* Context, EPWPsi Style, FVector Origin, float Seconds,
		float Size = 1.f, FVector Destination = FVector::ZeroVector, AActor* Follow = nullptr, float HalfAngle = 0.f, AActor* ImpactSubject = nullptr);
	virtual void Tick(float DeltaSeconds) override;
	bool HasStrokes() const;
	bool HasBrush() const;
	bool HasWeight() const { return bWeighted && Hold > 0.f; }
	bool HasVolume() const;
	EPWPsi GetStyle() const { return Kind; }

private:
	void Draw();
	void InitBrush();
	void DrawBrush(float Fade, float U, float Fast, float H);
	void Line(FVector A, FVector B, float Width, bool bCore = false);
	void Arc(FVector Center, FVector X, FVector Y, float Radius, float Width, bool bCore = false,
		float Start = 0.f, float Sweep = 2.f * PI);
	void Spray(FVector Center, float Distance, float Phase, int32 Count, float Rise);
	void CapturePose(APWCharacterBase* Model = nullptr);
	void InitWeight();
	void DrawGround(float Seconds);
	void ImpactBeat();
	void CastRecoil();
	void InitVolume();
	void DrawVolume(float Fade, float U, float Fast, float H);
	void DrawDetail(float U, float Fast, float H);
	void DrawCast();
	void Fork(FVector Start, FVector End, float Spread, float Width, int32 Seed);
	void DrawTail(float DeltaSeconds);
	void ShowPose(float Opacity);

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Chips;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Scar;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Scorch;
	FVector Ground = FVector::ZeroVector;
	FVector GroundUp = FVector::UpVector;
	FVector GroundA = FVector::ForwardVector;
	FVector GroundB = FVector::RightVector;
	float Hold = 0.f;
	bool bWeighted = false;
	bool bCastPose = false;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Volume;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Surface;
	TWeakObjectPtr<APWCharacterBase> Caster;
	TWeakObjectPtr<APWCharacterBase> Subject;
	TArray<FVector> History;
	float TrailClock = 0.f;
	float TailAge = 0.f;
	int32 Quality = 0;
	bool bTail = false;
	bool bShellPose = false;
	bool bNewLight = false;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Brush;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Paint;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Ink;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Core;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UPoseableMeshComponent> Ghost;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Wash;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Hot;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Silhouette;
	TWeakObjectPtr<AActor> Anchor;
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
