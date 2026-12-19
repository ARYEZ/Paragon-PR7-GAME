#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWEnergyFX.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UNiagaraComponent;
class UStaticMeshComponent;

/**
 * The look of the energy powers (the Arclight set). Each effect is a handful of our own shapes (Content/PW/Energy, made
 * from the .obj models in Art/Energy) that grow, spin and fade, with splinters of light and a lamp. For the eye only:
 * the powers decide what is hit.
 */
UCLASS()
class APWEnergyFX : public AActor
{
	GENERATED_BODY()

public:
	APWEnergyFX();
	virtual void Tick(float DeltaSeconds) override;

	/** The flash at the hand as a shot leaves it. */
	static APWEnergyFX* Flash(const UObject* WorldContext, const FVector& Where, const FVector& Direction, float Size, const FLinearColor& Color);
	/** The bolt itself, flying along with a projectile until that is gone. */
	static APWEnergyFX* Bolt(AActor* Projectile, float Size, const FLinearColor& Color);
	/** Where a shot lands. Away points back out of whatever was hit. */
	static APWEnergyFX* Impact(const UObject* WorldContext, const FVector& Where, const FVector& Away, float Size, const FLinearColor& Color);
	static APWEnergyFX* Beam(const UObject* WorldContext, const FVector& Start, const FVector& End, float Width, float Seconds, const FLinearColor& Color);
	static APWEnergyFX* Cone(const UObject* WorldContext, const FVector& Origin, const FVector& Direction, float Range, float HalfAngleDegrees, const FLinearColor& Color);
	/** Light gathering in the hands of Holder (or round its whole body), for as long as a power takes to charge. */
	static APWEnergyFX* Charge(class APWCharacterBase* Holder, float Seconds, float Size, bool bWholeBody, const FLinearColor& Color);
	static APWEnergyFX* Explosion(const UObject* WorldContext, const FVector& Where, float Radius, const FLinearColor& Color);
	/** The biggest one: everything within Radius, with a pillar of light. */
	static APWEnergyFX* Nova(const UObject* WorldContext, const FVector& Where, float Radius, const FLinearColor& Color);

	/** True for the effect names APWPowerVisual hands over to this class ("ArcBolt", "ArcHit", ...). */
	static bool Handles(FName Key);
	/** One of those by name, the way the powers ask for particle effects. */
	static void Play(const UObject* WorldContext, FName Key, const FVector& Where, const FRotator& Rotation, float Scale, USceneComponent* AttachTo);
	static FLinearColor GetColor() { return FLinearColor(0.04f, 0.3f, 1.f); }

	/** Cuts an effect short (a charge that was interrupted). */
	void EndSoon(float Seconds);
	static void Preload();

