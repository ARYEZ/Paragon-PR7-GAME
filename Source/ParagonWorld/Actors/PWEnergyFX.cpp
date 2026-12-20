#include "Actors/PWEnergyFX.h"
#include "Actors/PWCityLook.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/PWCharacterBase.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PWAssetSettings.h"
#include "Core/PWFeel.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraParameterStore.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "NiagaraUserRedirectionParameterStore.h"
#include "Misc/PackageName.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace PWEnergyArt
{
	static int32 NumPlayed = 0;
	static constexpr float MaxTrail = 2200.f;
	static const TCHAR* const Shapes[] = { TEXT("Tube"), TEXT("Cone"), TEXT("Comet"), TEXT("Orb"), TEXT("Ring"), TEXT("Helix"), TEXT("Shard"), TEXT("Burst"),
		TEXT("Arc1"), TEXT("Arc2"), TEXT("Arc3"), TEXT("Arc4"), TEXT("Star1"), TEXT("Star2"), TEXT("Crackle1"), TEXT("Crackle2"), TEXT("Ragged"), TEXT("Dome"), TEXT("Crown"),
		TEXT("Chunk1"), TEXT("Chunk2"), TEXT("Chunk3") };
	static TAutoConsoleVariable<float> CVarInk(TEXT("pw.ArcInk"), -1.f, TEXT("Energy powers: 0 = light as it would really look, 1 = inked like a comic with hard edges and a dark line, -1 = whichever fits the look of the game (the comic ink on F7)."));

	/** Loaded once and never let go of. */
	template <typename T> static T* Find(const FString& Path)
	{
		static TMap<FString, T*> Loaded;
		if (T** Known = Loaded.Find(Path)) { return *Known; }
		T* Found = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Found) { Found->AddToRoot(); }
		return Loaded.Add(Path, Found);
	}

	// The drawn bands own the silhouette. Niagara only adds moving detail over them.
	// Seen in the engine: the pack's beams read User.LaserEnd as a world position. A local end draws a streak towards the middle of the map.
	static TAutoConsoleVariable<int32> CVarLaser(TEXT("pw.ArcLaser"), 2,
		TEXT("Optional Arclight accents for new shots. 0 = drawn only, 1 = local beam end (wrong for this pack, kept for comparison), 2 = world beam end."));

	static UNiagaraSystem* LaserAsset(FName Slot)
	{
		const auto* Ref = UPWAssetSettings::Get()->ArcLaserSystems.Find(Slot);
		if (!Ref || Ref->IsNull()) { return nullptr; }
		if (!Ref->IsValid() && !FPackageName::DoesPackageExist(Ref->ToSoftObjectPath().GetLongPackageName())) { return nullptr; }
		return Find<UNiagaraSystem>(Ref->ToSoftObjectPath().ToString());
	}

	static bool Exposes(UNiagaraSystem* System, FName Key, const FNiagaraTypeDefinition& Type)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Key)) != INDEX_NONE;
	}

	static UNiagaraComponent* Accent(APWEnergyFX* Owner, const TCHAR* Role, int32 Style)
	{
		if (CVarLaser.GetValueOnGameThread() <= 0 || Owner->GetNetMode() == NM_DedicatedServer ||
			APWEnergyFX::GetInk(Owner) >= 0.5f) { return nullptr; }

		const FName Slot(*FString::Printf(TEXT("%s%d"), Role, Style));
		UNiagaraSystem* System = LaserAsset(Slot);
		if (!System) { return nullptr; }
		const bool bCore = FCString::Strcmp(Role, TEXT("Core")) == 0;
		if (bCore && !Exposes(System, TEXT("User.LaserEnd"), FNiagaraTypeDefinition::GetVec3Def())) { return nullptr; }
		const bool bDual = bCore && Style == 3;
		if (!Exposes(System, bDual ? TEXT("User.Color_01") : TEXT("User.Color"), FNiagaraTypeDefinition::GetColorDef()) ||
			(bDual && !Exposes(System, TEXT("User.Color_02"), FNiagaraTypeDefinition::GetColorDef()))) { return nullptr; }

		UNiagaraComponent* Part = NewObject<UNiagaraComponent>(Owner, NAME_None, RF_Transient);
		Part->SetupAttachment(Owner->GetRootComponent());
		Part->SetAutoActivate(false);
		Part->SetAutoDestroy(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCastShadow(false);
		Part->SetTranslucentSortPriority(4); // the white band is priority 3
		Part->ComponentTags.Add(Slot);
		Part->SetAsset(System, true);
		Part->RegisterComponent();
		return Part->IsRegistered() ? Part : nullptr;
	}

	static FLinearColor Light(const FLinearColor& Color, float Gain)
	{
		return FLinearColor(Color.R * Gain, Color.G * Gain, Color.B * Gain, Color.A);
	}

	static void SetHitGate(UNiagaraComponent* Part, bool bOpen)
	{
		for (const FName Key : { FName(TEXT("User.IsSpawn")), FName(TEXT("User.SpawnHitIsSpawn")) })
		{
			if (Exposes(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetBoolDef())) { Part->SetVariableBool(Key, bOpen); }
			else if (Exposes(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetIntDef())) { Part->SetVariableInt(Key, bOpen ? 1 : 0); }
			else if (Exposes(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetFloatDef())) { Part->SetVariableFloat(Key, bOpen ? 1.f : 0.f); }
		}
	}

	static UStaticMesh* Shape(const TCHAR* Name) { return Find<UStaticMesh>(FString::Printf(TEXT("/Game/PW/Energy/SM_%s.SM_%s"), Name, Name)); }
	static UStaticMesh* Card() { return Find<UStaticMesh>(TEXT("/Engine/BasicShapes/Plane.Plane")); }
	static UMaterialInterface* Glow() { return Find<UMaterialInterface>(TEXT("/Game/PW/Energy/M_PW_Energy.M_PW_Energy")); }
	static UMaterialInterface* Flare() { return Find<UMaterialInterface>(TEXT("/Game/PW/Energy/M_PW_Flare.M_PW_Flare")); }
	static UMaterialInterface* Ink() { return Find<UMaterialInterface>(TEXT("/Game/PW/Energy/M_PW_Ink.M_PW_Ink")); }
	static UMaterialInterface* Stone() { return Find<UMaterialInterface>(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")); }
}

APWEnergyFX::APWEnergyFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork; // after the projectile and the hands it follows have moved

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Lamp = CreateDefaultSubobject<UPointLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Root);
	Lamp->SetCastShadows(false);
	Lamp->SetIntensityUnits(ELightUnits::Unitless);
	Lamp->SetIntensity(0.f);

	Splinters = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Splinters"));
	Splinters->SetupAttachment(Root);
	Splinters->SetUsingAbsoluteLocation(true);
	Splinters->SetUsingAbsoluteRotation(true);
	Splinters->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Splinters->SetCastShadow(false);
	Splinters->SetCanEverAffectNavigation(false);

	Rubble = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rubble"));
	Rubble->SetupAttachment(Root);
	Rubble->SetUsingAbsoluteLocation(true);
	Rubble->SetUsingAbsoluteRotation(true);
	Rubble->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rubble->SetCanEverAffectNavigation(false);
}

float APWEnergyFX::GetInk(const UObject* WorldContext)
{
	const float Asked = PWEnergyArt::CVarInk.GetValueOnGameThread();
	if (Asked >= 0.f) { return FMath::Clamp(Asked, 0.f, 1.f); }
	// Flat inked shapes belong on a comic page; over the realistic city the same powers are drawn as light.
	const APWCityLook* Look = APWCityLook::Get(WorldContext);
	return Look && Look->IsInkOn() ? 1.f : 0.f;
}

