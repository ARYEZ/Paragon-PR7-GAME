#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWCityLife.generated.h"

class UBoxComponent;
class UCapsuleComponent;
class UPoseableMeshComponent;
class USkeletalMeshComponent;
class USpotLightComponent;
class UStaticMeshComponent;
class UAnimSequenceBase;
class UMaterialInstanceDynamic;
class UParticleSystemComponent;
struct FPWCityCarLook;
struct FPWCostume;

/** A line along the ground that something can travel, measured in cm from its start. */
struct FPWCityPath
{
	TArray<FVector> Points;
	TArray<float> Starts;
	float Length = 0.f;

	void Set(TArray<FVector>&& InPoints);
	FVector At(float Distance) const;
	FVector DirectionAt(float Distance) const;
	/** A smooth turn from one place and heading to another. */
	static FPWCityPath Curve(const FVector& From, const FVector& FromDir, const FVector& To, const FVector& ToDir);
};

/** One moving car. It only shows and carries; APWCityLife does the driving. The hero can stand on the roof; villains pass through. */
UCLASS()
class APWCityCar : public AActor
{
	GENERATED_BODY()

public:
	APWCityCar();
	void Setup(const FPWCityCarLook& Look);
	/** Puts the car on the road and turns its wheels by the distance driven. */
	void Drive(const FVector& Location, const FVector& Direction, float Distance, float Steer);
	void SetLamps(bool bHeadlights, bool bBraking, float Glow);
	/** The engine: heard only near the listener, higher and louder with speed. */
	void SetEngine(float Speed, float Distance);

protected:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Box;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPoseableMeshComponent> Body;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpotLightComponent> Headlight;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> LampMIDs;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> Lamps;
	TArray<FName> WheelBones;
	TArray<FTransform> WheelRest;
	float Roll = 0.f;
	int32 LampState = -1;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> Engine;
	float EngineSpeed = 0.f;
	float EngineTone = 1.f;
};

/** Somebody on the sidewalk. Only shows; APWCityLife does the walking. */
UCLASS()
class APWPedestrian : public AActor
{
	GENERATED_BODY()

public:
	APWPedestrian();
	void Setup(const FPWCostume& Look, float SizeScale);
	/** 0 stands, up to a brisk walk walks, faster runs. */
	void SetPace(float Speed);

	UPROPERTY(VisibleAnywhere) TObjectPtr<UCapsuleComponent> Capsule;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Mesh;

protected:
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> Idle;
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> Walk;
	UPROPERTY(Transient) TObjectPtr<UAnimSequenceBase> Run;
	int32 Playing = -1;
};

/**
 * The living city: traffic that keeps to its lanes, stops at the lights and for anyone in the road; people on the
 * sidewalks who cross on their signal and run from fights; working traffic lights; steam from the manholes.
 * Everything comes from the asset settings (CityLife). The level is not changed on disk: the parked cars that stand
 * in the driving lanes are only hidden while the game runs.
 */
UCLASS()
class PARAGONWORLD_API APWCityLife : public AActor
{
	GENERATED_BODY()

public:
	APWCityLife();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	static APWCityLife* Get(const UObject* WorldContext);

	/** Something people will talk about for the next few minutes. */
	void SetNews(const FString& BossName);

