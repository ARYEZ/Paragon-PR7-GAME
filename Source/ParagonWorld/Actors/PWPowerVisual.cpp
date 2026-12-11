#include "Actors/PWPowerVisual.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

APWPowerVisual::APWPowerVisual()
{
	PrimaryActorTick.bCanEverTick = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->CastShadow = false;
	RootComponent = Mesh;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Mesh);
	Light->SetAbsolute(false, false, true); // the mesh is stretched; keep the light unscaled
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Unitless);
	Light->SetIntensity(0.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;
}

APWPowerVisual* APWPowerVisual::SpawnBeam(const UObject* WorldContext, const FVector& Start, const FVector& End, float Width, const FLinearColor& Color, float InDuration)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	const FVector Dir = End - Start;
	const float Length = Dir.Size();
	if (Length < 1.f)
	{
		return nullptr;
	}

	// BasicShapes cylinder is 100 units tall along Z with its pivot at the center.
	const FTransform Transform(FRotationMatrix::MakeFromZ(Dir / Length).Rotator(), (Start + End) * 0.5f);
	APWPowerVisual* Visual = World->SpawnActor<APWPowerVisual>(APWPowerVisual::StaticClass(), Transform);
	if (Visual)
	{
		Visual->Mesh->SetStaticMesh(Visual->CylinderMesh);
		Visual->BaseScale = FVector(Width / 100.f, Width / 100.f, Length / 100.f);
		Visual->Mesh->SetWorldScale3D(Visual->BaseScale);
		Visual->Duration = InDuration;
		Visual->InitGlow(Color, 0.55f, FMath::Clamp(Length * 0.5f, 300.f, 1200.f));
	}
	return Visual;
}

APWPowerVisual* APWPowerVisual::SpawnPulse(const UObject* WorldContext, const FVector& Center, float Radius, const FLinearColor& Color, float InDuration)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	APWPowerVisual* Visual = World->SpawnActor<APWPowerVisual>(APWPowerVisual::StaticClass(), FTransform(Center));
	if (Visual)
	{
		Visual->Mesh->SetStaticMesh(Visual->SphereMesh);
		Visual->bIsPulse = true;
		Visual->BaseScale = FVector(Radius * 2.f / 100.f);
		if (Radius > 150.f)
		{
			// Big area pulses are a flat shockwave disc so they never swallow the camera.
			Visual->BaseScale.Z = 0.5f;
			Visual->AddActorWorldOffset(FVector(0.f, 0.f, -50.f));
		}
		Visual->Mesh->SetWorldScale3D(Visual->BaseScale * 0.2f);
		Visual->Duration = InDuration;
		Visual->InitGlow(Color, 0.3f, FMath::Clamp(Radius * 1.5f, 200.f, 1500.f));
	}
	return Visual;
}

UMaterialInstanceDynamic* APWPowerVisual::ApplyGlow(UStaticMeshComponent* Component, const FLinearColor& Color, float Opacity)
{
	// Engine-provided unlit translucent material with a single "Color" parameter (alpha = opacity),
	// so the project needs no material assets of its own.
	static TWeakObjectPtr<UMaterialInterface> GlowMaterial;
	if (!GlowMaterial.IsValid())
	{
		GlowMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"));
	}
	if (!Component)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = GlowMaterial.IsValid()
		? Component->CreateDynamicMaterialInstance(0, GlowMaterial.Get())
		: Component->CreateDynamicMaterialInstance(0);
	if (MID)
	{
		// Brighten so bloom picks it up.
		FLinearColor Bright = Color * 3.f;
		Bright.A = Opacity;
		MID->SetVectorParameterValue(TEXT("Color"), Bright);
	}
	return MID;
}

void APWPowerVisual::InitGlow(const FLinearColor& Color, float Opacity, float LightRadius)
{
	GlowColor = Color;
	BaseOpacity = Opacity;
	GlowMID = ApplyGlow(Mesh, Color, Opacity);
	BaseLightIntensity = 5000.f;
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(LightRadius);
	Light->SetIntensity(BaseLightIntensity);
}

void APWPowerVisual::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	const float Alpha = FMath::Clamp(Age / FMath::Max(Duration, 0.01f), 0.f, 1.f);

	if (bIsPulse)
	{
		Mesh->SetWorldScale3D(BaseScale * FMath::Lerp(0.2f, 1.f, Alpha));
	}
	else
	{
		const float Thin = 1.f - Alpha;
		Mesh->SetWorldScale3D(FVector(BaseScale.X * Thin, BaseScale.Y * Thin, BaseScale.Z));
	}

	// Fade out.
	const float Fade = 1.f - Alpha * Alpha;
	if (GlowMID)
	{
		FLinearColor Bright = GlowColor * 3.f;
		Bright.A = BaseOpacity * Fade;
		GlowMID->SetVectorParameterValue(TEXT("Color"), Bright);
	}
	Light->SetIntensity(BaseLightIntensity * Fade);

	if (Age >= Duration)
	{
		Destroy();
	}
}