APWEnergyFX* APWEnergyFX::Make(const UObject* WorldContext, const FVector& Where, const FVector& Direction, const FLinearColor& Color, float Seconds)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || !PWEnergyArt::Glow() || !PWEnergyArt::Flare()) { return nullptr; }
	const FVector Along = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APWEnergyFX* FX = World->SpawnActor<APWEnergyFX>(APWEnergyFX::StaticClass(), Where, Along.Rotation(), Params);
	if (FX)
	{
		FX->Tint = Color;
		FX->Duration = Seconds;
		FX->Lamp->SetLightColor(Color);
		++PWEnergyArt::NumPlayed;
	}
	return FX;
}

APWEnergyFX::FPiece& APWEnergyFX::AddShape(const TCHAR* Shape, float Delay, float Life)
{
	const bool bFlash = !Shape;
	FPiece& Piece = Pieces.AddDefaulted_GetRef();
	Piece.Delay = Delay;
	Piece.Life = Life;
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
	Mesh->SetupAttachment(Root);
	Mesh->SetStaticMesh(bFlash ? PWEnergyArt::Card() : PWEnergyArt::Shape(Shape));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->SetReceivesDecals(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetVisibility(false);
	Mesh->RegisterComponent();
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(bFlash ? PWEnergyArt::Flare() : PWEnergyArt::Glow(), this);
	Paint->SetVectorParameterValue(TEXT("Tint"), Tint);
	Paint->SetScalarParameterValue(TEXT("Ink"), GetInk(this));
	Mesh->SetMaterial(0, Paint);
	Kept.Add(Mesh);
	Kept.Add(Paint);
	Piece.Mesh = Mesh;
	Piece.Paint = Paint;
	Piece.bBall = !bFlash && (FCString::Strcmp(Shape, TEXT("Orb")) == 0 || FCString::Strcmp(Shape, TEXT("Burst")) == 0);
	Piece.bShell = !bFlash && FCString::Strcmp(Shape, TEXT("Ring")) == 0;
	if (!bFlash && FCString::Strcmp(Shape, TEXT("Ring")) == 0)
	{
		// Waves are brightest at their running edge and fade away behind it.
		SetPaint(Piece, TEXT("SoftEnds"), 1.f);
		SetPaint(Piece, TEXT("StartSoft"), 0.9f);
		SetPaint(Piece, TEXT("EndSoft"), 0.08f);
		SetPaint(Piece, TEXT("AcrossCount"), 34.f);
		SetPaint(Piece, TEXT("AlongCount"), 1.5f);
	}
	return Piece;
}

APWEnergyFX::FPiece& APWEnergyFX::AddFlash(const FVector& Place, float SizeFrom, float SizeTo, float Delay, float Life, float Bright)
{
	FPiece& Piece = AddShape(nullptr, Delay, Life);
	Piece.bFaceViewer = true;
	Piece.PlaceA = Piece.PlaceB = Place;
	Piece.SizeA = FVector(SizeFrom / 100.f);
	Piece.SizeB = FVector(SizeTo / 100.f);
	Piece.Bright = Bright;
	SetPaint(Piece, TEXT("Turn"), FMath::FRandRange(0.f, 6.28f));
	SetPaint(Piece, TEXT("Ink"), 0.f); // a flash stays a soft glow behind the hard shapes
	return Piece;
}

APWEnergyFX::FPiece& APWEnergyFX::AddFlat(const TCHAR* Shape, const FVector& Place, float SizeFrom, float SizeTo, float Delay, float Life, bool bInk, const FLinearColor& InkColor)
{
	FPiece& Piece = AddShape(Shape, Delay, Life);
	Piece.bFaceViewer = true;
	Piece.bFlatShape = true;
	Piece.bBall = false;
	Piece.PlaceA = Piece.PlaceB = Place;
	Piece.SizeA = FVector(SizeFrom / 100.f);
	Piece.SizeB = FVector(SizeTo / 100.f);
	Piece.Roll = FMath::FRandRange(0.f, 6.28f);
	UMaterialInstanceDynamic* Paint = Piece.Paint.Get();
	UStaticMeshComponent* Mesh = Piece.Mesh.Get();
	if (bInk && PWEnergyArt::Ink() && Mesh)
	{
		Paint = UMaterialInstanceDynamic::Create(PWEnergyArt::Ink(), this);
		Paint->SetVectorParameterValue(TEXT("Tint"), InkColor);
		Mesh->SetMaterial(0, Paint);
		Mesh->SetTranslucentSortPriority(-1); // behind the light it outlines
		Kept.Add(Paint);
		Piece.Paint = Paint;
	}
	else if (Paint)
	{
		// Flat shapes have no round side to shade by: all of it is body, and the picture coordinate fades its edge.
		Paint->SetScalarParameterValue(TEXT("Rim"), 0.f);
		Paint->SetScalarParameterValue(TEXT("Detail"), 0.4f);
		Paint->SetScalarParameterValue(TEXT("AcrossCount"), 9.f);
		Paint->SetScalarParameterValue(TEXT("AlongCount"), 1.5f);
	}
	return Piece;
}

void APWEnergyFX::AddBands(float Length, float Width, float Delay, float Life, float Stretch)
{
	if (!PWEnergyArt::Ink()) { return; }
	const FLinearColor White(0.9f, 0.97f, 1.f);
	struct FBand { float Wide; FLinearColor Color; float Strong; };
	const FBand Bands[] = {
		{ 1.f, FLinearColor(Tint.R * 0.25f, Tint.G * 0.55f, Tint.B), 0.3f }, // (the paint is four times as strong as its colour: these keep each band its own tone)
		{ 0.62f, FMath::Lerp(Tint, White, 0.5f), 0.32f },
		{ 0.5f, White, 0.5f }, // (bright enough to bloom a little: the core is the light itself)
	};
	int32 Order = 1;
	for (const FBand& Band : Bands)
	{
		FPiece& Tube = AddShape(TEXT("Tube"), Delay, Life);
		const float W = Width * Band.Wide / 100.f;
		Tube.SizeA = FVector(Length / 100.f, W, W);
		Tube.SizeB = FVector(Length / 100.f, W * 0.12f, W * 0.12f);
		Tube.Grow = 2.6f; // holds its width, then pinches shut
		Tube.Power = 6.f;
		Tube.Rise = 0.01f;
		Tube.Bright = Band.Strong;
		Tube.Stretch = Stretch;
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PWEnergyArt::Ink(), this);
		Paint->SetVectorParameterValue(TEXT("Tint"), Band.Color);
		if (UStaticMeshComponent* Mesh = Tube.Mesh.Get())
		{
			Mesh->SetMaterial(0, Paint);
			Mesh->SetTranslucentSortPriority(Order++); // the core over the edge over the sheath
		}
		Kept.Add(Paint);
		Tube.Paint = Paint;
	}
}

void APWEnergyFX::AddArcs(int32 Count, float LengthFrom, float LengthTo, const FVector& Way, float SpreadDegrees, float Delay, float Life, const FVector& Place)
{
	static const TCHAR* const Forks[] = { TEXT("Arc1"), TEXT("Arc2"), TEXT("Arc3"), TEXT("Arc4") };
	const FVector Middle = Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	for (int32 i = 0; i < Count; ++i)
	{
		FPiece& Arc = AddShape(Forks[FMath::RandHelper(UE_ARRAY_COUNT(Forks))], Delay, Life);
		const FVector Dir = SpreadDegrees >= 180.f ? FMath::VRand() : FMath::VRandCone(Middle, FMath::DegreesToRadians(FMath::Max(1.f, SpreadDegrees)));
		const float Length = FMath::FRandRange(LengthFrom, LengthTo) / 100.f;
		const float Thick = FMath::Clamp(Length * 1.6f, 1.8f, 4.f);
		Arc.PlaceA = Arc.PlaceB = Place;
		Arc.Turned = FQuat::FindBetweenNormals(FVector::ForwardVector, Dir);
		Arc.SizeA = FVector(Length * 0.7f, Thick, Thick);
		Arc.SizeB = FVector(Length, Thick * 0.6f, Thick * 0.6f);
		Arc.Flicker = FMath::FRandRange(18.f, 30.f);
		Arc.Bright = 2.6f;
		Arc.Power = 4.f;
		Arc.Rise = 0.02f;
		SetPaint(Arc, TEXT("Hot"), 2.5f);
		SetPaint(Arc, TEXT("Detail"), 0.2f);
		SetPaint(Arc, TEXT("Cover"), 0.9f);
	}
}