	// --- For the self-test ---
	int32 GetNumCars() const { return Cars.Num(); }
	int32 GetNumPeople() const { return People.Num(); }
	int32 GetNumSignals() const { return Signals.Num(); }
	int32 GetNumVents() const { return Vents.Num(); }
	int32 GetNumHidden() const { return HiddenCars; }
	float GetDistanceDriven() const { return DistanceDriven; }
	float GetDistanceWalked() const { return DistanceWalked; }
	int32 GetNumFleeing() const;
	int32 GetJunctionsCrossed() const { return JunctionsCrossed; }
	/** Cars that entered a junction while the other street had green. */
	int32 GetRedRuns() const { return RedRuns; }
	/** The shortest distance between the middles of any two cars, in cm. */
	float GetClosestCars() const;
	float GetCarSpeed(const AActor* Car) const;
	TArray<FString> Describe() const;
	/** The driving lane nearest to Where: a point on it and the way traffic moves there. */
	bool FindLane(const FVector& Where, FVector& OutPoint, FVector& OutDirection) const;
	/** A new car in the lane at Where, Distance short of it and driving towards it. */
	AActor* PutCarBefore(const FVector& Where, float Distance);
	AActor* PutPersonNear(const FVector& Where);

protected:
	struct FNode { FVector2D Where = FVector2D::ZeroVector; TArray<int32> Streets; bool bJunction = false; float Clock = 0.f; };
	struct FStreet { TArray<FVector2D> Line; float HalfWidth = 1000.f; int32 Nodes[2] = { -1, -1 }; int32 Axis[2] = { 0, 0 }; };
	struct FLane { FPWCityPath Path; int32 Street = 0; int32 Dir = 1; int32 Index = 0; int32 From = -1; int32 To = -1; int32 ToAxis = 0; bool bOpen = true; };
	struct FTrack { FPWCityPath Path; int32 Street = 0; int32 Side = 1; };
	struct FCar
	{
		TWeakObjectPtr<APWCityCar> Actor;
		int32 Lane = 0;
		int32 Next = INDEX_NONE;
		float S = 0.f;
		float Speed = 0.f;
		float Cruise = 950.f;
		bool bTurning = false;
		FPWCityPath Turn;
		float NextS = 0.f;
		float TurnSpeed = 500.f;
		float Blocked = 0.f;
		bool bBlockedByPawn = false;
		float Patience = 1.5f;
		FVector Dir = FVector::ForwardVector;
	};
	enum class EWalk : uint8 { Walk, Stand, Wait };
	struct FPerson
	{
		TWeakObjectPtr<APWPedestrian> Actor;
		int32 Look = 0;
		int32 Track = 0;
		int32 Dir = 1;
		float S = 0.f;
		float Pace = 150.f;
		float Offset = 0.f;
		float Dodge = 0.f;
		EWalk State = EWalk::Walk;
		float Timer = 0.f;
		float Fear = 0.f;
		float TurnBackTimer = 0.f;
		bool bLinking = false;
		bool bCrossing = false;
		FPWCityPath Link;
		float LinkS = 0.f;
		int32 NextTrack = INDEX_NONE;
		int32 NextDir = 1;
		int32 CrossNode = INDEX_NONE;
		int32 CrossAxis = 0;
		TWeakObjectPtr<AActor> Facing;
	};
	struct FObstacle { FVector Where; float Radius; int32 Car; bool bPawn; };
	struct FSignal { int32 Node = 0; int32 Axis = 0; FVector Middle = FVector::ZeroVector; FVector Front = FVector::ForwardVector; int32 Showing = -1; };

	void BuildStreets();
	void ClearParkedCars();
	void BuildLanes();
	void BuildTracks();
	void BuildSignals();
	void BuildVents();
	/** Shifts a line sideways, within Slack of where it wants to be, so it goes round whatever stands in the way. Returns the number of samples still blocked. */
	int32 FitLine(const TArray<FVector2D>& Centre, const TArray<FVector2D>& Right, float Want, float Slack, const FVector& HalfBox, TArray<FVector>& Out) const;
	/** How far the crossing street reaches along this one, from the middle of the junction. */
	float GetTrim(int32 Street, int32 End) const;

	/** Axis 0 = streets running along X, 1 = along Y. */
	bool IsGreen(int32 Node, int32 Axis, float* OutLeft = nullptr) const;
	bool IsAmber(int32 Node, int32 Axis) const;

	void TickCars(float DeltaSeconds);
	void TickPeople(float DeltaSeconds);
	/** Somebody has come to the end of their sidewalk: round the corner, across the street, or back. */
	void LeaveTrack(FPerson& Person);
	void TickSignals();
	void TickVents();
	void TickTalk(float DeltaSeconds);
	bool AddCar(bool bAnywhere);
	bool AddPeople(bool bAnywhere);
	void PlaceCar(FCar& Car, float Moved, float Steer);
	/** Swings a car round into the lane going the other way. False when there is no room. */
	bool TurnBack(int32 CarIndex);
	int32 SpawnCar(int32 Lane, float S);
	int32 SpawnPerson(int32 Track, float S, int32 Dir);
	int32 PickNextLane(int32 Lane) const;
	bool IsSeen(const FVector& Where, float SureDistance) const;
	void GatherObstacles();
	bool IsLaneFree(const FLane& Lane, float S, float Room, int32 Except) const;
	FVector OnGround(const FVector& Where) const;
	FVector GetViewer() const;
	int32 CountSpeech() const;

	TArray<FNode> Nodes;
	TArray<FStreet> Streets;
	TArray<FLane> Lanes;
	TArray<FTrack> Tracks;
	TArray<FCar> Cars;
	TArray<FPerson> People;
	TArray<FObstacle> Obstacles;
	TArray<FVector> Fights;
	TArray<FVector> Gangs;
	TArray<FSignal> Signals;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> SignalLamps;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> SignalMIDs;
	UPROPERTY(Transient) TArray<TObjectPtr<UParticleSystemComponent>> Vents;

	float Clock = 0.f;
	float SpawnTimer = 0.f;
	float SlowTimer = 0.f;
	float TalkTimer = 12.f;
	bool bFilled = false;
	bool bDark = false;
	float LampGlow = 1.f;
	int32 HiddenCars = 0;
	bool bToldPaint = false;
	float DistanceDriven = 0.f;
	float DistanceWalked = 0.f;
	int32 JunctionsCrossed = 0;
	int32 RedRuns = 0;
	FString News;
	double NewsUntil = 0.0;
};