	// --- For the self-test ---
	static int32 GetNumPlayed();
	/** 0: soft glows. 1: inked, with hard edges and a dark line (the console's pw.ArcInk). */
	static float GetInk(const UObject* WorldContext);
	static TArray<FString> GetMissing();

private:
	// One ribbon and one brief emission at most. Both components belong to this effect.
	void AddLaserCore(int32 Style, float Length, float Seconds);
	void AddLaserBurst(int32 Style, bool bHit, float Scale);
	void UpdateLaser(float Cut);
	float TrailReach() const;
	TWeakObjectPtr<UNiagaraComponent> LaserCore;
	TWeakObjectPtr<UNiagaraComponent> LaserBurst;
	float CoreSeconds = 0.f;
	float BurstSeconds = 0.f;
	bool bDualCore = false;
	bool bWorldEnd = false;
	bool bImpactBurst = false;

protected:
	/** One shape and what happens to it over its life. */
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		TWeakObjectPtr<UMaterialInstanceDynamic> Paint;
		FVector PlaceA = FVector::ZeroVector, PlaceB = FVector::ZeroVector; // against the effect
		FVector SizeA = FVector::OneVector, SizeB = FVector::OneVector;
		FQuat Turned = FQuat::Identity;
		float Spin = 0.f;          // degrees a second round its own length
		float Delay = 0.f, Life = 0.3f;
		float Grow = 0.4f;         // below 1: fast at first, then easing out
		float Rise = 0.05f;        // how much of its life it takes to light up
		float Power = 1.f;         // how quickly it dims: higher stays bright longer
		float Bright = 1.f;
		float DissolveA = -0.2f, DissolveB = -0.2f;
		bool bFaceViewer = false;
		bool bFlatShape = false;   // a flat shape of ours (it faces X) and not the engine's card
		bool bBall = false;        // thins out when the camera is inside it
		bool bShell = false;       // a ring: thins out while its wall passes the camera
		float Stretch = 0.f;       // a beam behind a flying bolt: reaches back to where it was fired, at most this far (cm)
		float Flicker = 0.f;       // times a second it jumps to another turn (lightning never holds still)
		float Roll = 0.f;
		float Blink = 1.f;
		float NextFlick = 0.f;
	};
	/** A piece of broken street: thrown, tumbling, bouncing once. */
	struct FRock
	{
		FVector Place, Speed, Axis;
		float Angle = 0.f, Size = 1.f, Life = 1.f;
		bool bBounced = false;
	};
	struct FSplinter
	{
		FVector Place, Speed;
		float Life = 0.4f, Delay = 0.f, Size = 1.f;
	};

	static APWEnergyFX* Make(const UObject* WorldContext, const FVector& Where, const FVector& Direction, const FLinearColor& Color, float Seconds);
	FPiece& AddShape(const TCHAR* Shape, float Delay, float Life);
	/** A flash that always faces the viewer. Size in cm across. */
	FPiece& AddFlash(const FVector& Place, float SizeFrom, float SizeTo, float Delay, float Life, float Bright = 1.f);
	/** A beam drawn the comic way, in solid bands: a broad white core, a pale edge to it and a sheath of the power's colour. */
	void AddBands(float Length, float Width, float Delay, float Life, float Stretch = 0.f);
	void SetPaint(FPiece& Piece, const TCHAR* Name, float Value);
	/** A flat shape of ours turned to the viewer: an impact star, a swarm of crackle dots. Size in cm across. Ink: one flat tone (black, by default) instead of glowing. */
	FPiece& AddFlat(const TCHAR* Shape, const FVector& Place, float SizeFrom, float SizeTo, float Delay, float Life, bool bInk = false, const FLinearColor& InkColor = FLinearColor::Black);
	/** Forks of lightning from Place, at most SpreadDegrees away from Way, that jump about for as long as they live. */
	void AddArcs(int32 Count, float LengthFrom, float LengthTo, const FVector& Way, float SpreadDegrees, float Delay, float Life, const FVector& Place = FVector::ZeroVector);
	/** Chunks of the street thrown up from the ground under the effect (none where there is no ground). */
	void AddRubble(int32 Count, float SpeedFrom, float SpeedTo, float Size);
	/** The comic-book hit: a black star, a bright one over it and a swarm of crackle dots. Size in cm across. */
	void AddPow(const FVector& Place, float Size, float Seconds);
	/** Makes the newest Count pieces last like a bolt's: lit at once and until the effect is cut. */
	void HoldLast(int32 Count, float Rise);
	/** Splinters thrown out round X, at most SpreadDegrees away from it (180 = every way). */
	void AddSplinters(int32 Count, float SpreadDegrees, float SpeedFrom, float SpeedTo, float LifeFrom, float LifeTo, float Size);
	void SetLamp(float Brightness, float Radius, const FVector& Place = FVector::ZeroVector);
	void PlacePieces(float Now);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPointLightComponent> Lamp;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Splinters;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UInstancedStaticMeshComponent> Rubble;
	TArray<FRock> Rocks;
	float FloorZ = 0.f;
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Kept;

	TArray<FPiece> Pieces;
	TArray<FSplinter> Flying;
	FLinearColor Tint = FLinearColor::White;
	TWeakObjectPtr<AActor> Follow;      // gone = the effect is over
	TWeakObjectPtr<class APWCharacterBase> Hands; // stays at this character's hands
	bool bFollowing = false;
	FVector StretchFrom = FVector::ZeroVector;
	bool bGathering = false;            // splinters fly in instead of out
	float Duration = 0.5f;
	float Age = 0.f;
	float LampBrightness = 0.f;
	float Gravity = 500.f;
	float CutAt = -1.f, CutFor = 0.1f;
};