void APWEnergyFX::AddPow(const FVector& Place, float Size, float Seconds)
{
	if (GetInk(this) < 0.5f)
	{
		// As light: a hard white flare that is gone at once, and the air left glowing where it was.
		FPiece& Flare = AddFlat(TEXT("Star1"), Place, Size * 0.2f, Size * 0.7f, 0.f, Seconds * 0.45f);
		Flare.Bright = 2.2f;
		Flare.Power = 2.f;
		Flare.Grow = 0.2f;
		SetPaint(Flare, TEXT("Hot"), 3.f);
		AddFlash(Place, Size * 0.5f, Size * 1.1f, 0.f, Seconds, 1.2f);
		AddFlash(Place, Size * 0.6f, Size * 0.35f, Seconds * 0.5f, 0.5f, 0.3f);
		Duration = FMath::Max(Duration, Seconds * 0.5f + 0.55f);
		return;
	}
	FPiece& Black = AddFlat(TEXT("Star2"), Place, Size * 0.55f, Size * 1.25f, 0.f, Seconds * 0.6f, true);
	Black.Power = 8.f;
	Black.Grow = 0.25f;
	FPiece& Star = AddFlat(TEXT("Star1"), Place, Size * 0.35f, Size, 0.f, Seconds * 0.8f);
	Star.Bright = 1.7f;
	Star.Power = 3.f;
	Star.Grow = 0.25f;
	SetPaint(Star, TEXT("Hot"), 2.f);
	FPiece& Dots = AddFlat(FMath::RandBool() ? TEXT("Crackle1") : TEXT("Crackle2"), Place, Size * 0.5f, Size * 1.5f, Seconds * 0.1f, Seconds * 1.6f);
	Dots.Bright = 1.15f;
	Dots.Power = 3.f;
	Dots.Grow = 0.3f;
	SetPaint(Dots, TEXT("Hot"), 1.5f);
}

void APWEnergyFX::HoldLast(int32 Count, float Rise)
{
	for (int32 i = FMath::Max(0, Pieces.Num() - Count); i < Pieces.Num(); ++i)
	{
		Pieces[i].Power = 60.f;
		Pieces[i].Rise = Rise;
		Pieces[i].SizeB = Pieces[i].SizeA;
	}
}

void APWEnergyFX::AddRubble(int32 Count, float SpeedFrom, float SpeedTo, float Size)
{
	FVector Ground, Up;
	if (!PWFeel::FindGround(this, GetActorLocation(), Ground, Up, 450.f) || !PWEnergyArt::Shape(TEXT("Chunk1")))
	{
		return;
	}
	FloorZ = Ground.Z;
	if (!Rubble->GetStaticMesh())
	{
		Rubble->SetStaticMesh(PWEnergyArt::Shape(TEXT("Chunk1")));
		if (UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PWEnergyArt::Stone(), this))
		{
			Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.035f, 0.035f, 0.04f));
			Rubble->SetMaterial(0, Paint);
			Kept.Add(Paint);
		}
	}
	for (int32 i = 0; i < Count; ++i)
	{
		FRock& Rock = Rocks.AddDefaulted_GetRef();
		const FVector Way = FMath::VRandCone(FVector::UpVector, FMath::DegreesToRadians(62.f));
		Rock.Place = FVector(Ground.X, Ground.Y, Ground.Z + 8.f) + FVector(Way.X, Way.Y, 0.f) * FMath::FRandRange(10.f, 60.f);
		Rock.Speed = Way * FMath::FRandRange(SpeedFrom, SpeedTo);
		Rock.Axis = FMath::VRand();
		Rock.Size = Size * FMath::FRandRange(0.5f, 1.5f);
		Rock.Life = FMath::FRandRange(0.9f, 1.6f);
		Rubble->AddInstance(FTransform(FQuat::Identity, Rock.Place, FVector(0.001f)), true);
	}
	Duration = FMath::Max(Duration, 1.7f);
}

void APWEnergyFX::SetPaint(FPiece& Piece, const TCHAR* Name, float Value)
{
	if (UMaterialInstanceDynamic* Paint = Piece.Paint.Get()) { Paint->SetScalarParameterValue(Name, Value); }
}

void APWEnergyFX::AddSplinters(int32 Count, float SpreadDegrees, float SpeedFrom, float SpeedTo, float LifeFrom, float LifeTo, float Size)
{
	if (!Splinters->GetStaticMesh())
	{
		Splinters->SetStaticMesh(PWEnergyArt::Shape(TEXT("Shard")));
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(PWEnergyArt::Glow(), this);
		Paint->SetVectorParameterValue(TEXT("Tint"), Tint);
		Paint->SetScalarParameterValue(TEXT("Hot"), 1.6f);
		Paint->SetScalarParameterValue(TEXT("Strength"), 14.f);
		Splinters->SetMaterial(0, Paint);
		Kept.Add(Paint);
	}
	for (int32 i = 0; i < Count; ++i)
	{
		FSplinter& S = Flying.AddDefaulted_GetRef();
		const FVector Way = SpreadDegrees >= 180.f ? FMath::VRand() : FMath::VRandCone(GetActorForwardVector(), FMath::DegreesToRadians(SpreadDegrees));
		S.Speed = Way * FMath::FRandRange(SpeedFrom, SpeedTo);
		S.Place = GetActorLocation();
		S.Life = FMath::FRandRange(LifeFrom, LifeTo);
		S.Size = Size * FMath::FRandRange(0.6f, 1.3f);
		Splinters->AddInstance(FTransform(FQuat::Identity, S.Place, FVector(0.001f)), true);
	}
}

void APWEnergyFX::SetLamp(float Brightness, float Radius, const FVector& Place)
{
	LampBrightness = Brightness;
	Lamp->SetAttenuationRadius(Radius);
	Lamp->SetRelativeLocation(Place);
	Lamp->SetIntensity(Brightness);
}

float APWEnergyFX::TrailReach() const
{
	return FMath::Clamp(static_cast<float>(FVector::Dist(StretchFrom, GetActorLocation())), 1.f, PWEnergyArt::MaxTrail);
}

void APWEnergyFX::AddLaserCore(int32 Style, float Length, float Seconds)
{
	if (Seconds <= 0.f || Length < 1.f) { return; }
	UNiagaraComponent* Part = PWEnergyArt::Accent(this, TEXT("Core"), Style);
	if (!Part) { return; }
	LaserCore = Part;
	CoreSeconds = Seconds;
	bDualCore = Style == 3;
	bWorldEnd = PWEnergyArt::CVarLaser.GetValueOnGameThread() == 2;
	if (!bFollowing)
	{
		// Local +X points at the existing hit. Never perform another trace.
		const FVector End = FVector(Length, 0, 0);
		Part->SetVariableVec3(TEXT("User.LaserEnd"), bWorldEnd
			? GetActorTransform().TransformPosition(End) : End);
	}
	UpdateLaser(1.f);
	Part->Activate(true);
}

void APWEnergyFX::AddLaserBurst(int32 Style, bool bHit, float Scale)
{
	UNiagaraComponent* Part = PWEnergyArt::Accent(this, bHit ? TEXT("Hit") : TEXT("Flash"), Style);
	if (!Part) { return; }
	LaserBurst = Part;
	bImpactBurst = bHit;
	// Pulse the continuous demo emitters once. Existing sparks carry the tail.
	BurstSeconds = bHit ? 0.075f : 0.055f;
	Scale = FMath::Clamp(Scale, 0.35f, 1.6f);
	if (PWEnergyArt::Exposes(Part->GetAsset(), TEXT("User.Scale"), FNiagaraTypeDefinition::GetFloatDef()))
	{
		Part->SetVariableFloat(TEXT("User.Scale"), Scale);
	}
	else if (PWEnergyArt::Exposes(Part->GetAsset(), TEXT("User.Scale"), FNiagaraTypeDefinition::GetVec3Def()))
	{
		Part->SetVariableVec3(TEXT("User.Scale"), FVector(Scale));
	}
	Part->SetVariableLinearColor(TEXT("User.Color"), PWEnergyArt::Light(Tint, bHit ? 0.85f : 0.65f));
	const FLinearColor Hot = FMath::Lerp(Tint, FLinearColor::White, 0.32f);
	if (Style == 1)
	{
		Part->SetVariableLinearColor(TEXT("User.ColorSmoke"), PWEnergyArt::Light(Tint, 0.12f));
	}
	else if (Style == 2)
	{
		Part->SetVariableLinearColor(TEXT("User.ColorRing"), PWEnergyArt::Light(Hot, 0.65f));
	}
	else
	{
		Part->SetVariableLinearColor(TEXT("User.ColorLight_01"), Hot);
		Part->SetVariableLinearColor(TEXT("User.ColorLight_02"), PWEnergyArt::Light(Tint, 0.55f));
	}
	if (bHit) { PWEnergyArt::SetHitGate(Part, true); }
	Part->Activate(true);
}

void APWEnergyFX::UpdateLaser(float Cut)
{
	if (UNiagaraComponent* Burst = LaserBurst.Get())
	{
		if (Age >= BurstSeconds)
		{
			if (bImpactBurst) { PWEnergyArt::SetHitGate(Burst, false); }
			Burst->Deactivate();
			LaserBurst.Reset();
		}
	}
	UNiagaraComponent* Core = LaserCore.Get();
	if (!Core) { return; }
	const float Fade = Cut * (1.f - FMath::SmoothStep(0.65f, 1.f, Age / CoreSeconds));
	if (Fade <= 0.f)
	{
		Core->DeactivateImmediate();
		LaserCore.Reset();
		return;
	}
	if (bFollowing)
	{
		// The actor rides on the bolt. Move the ribbon origin back exactly as far as its bands.
		const float Reach = TrailReach();
		Core->SetRelativeLocation(FVector(-Reach, 0, 0));
		Core->SetVariableVec3(TEXT("User.LaserEnd"), bWorldEnd
			? GetActorLocation() : FVector(Reach, 0, 0));
	}
	// The ribbons sit on top of the white band. Keep them nearly white, or they grey the solid core the beam is known by.
	const FLinearColor Pale = FMath::Lerp(Tint, FLinearColor::White, 0.78f);
	Core->SetVariableLinearColor(bDualCore ? TEXT("User.Color_01") : TEXT("User.Color"), PWEnergyArt::Light(Pale, Fade * 1.1f));
	if (bDualCore) { Core->SetVariableLinearColor(TEXT("User.Color_02"), PWEnergyArt::Light(FMath::Lerp(Tint, FLinearColor::White, 0.45f), Fade * 0.9f)); }
}

void APWEnergyFX::EndSoon(float Seconds)
{
	if (CutAt < 0.f)
	{
		CutAt = Age;
		CutFor = FMath::Max(0.02f, Seconds);
	}
}

void APWEnergyFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (const APWCharacterBase* Holder = Hands.Get())
	{
		SetActorLocation(Holder->GetMuzzleLocation());
	}
	else if (const AActor* Leader = Follow.Get())
	{
		SetActorLocationAndRotation(Leader->GetActorLocation(), Leader->GetVelocity().IsNearlyZero() ? GetActorRotation() : Leader->GetVelocity().Rotation());
	}
	else if (bFollowing)
	{
		EndSoon(0.14f); // (the beam stands for a moment after the bolt has landed)
	}
	if (Age >= Duration || (CutAt >= 0.f && Age - CutAt >= CutFor))
	{
		Destroy();
		return;
	}
	PlacePieces(DeltaSeconds);
}

void APWEnergyFX::PlacePieces(float DeltaSeconds)
{
	const float Cut = CutAt < 0.f ? 1.f : FMath::Clamp(1.f - (Age - CutAt) / CutFor, 0.f, 1.f);
	if (LaserCore.IsValid() || LaserBurst.IsValid()) { UpdateLaser(Cut); }
	const APlayerCameraManager* Viewer = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Viewer ? Viewer->GetCameraLocation() : GetActorLocation() - GetActorForwardVector() * 100.f;
	const FTransform Here = GetActorTransform();

	for (FPiece& Piece : Pieces)
	{
		UStaticMeshComponent* Mesh = Piece.Mesh.Get();
		UMaterialInstanceDynamic* Paint = Piece.Paint.Get();
		if (!Mesh || !Paint) { continue; }
		const float T = (Age - Piece.Delay) / FMath::Max(0.01f, Piece.Life);
		const bool bShown = T >= 0.f && T < 1.f;
		if (Mesh->IsVisible() != bShown) { Mesh->SetVisibility(bShown); }
		if (!bShown) { continue; }
		if (Piece.Flicker > 0.f && Age >= Piece.NextFlick)
		{
			Piece.NextFlick = Age + FMath::FRandRange(0.6f, 1.4f) / Piece.Flicker;
			Piece.Roll = FMath::FRandRange(0.f, 6.28f);
			Piece.Blink = FMath::FRand() < 0.2f ? 0.f : FMath::FRandRange(0.7f, 1.f);
		}
		const float G = FMath::Pow(T, Piece.Grow);
		FVector Place = Here.TransformPosition(FMath::Lerp(Piece.PlaceA, Piece.PlaceB, G));
		FVector Size = FMath::Lerp(Piece.SizeA, Piece.SizeB, G).ComponentMax(FVector(0.001f));
		if (Piece.Stretch > 0.f)
		{
			// From the bolt back towards the hand that fired it.
			const float Reach = FMath::Clamp(static_cast<float>(FVector::Dist(StretchFrom, Here.GetLocation())), 1.f, Piece.Stretch);
			Size.X = Reach / 100.f;
			Place = Here.TransformPosition(FVector(-Reach, 0.f, 0.f));
		}
		const float ToEye = FVector::Dist(Eye, Place);
		// Never a screen full of white: flashes stay smaller than the view, and a ball the camera is inside of goes thin.
		float Near = 1.f;
		if (Piece.bFaceViewer) { Size = Size.ComponentMin(FVector(FMath::Max(0.1f, ToEye * (Piece.bFlatShape ? 0.0055f : 0.009f)))); }
		else if (Piece.bBall) { Near = FMath::Lerp(0.05f, 1.f, FMath::SmoothStep(1.f, 1.7f, ToEye / FMath::Max(1.f, static_cast<float>(Size.Y) * 50.f))); }
		else if (Piece.bShell) { Near = FMath::Lerp(0.05f, 1.f, FMath::SmoothStep(250.f, 600.f, FMath::Abs(ToEye - static_cast<float>(Size.Y) * 50.f))); }
		FQuat Turn;
		if (Piece.bFaceViewer)
		{
			Turn = Piece.bFlatShape
				? FRotationMatrix::MakeFromX((Eye - Place).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector)).ToQuat() * FQuat(FVector::ForwardVector, Piece.Roll)
				: FRotationMatrix::MakeFromZ((Eye - Place).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector)).ToQuat(); // (the engine's card faces up)
		}
		else
		{
			Turn = Here.GetRotation() * Piece.Turned * FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Piece.Spin * Age) + Piece.Roll);
		}
		Mesh->SetWorldTransform(FTransform(Turn, Place, Size));
		const float Light = FMath::Clamp(T / FMath::Max(0.001f, Piece.Rise), 0.f, 1.f) * (1.f - FMath::Pow(T, Piece.Power));
		Paint->SetScalarParameterValue(TEXT("Fade"), Light * Piece.Bright * Cut * Near * Piece.Blink);
		// (Inked shapes are one flat tone however dim they are, so thinning them needs a word of its own.)
		if (Piece.bBall || Piece.bShell) { Paint->SetScalarParameterValue(TEXT("Thin"), Near); }
		Paint->SetScalarParameterValue(TEXT("Dissolve"), FMath::Lerp(Piece.DissolveA, Piece.DissolveB, T));
	}

	for (int32 i = 0; i < Flying.Num(); ++i)
	{
		FSplinter& S = Flying[i];
		const float T = (Age - S.Delay) / S.Life;
		FTransform At(FQuat::Identity, S.Place, FVector(0.001f));
		if (T >= 0.f && T < 1.f)
		{
			if (bGathering)
			{
				// From out there to the middle, faster and faster.
				const FVector Out = S.Speed * (1.f - T * T);
				At = FTransform((-S.Speed).ToOrientationQuat(), Here.GetLocation() + Out, FVector(S.Size * (0.4f + 0.9f * T), S.Size * 0.5f, S.Size * 0.5f) * Cut);
			}
			else
			{
				S.Speed *= FMath::Exp(-2.2f * DeltaSeconds);
				S.Speed.Z -= Gravity * DeltaSeconds;
				S.Place += S.Speed * DeltaSeconds;
				// (A splinter flying past the camera would fill the view: those go thin.)
				const float Left = (1.f - T) * Cut * FMath::SmoothStep(200.f, 650.f, static_cast<float>(FVector::Dist(Eye, S.Place)));
				At = FTransform(S.Speed.ToOrientationQuat(), S.Place, FVector(S.Size * (0.35f + S.Speed.Size() / 1500.f), S.Size * Left, S.Size * Left).ComponentMax(FVector(0.001f)));
			}
		}
		Splinters->UpdateInstanceTransform(i, At, true, i == Flying.Num() - 1, true);
	}

	for (int32 i = 0; i < Rocks.Num(); ++i)
	{
		FRock& Rock = Rocks[i];
		Rock.Speed.Z -= 1400.f * DeltaSeconds;
		Rock.Place += Rock.Speed * DeltaSeconds;
		Rock.Angle += DeltaSeconds * (Rock.bBounced ? 3.f : 9.f);
		if (Rock.Place.Z < FloorZ + 4.f && Rock.Speed.Z < 0.f)
		{
			Rock.Place.Z = FloorZ + 4.f;
			Rock.Speed = Rock.bBounced ? FVector::ZeroVector : FVector(Rock.Speed.X * 0.45f, Rock.Speed.Y * 0.45f, -Rock.Speed.Z * 0.3f);
			Rock.bBounced = true;
		}
		const float Left = FMath::Clamp((Rock.Life - Age) / 0.3f, 0.f, 1.f); // they sink away at the end
		Rubble->UpdateInstanceTransform(i, FTransform(FQuat(Rock.Axis, Rock.Angle), Rock.Place, FVector(FMath::Max(0.001f, Rock.Size * Left))), true, i == Rocks.Num() - 1, true);
	}

	// The lamp flares and dies with the effect; a bolt's or a charge's stays on until it is cut short.
	const float Part = FMath::Clamp(Age / FMath::Max(0.01f, Duration), 0.f, 1.f);
	const float Flame = bGathering ? Part : bFollowing ? 1.f : FMath::Square(1.f - Part);
	Lamp->SetIntensity(LampBrightness * Flame * Cut);
}

// ---------------------------------------------------------------------------
// The effects
// ---------------------------------------------------------------------------

APWEnergyFX* APWEnergyFX::Flash(const UObject* WorldContext, const FVector& Where, const FVector& Direction, float Size, const FLinearColor& Color)
{
	APWEnergyFX* FX = Make(WorldContext, Where, Direction, Color, 0.3f);
	if (!FX) { return nullptr; }
	FX->AddFlash(FVector(15.f, 0.f, 0.f), 60.f * Size, 190.f * Size, 0.f, 0.16f);
	FPiece& Ring = FX->AddShape(TEXT("Ring"), 0.f, 0.2f);
	Ring.PlaceB = FVector(70.f * Size, 0.f, 0.f);
	Ring.SizeA = FVector(0.2f * Size);
	Ring.SizeB = FVector(0.85f * Size);
	FX->AddPow(FVector(14.f, 0.f, 0.f), 210.f * Size, 0.16f);
	// The recoil of the shot. (A shake of 0.3 moves the view a few centimetres, 0.7 a hand's width.)
	PWFeel::Shake(WorldContext, Where, Size >= 1.5f ? 0.5f : 0.26f, 900.f);
	PWFeel::Kick(WorldContext, Where, Size >= 1.5f ? 0.8f : 0.35f, 900.f);
	FX->AddArcs(3, 60.f * Size, 140.f * Size, FVector::ForwardVector, 75.f, 0.f, 0.22f);
	FX->AddSplinters(6, 28.f, 500.f, 1300.f, 0.1f, 0.22f, 0.3f * Size);
	FX->SetLamp(5000.f * Size, 420.f * Size);
	FX->AddLaserBurst(Size >= 1.5f ? 3 : 1, false, 0.65f * Size);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Bolt(AActor* Projectile, float Size, const FLinearColor& Color)
{
	if (!Projectile) { return nullptr; }
	APWEnergyFX* FX = Make(Projectile, Projectile->GetActorLocation(), Projectile->GetActorForwardVector(), Color, 6.f);
	if (!FX) { return nullptr; }
	FX->Follow = Projectile;
	FX->bFollowing = true;
	// A thick beam of force in solid bands, reaching back to the hand, and a flare at its head.
	FX->StretchFrom = Projectile->GetActorLocation();
	FX->AddBands(100.f, 46.f * Size, 0.f, 6.f, PWEnergyArt::MaxTrail);
	for (int32 i = FX->Pieces.Num() - 3; i >= 0 && i < FX->Pieces.Num(); ++i) { FX->Pieces[i].Power = 60.f; FX->Pieces[i].SizeB = FX->Pieces[i].SizeA; }
	FPiece& Head = FX->AddFlash(FVector(-6.f, 0.f, 0.f) * Size, 155.f * Size, 155.f * Size, 0.f, 6.f, 0.9f);
	Head.Power = 60.f;
	Head.Rise = 0.005f;
	FX->SetPaint(Head, TEXT("RayAmount"), 0.4f);
	// Lightning crawling round it all the way.
	FX->AddArcs(4, 70.f * Size, 150.f * Size, -FVector::ForwardVector, 55.f, 0.f, 6.f);
	FX->HoldLast(4, 0.005f);
	FX->SetLamp(4500.f * Size, 450.f * Size);
	// Cannon gets twin filaments, Starburst gets a pulsing ribbon, Bolt a single streak.
	FX->AddLaserCore(Size >= 1.5f ? 3 : (Size >= 1.2f ? 2 : 1), 1.f, FX->Duration);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Impact(const UObject* WorldContext, const FVector& Where, const FVector& Away, float Size, const FLinearColor& Color)
{
	APWEnergyFX* FX = Make(WorldContext, Where, Away, Color, 0.55f);
	if (!FX) { return nullptr; }
	FX->AddFlash(FVector::ZeroVector, 90.f * Size, 300.f * Size, 0.f, 0.2f, 1.2f);
	FPiece& Burst = FX->AddShape(TEXT("Burst"), 0.f, 0.2f);
	Burst.SizeA = FVector(0.5f * Size);
	Burst.SizeB = FVector(2.1f * Size);
	Burst.Turned = FQuat(FMath::VRand(), FMath::FRandRange(0.f, 6.f));
	FX->SetPaint(Burst, TEXT("Hot"), 1.8f);
	FPiece& Ring = FX->AddShape(TEXT("Ring"), 0.02f, 0.3f);
	Ring.PlaceA = Ring.PlaceB = FVector(8.f, 0.f, 0.f);
	Ring.SizeA = FVector(1.f, 0.4f, 0.4f) * Size;
	Ring.SizeB = FVector(1.f, 1.9f, 1.9f) * Size;
	Ring.Turned = FRotator(FMath::FRandRange(-28.f, 28.f), FMath::FRandRange(-28.f, 28.f), 0.f).Quaternion();
	Ring.Bright = 0.8f;
	Ring.DissolveA = 0.1f;
	Ring.DissolveB = 0.75f;
	FX->AddPow(FVector(10.f, 0.f, 0.f), 340.f * Size, 0.24f);
	FX->AddArcs(FMath::RoundToInt(5.f * FMath::Clamp(Size, 0.7f, 2.f)), 90.f * Size, 240.f * Size, FVector::ForwardVector, 110.f, 0.f, 0.36f);
	// Weight: every hit is felt in the camera, and a heavy one breaks the street under it.
	PWFeel::Shake(WorldContext, Where, FMath::Clamp(0.34f * Size, 0.3f, 0.85f), 2600.f);
	if (Size >= 1.5f) { PWFeel::Stop(WorldContext, 0.03f * Size); }
	if (Size >= 0.95f && Size < 1.5f)
	{
		// An ordinary bolt still knocks something loose where it lands.
		FVector Ground, Up;
		if (PWFeel::FindGround(WorldContext, Where, Ground, Up, 200.f))
		{
			FX->AddRubble(3, 250.f, 550.f, 0.6f);
			PWFeel::Dust(WorldContext, Ground, Up, 60.f * Size, 3, 0.6f);
		}
	}
	if (Size >= 1.5f)
	{
		FX->AddRubble(9, 350.f, 800.f, 0.9f);
		FVector Ground, Up;
		if (PWFeel::FindGround(WorldContext, Where, Ground, Up, 260.f))
		{
			PWFeel::Crack(WorldContext, Ground, 110.f * Size);
			PWFeel::Dust(WorldContext, Ground, Up, 90.f * Size, 6, 0.8f);
		}
	}
	FX->AddSplinters(FMath::RoundToInt(12.f * FMath::Clamp(Size, 0.7f, 2.f)), 75.f, 350.f, 1200.f, 0.18f, 0.5f, 0.34f * FMath::Sqrt(Size));
	FX->SetLamp(9000.f * Size, 600.f * Size);
	FX->AddLaserBurst(Size >= 1.5f ? 3 : 1, true, 0.7f * Size);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Beam(const UObject* WorldContext, const FVector& Start, const FVector& End, float Width, float Seconds, const FLinearColor& Color)
{
	const float Length = FVector::Dist(Start, End);
	APWEnergyFX* FX = Length > 1.f ? Make(WorldContext, Start, End - Start, Color, Seconds + 0.1f) : nullptr;
	if (!FX) { return nullptr; }
	const float W = Width / 100.f, L = Length / 100.f;
	struct FLayer { const TCHAR* Shape; float Wide, Bright, Hot, Life, Spin, Along, Flow; };
	const FLayer Layers[] = {
		{ TEXT("Ragged"), 1.25f, 1.f, 0.6f, 1.f, 160.f, L * 0.35f, 9.f },
		{ TEXT("Tube"), 0.36f, 2.2f, 3.f, 0.8f, -200.f, L * 0.2f, 12.f },
	};
	FX->AddBands(Length, Width, 0.f, Seconds);
	const bool bInked = GetInk(FX) >= 0.5f;
	for (const FLayer& Layer : Layers)
	{
		if (bInked || Layer.Shape != Layers[0].Shape) { continue; } // (as light, the torn outer layer stays as a glow round the bands)
		FPiece& Tube = FX->AddShape(Layer.Shape, 0.f, Seconds * Layer.Life);
		Tube.SizeA = FVector(L, W * Layer.Wide, W * Layer.Wide);
		Tube.SizeB = FVector(L, W * Layer.Wide * 0.15f, W * Layer.Wide * 0.15f);
		Tube.Grow = 2.2f; // holds its width, then pinches out
		Tube.Spin = Layer.Spin;
		Tube.Bright = Layer.Bright * 0.6f;
		Tube.Power = 3.f;
		FX->SetPaint(Tube, TEXT("Hot"), Layer.Hot);
		FX->SetPaint(Tube, TEXT("AlongCount"), FMath::Max(2.f, Layer.Along));
		FX->SetPaint(Tube, TEXT("Flow"), Layer.Flow);
	}
	// Ribbons winding round it: one stretch of them every four metres or so, widening as the beam dies.
	const int32 Turns = FMath::Clamp(FMath::RoundToInt(Length / 420.f), 1, 16);
	for (int32 i = 0; i < Turns; ++i)
	{
		FPiece& Coil = FX->AddShape(TEXT("Helix"), 0.02f, Seconds * 0.6f);
		Coil.PlaceA = Coil.PlaceB = FVector(Length * i / Turns, 0.f, 0.f);
		Coil.SizeA = FVector(L / Turns, W * 1.15f, W * 1.15f);
		Coil.SizeB = FVector(L / Turns, W * 2.6f, W * 2.6f);
		Coil.Spin = 420.f;
		Coil.Bright = 0.9f;
		Coil.DissolveB = 0.75f;
		FX->SetPaint(Coil, TEXT("AcrossCount"), 2.f);
		// Lightning running along the beam.
		FX->AddArcs(2, Length / Turns * 0.8f, Length / Turns * 1.1f, FVector::ForwardVector, 5.f, 0.f, Seconds, FVector(Length * i / Turns, 0.f, 0.f));
	}
	FX->AddPow(FVector(16.f, 0.f, 0.f), 5.f * Width, Seconds * 0.5f);
	FX->AddFlash(FVector(10.f, 0.f, 0.f), 4.f * Width, 7.f * Width, 0.f, Seconds * 0.7f, 1.2f);
	FX->SetLamp(9000.f, 900.f, FVector(FMath::Min(Length * 0.5f, 400.f), 0.f, 0.f));
	FX->AddLaserCore(3, Length, Seconds);
	FX->AddLaserBurst(3, false, Width / 75.f);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Cone(const UObject* WorldContext, const FVector& Origin, const FVector& Direction, float Range, float HalfAngleDegrees, const FLinearColor& Color)
{
	APWEnergyFX* FX = Make(WorldContext, Origin, Direction, Color, 0.6f);
	if (!FX) { return nullptr; }
	const float L = Range / 100.f;
	const float Mouth = 2.f * L * FMath::Tan(FMath::DegreesToRadians(HalfAngleDegrees));
	for (int32 i = 0; i < 2; ++i)
	{
		const float Part = i ? 0.55f : 1.f;
		FPiece& Shell = FX->AddShape(TEXT("Cone"), i * 0.03f, 0.36f);
		Shell.SizeA = FVector(L * 0.25f, Mouth * 0.2f * Part, Mouth * 0.14f * Part);
		Shell.SizeB = FVector(L, Mouth * Part, Mouth * 0.62f * Part); // (flattened: it sweeps the street, not the sky)
		Shell.Bright = i ? 0.8f : 0.5f;
		Shell.DissolveA = 0.05f;
		Shell.DissolveB = 0.7f;
		FX->SetPaint(Shell, TEXT("Rim"), 0.55f);
		FX->SetPaint(Shell, TEXT("Flow"), 10.f);
		FX->SetPaint(Shell, TEXT("AlongCount"), 2.f);
		FX->SetPaint(Shell, TEXT("AcrossCount"), 14.f);
		FX->SetPaint(Shell, TEXT("SoftEnds"), 1.f);
		FX->SetPaint(Shell, TEXT("StartSoft"), 0.05f);
		FX->SetPaint(Shell, TEXT("EndSoft"), 0.5f);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		FPiece& Wave = FX->AddShape(TEXT("Ring"), i * 0.06f, 0.32f);
		Wave.PlaceB = FVector(Range * 0.9f, 0.f, 0.f);
		Wave.SizeA = FVector(2.f, 0.3f, 0.2f);
		Wave.SizeB = FVector(6.f, Mouth * 0.9f, Mouth * 0.56f);
		Wave.Grow = 0.75f;
		Wave.DissolveB = 0.6f;
	}
	FX->AddFlash(FVector(20.f, 0.f, 0.f), 120.f, 420.f, 0.f, 0.22f, 1.2f);
	FX->Gravity = 100.f;
	FX->AddPow(FVector(20.f, 0.f, 0.f), 300.f, 0.2f);
	FX->AddArcs(8, Range * 0.5f, Range * 0.95f, FVector::ForwardVector, HalfAngleDegrees, 0.f, 0.42f);
	FPiece& Dots = FX->AddFlat(TEXT("Crackle1"), FVector(Range * 0.55f, 0.f, 0.f), Range * 0.4f, Range * 1.1f, 0.06f, 0.4f);
	Dots.Bright = GetInk(FX) < 0.5f ? 0.3f : 2.f; // (comic dots; as light they are no more than a few sparks)
	Dots.Power = 3.f;
	FX->AddSplinters(34, HalfAngleDegrees, Range * 1.6f, Range * 3.2f, 0.2f, 0.5f, 0.36f);
	FX->SetLamp(12000.f, Range * 0.9f, FVector(Range * 0.3f, 0.f, 0.f));
	FX->AddLaserBurst(2, false, 1.2f);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Charge(APWCharacterBase* Holder, float Seconds, float Size, bool bWholeBody, const FLinearColor& Color)
{
	if (!Holder) { return nullptr; }
	APWEnergyFX* FX = Make(Holder, bWholeBody ? Holder->GetActorLocation() : Holder->GetMuzzleLocation(), Holder->GetActorForwardVector(), Color, Seconds);
	if (!FX) { return nullptr; }
	if (bWholeBody) { FX->Follow = Holder; } else { FX->Hands = Holder; }
	FX->bFollowing = true;
	FX->bGathering = true;
	FPiece& Ball = FX->AddShape(TEXT("Orb"), 0.f, Seconds);
	Ball.SizeA = FVector(0.1f * Size);
	Ball.SizeB = FVector(0.6f * Size);
	Ball.Grow = 1.2f;
	Ball.Power = 40.f;
	Ball.Rise = 0.3f;
	Ball.Spin = 500.f;
	FX->SetPaint(Ball, TEXT("Rim"), bWholeBody ? 1.f : 0.f);
	FX->SetPaint(Ball, TEXT("Hot"), bWholeBody ? 0.4f : 2.f);
	FPiece& Shine = FX->AddFlash(FVector::ZeroVector, 40.f * Size, (bWholeBody ? 150.f : 260.f) * Size, 0.f, Seconds, bWholeBody ? 0.5f : 1.f);
	Shine.Grow = 1.6f;
	Shine.Power = 40.f;
	Shine.Rise = 0.4f;
	FPiece& Hoop = FX->AddShape(TEXT("Ring"), 0.f, Seconds);
	Hoop.SizeA = FVector(2.6f * Size);
	Hoop.SizeB = FVector(0.5f * Size);
	Hoop.Turned = bWholeBody ? FQuat(FVector::RightVector, UE_HALF_PI) : FQuat::Identity;
	Hoop.Grow = 1.f;
	Hoop.Rise = 0.5f;
	Hoop.Power = 12.f;
	Hoop.Spin = 260.f;
	Hoop.DissolveA = 0.45f;
	Hoop.DissolveB = 0.f;
	const int32 NumArcs = bWholeBody ? 7 : 4;
	FX->AddArcs(NumArcs, (bWholeBody ? 90.f : 45.f) * Size, (bWholeBody ? 170.f : 100.f) * Size, FVector::ForwardVector, 180.f, 0.f, Seconds);
	FX->HoldLast(NumArcs, 0.35f);
	FPiece& Dots = FX->AddFlat(TEXT("Crackle2"), FVector::ZeroVector, 50.f * Size, 170.f * Size, 0.f, Seconds);
	Dots.Bright = GetInk(FX) < 0.5f ? 0.3f : 1.8f;
	Dots.Power = 40.f;
	Dots.Rise = 0.5f;
	Dots.Flicker = 12.f;
	FX->AddSplinters(bWholeBody ? 46 : 26, 180.f, (bWholeBody ? 60.f : 110.f) * Size, (bWholeBody ? 120.f : 230.f) * Size, 0.22f, 0.45f, 0.22f);
	for (FSplinter& S : FX->Flying) { S.Delay = FMath::FRandRange(0.f, FMath::Max(0.05f, Seconds - S.Life)); }
	FX->SetLamp(9000.f * Size, 500.f * Size);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Explosion(const UObject* WorldContext, const FVector& Where, float Radius, const FLinearColor& Color)
{
	APWEnergyFX* FX = Make(WorldContext, Where, FVector::UpVector, Color, 0.8f);
	if (!FX) { return nullptr; }
	const float R = Radius / 50.f; // the ball is 50 in radius
	FX->AddFlash(FVector::ZeroVector, Radius * 0.6f, Radius * 2.6f, 0.f, 0.26f, 1.4f);
	for (int32 i = 0; i < 2; ++i)
	{
		FPiece& Ball = FX->AddShape(TEXT("Orb"), i * 0.04f, i ? 0.42f : 0.3f);
		Ball.SizeA = FVector(R * 0.15f);
		Ball.SizeB = FVector(R * (i ? 0.92f : 0.6f));
		Ball.Bright = i ? 0.8f : 1.2f;
		Ball.DissolveA = i ? 0.1f : -0.1f;
		Ball.DissolveB = 0.8f;
		Ball.Spin = i ? 60.f : -90.f;
		Ball.Grow = 0.3f;
		FX->SetPaint(Ball, TEXT("Rim"), i ? 1.f : 0.1f);
		FX->SetPaint(Ball, TEXT("Hot"), i ? 0.5f : 1.6f);
		FX->SetPaint(Ball, TEXT("AcrossCount"), 10.f);
	}
	FPiece& Burst = FX->AddShape(TEXT("Burst"), 0.f, 0.26f);
	Burst.SizeA = FVector(R * 0.2f);
	Burst.SizeB = FVector(R * 1.05f);
	Burst.Grow = 0.3f;
	FX->SetPaint(Burst, TEXT("Hot"), 1.8f);
	FVector Ground, Up;
	if (PWFeel::FindGround(WorldContext, Where, Ground, Up, 350.f))
	{
		FPiece& Wave = FX->AddShape(TEXT("Ring"), 0.02f, 0.45f);
		Wave.PlaceA = Wave.PlaceB = FVector(Ground.Z - Where.Z + 12.f, 0.f, 0.f);
		Wave.SizeA = FVector(3.f, R * 0.2f, R * 0.2f);
		Wave.SizeB = FVector(3.f, R * 1.25f, R * 1.25f);
		Wave.DissolveB = 0.7f;
		Wave.Grow = 0.45f;
	}
	if (PWFeel::FindGround(WorldContext, Where, Ground, Up, 350.f))
	{
		// The street thrown up in a ring.
		FPiece& Splash = FX->AddShape(TEXT("Crown"), 0.f, 0.5f);
		Splash.PlaceA = Splash.PlaceB = FVector(Ground.Z - Where.Z + 4.f, 0.f, 0.f);
		Splash.SizeA = FVector(R * 0.15f, R * 0.3f, R * 0.3f);
		Splash.SizeB = FVector(FMath::Min(R * 0.5f, 3.5f), R * 0.95f, R * 0.95f);
		Splash.Grow = 0.3f;
		Splash.Bright = 1.1f;
		Splash.bBall = true; // (thin when the camera stands inside it)
		Splash.Power = 2.f;
		FX->SetPaint(Splash, TEXT("Hot"), 1.5f);
		FX->SetPaint(Splash, TEXT("AcrossCount"), 22.f);
		FX->SetPaint(Splash, TEXT("Flow"), 5.f);
	}
	FX->AddPow(FVector::ZeroVector, FMath::Min(Radius * 2.2f, 1100.f), 0.28f);
	PWFeel::Stop(WorldContext, 0.07f);
	PWFeel::Kick(WorldContext, Where, 0.7f, Radius * 4.f);
	FX->AddArcs(9, FMath::Min(Radius * 0.6f, 240.f), FMath::Min(Radius * 1.3f, 480.f), FVector::ForwardVector, 88.f, 0.f, 0.5f);
	FX->AddRubble(12, 400.f, 950.f, 1.f);
	FX->AddSplinters(38, 180.f, Radius * 1.2f, Radius * 4.f, 0.3f, 0.75f, 0.42f);
	FX->SetLamp(25000.f, Radius * 3.f);
	// Nova already comes through here. Give it one electric impact, never a second explosion.
	FX->AddLaserBurst(Radius >= 700.f ? 3 : 2, true, Radius / 420.f);
	FX->PlacePieces(0.f);
	return FX;
}

APWEnergyFX* APWEnergyFX::Nova(const UObject* WorldContext, const FVector& Where, float Radius, const FLinearColor& Color)
{
	APWEnergyFX* FX = Explosion(WorldContext, Where, Radius, Color);
	if (!FX) { return nullptr; }
	FX->Duration = FMath::Max(FX->Duration, 1.3f);
	PWFeel::Stop(WorldContext, 0.13f);
	PWFeel::Kick(WorldContext, Where, 1.f, Radius * 4.f);
	const float R = Radius / 50.f;
	// A pillar of light, and more waves running out along the street.
	for (int32 i = 0; i < 2; ++i)
	{
		FPiece& Pillar = FX->AddShape(TEXT("Tube"), 0.f, i ? 0.55f : 0.8f);
		Pillar.PlaceA = Pillar.PlaceB = FVector(-100.f, 0.f, 0.f);
		Pillar.SizeA = FVector(2.f, i ? 1.2f : 3.2f, i ? 1.2f : 3.2f);
		Pillar.SizeB = FVector(26.f, i ? 0.3f : 1.2f, i ? 0.3f : 1.2f);
		Pillar.Grow = 0.3f;
		Pillar.Bright = i ? 2.f : 0.8f;
		FX->SetPaint(Pillar, TEXT("Hot"), i ? 3.f : 0.5f);
		FX->SetPaint(Pillar, TEXT("SoftEnds"), 1.f);
		FX->SetPaint(Pillar, TEXT("StartSoft"), 0.02f);
		FX->SetPaint(Pillar, TEXT("EndSoft"), 0.8f);
		FX->SetPaint(Pillar, TEXT("Flow"), 6.f);
	}
	FVector Ground, Up;
	const float Floor = PWFeel::FindGround(WorldContext, Where, Ground, Up, 350.f) ? Ground.Z - Where.Z + 14.f : 0.f;
	for (int32 i = 0; i < 3; ++i)
	{
		FPiece& Wave = FX->AddShape(TEXT("Ring"), 0.1f + i * 0.12f, 0.6f);
		Wave.PlaceA = Wave.PlaceB = FVector(Floor + i * 6.f, 0.f, 0.f);
		Wave.SizeA = FVector(3.f, R * 0.1f, R * 0.1f);
		Wave.SizeB = FVector(3.f, R * (1.5f - i * 0.2f), R * (1.5f - i * 0.2f));
		Wave.DissolveB = 0.75f;
	}
	FX->AddArcs(10, 260.f, 520.f, FVector::ForwardVector, 88.f, 0.08f, 0.95f);
	FX->AddRubble(18, 500.f, 1200.f, 1.3f);
	FX->AddSplinters(60, 180.f, Radius * 1.f, Radius * 4.5f, 0.5f, 1.2f, 0.5f);
	FX->SetLamp(32000.f, Radius * 4.f);
	FX->PlacePieces(0.f);
	return FX;
}

// ---------------------------------------------------------------------------
// By name
// ---------------------------------------------------------------------------

bool APWEnergyFX::Handles(FName Key)
{
	static const TSet<FName> Keys = { TEXT("ArcCast"), TEXT("ArcBolt"), TEXT("ArcHit"), TEXT("ArcHitWorld"), TEXT("ArcHeavyCast"), TEXT("ArcHeavyHit"), TEXT("ArcBlast") };
	return Keys.Contains(Key);
}

void APWEnergyFX::Play(const UObject* WorldContext, FName Key, const FVector& Where, const FRotator& Rotation, float Scale, USceneComponent* AttachTo)
{
	const FVector Way = Rotation.Vector();
	const FLinearColor Color = GetColor();
	if (Key == TEXT("ArcBolt")) { Bolt(AttachTo ? AttachTo->GetOwner() : nullptr, Scale, Color); }
	else if (Key == TEXT("ArcCast")) { Flash(WorldContext, Where, Way, Scale, Color); }
	else if (Key == TEXT("ArcHeavyCast")) { Flash(WorldContext, Where, Way, 1.8f * Scale, Color); }
	else if (Key == TEXT("ArcHeavyHit")) { Impact(WorldContext, Where, Way, 1.9f * Scale, Color); }
	else if (Key == TEXT("ArcHitWorld")) { Impact(WorldContext, Where, Way, 0.7f * Scale, Color); }
	else if (Key == TEXT("ArcBlast")) { Explosion(WorldContext, Where, 450.f * Scale, Color); }
	else { Impact(WorldContext, Where, Way, 1.3f * Scale, Color); }
}

void APWEnergyFX::Preload()
{
	GetMissing();
	if (!IsRunningDedicatedServer() && PWEnergyArt::CVarLaser.GetValueOnGameThread() > 0)
	{
		for (const auto& Entry : UPWAssetSettings::Get()->ArcLaserSystems)
		{
			PWEnergyArt::LaserAsset(Entry.Key);
		}
	}
}

int32 APWEnergyFX::GetNumPlayed() { return PWEnergyArt::NumPlayed; }

TArray<FString> APWEnergyFX::GetMissing()
{
	TArray<FString> Out;
	for (const TCHAR* Name : PWEnergyArt::Shapes) { if (!PWEnergyArt::Shape(Name)) { Out.Add(Name); } }
	if (!PWEnergyArt::Card()) { Out.Add(TEXT("Card")); }
	if (!PWEnergyArt::Glow()) { Out.Add(TEXT("M_PW_Energy")); }
	if (!PWEnergyArt::Flare()) { Out.Add(TEXT("M_PW_Flare")); }
	if (!PWEnergyArt::Ink()) { Out.Add(TEXT("M_PW_Ink")); }
	return Out;
}
