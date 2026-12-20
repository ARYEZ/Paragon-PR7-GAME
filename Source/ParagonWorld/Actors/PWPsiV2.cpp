#include "Actors/PWPsychicFX.h"
#include "Characters/PWCharacterBase.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/PWAssetSettings.h"
#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraParameterStore.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "NiagaraUserRedirectionParameterStore.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"

namespace PWPsiV2
{
	static TAutoConsoleVariable<int32> Packs(TEXT("pw.PsiPacks"), 1, TEXT("0 disables optional pack layers on new casts."));

	template <typename T>
	static T* Optional(const TMap<FName, TSoftObjectPtr<T>>& Slots, FName Key)
	{
		const TSoftObjectPtr<T>* Ref = Slots.Find(Key);
		if (!Ref || Ref->IsNull()) { return nullptr; }
		if (T* Ready = Ref->Get()) { return Ready; }
		const FString Path = Ref->ToSoftObjectPath().ToString();
		static TSet<FString> Missing;
		if (Missing.Contains(Path)) { return nullptr; }
		T* Asset = LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Asset) { Missing.Add(Path); }
		return Asset;
	}

	static bool Has(UNiagaraSystem* System, FName Key, const FNiagaraTypeDefinition& Type)
	{
		return System && System->GetExposedParameters().IndexOf(FNiagaraVariable(Type, Key)) != INDEX_NONE;
	}

	static void Gate(UNiagaraComponent* Part, bool bOpen)
	{
		for (const FName Key : { FName(TEXT("User.IsSpawn")), FName(TEXT("User.SpawnHitIsSpawn")) })
		{
			if (Has(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetBoolDef())) { Part->SetVariableBool(Key, bOpen); }
			else if (Has(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetIntDef())) { Part->SetVariableInt(Key, bOpen ? 1 : 0); }
			else if (Has(Part->GetAsset(), Key, FNiagaraTypeDefinition::GetFloatDef())) { Part->SetVariableFloat(Key, bOpen ? 1.f : 0.f); }
		}
	}

	static void Decorative(UPrimitiveComponent* Part, USceneComponent* Parent)
	{
		Part->SetupAttachment(Parent);
		Part->SetAutoActivate(false);
		Part->SetCanEverAffectNavigation(false);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetGenerateOverlapEvents(false);
		Part->SetCastShadow(false);
		Part->SetReceivesDecals(false);
	}

	static FVector Polar(float A)
	{
		return FVector(FMath::Cos(A), FMath::Sin(A), 0.);
	}
}

FVector APWPsychicFX::BoltAxis() const
{
	const AActor* Source = Anchor.Get();
	return Source ? Source->GetVelocity().GetSafeNormal(UE_SMALL_NUMBER, Source->GetActorForwardVector()) : FVector::ForwardVector;
}

FVector APWPsychicFX::Rift() const
{
	return Here + FVector::UpVector * (425.f + 34.f * FMath::Sin(PI * Age / Life));
}

FVector APWPsychicFX::BoltTail() const
{
	const FVector Tail = Here - BoltAxis() * FMath::Min(136.f, 20.f + Age * 2100.f);
	if (!bTrackingHands || Age >= 0.15f) { return Tail; }
	return FMath::Lerp(Palm, Tail, FMath::SmoothStep(0.06f, 0.15f, Age));
}

void APWPsychicFX::StartAccents()
{
	using namespace PWPsiV2;
	if (Kind == EPWPsi::Barrier)
	{
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* Glass = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Engine/EngineDebugMaterials/M_SimpleUnlitTranslucent.M_SimpleUnlitTranslucent"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Sphere && Glass)
		{
			Membrane = NewObject<UStaticMeshComponent>(this);
			Decorative(Membrane, GetRootComponent());
			Membrane->SetStaticMesh(Sphere);
			GlassTint = UMaterialInstanceDynamic::Create(Glass, this);
			Membrane->SetMaterial(0, GlassTint);
			Membrane->RegisterComponent();
		}
	}
	if (Kind == EPWPsi::Burst && Angle <= 0.f)
	{
		UStaticMesh* Rock = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PW/Energy/SM_Chunk1.SM_Chunk1"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		UMaterialInterface* Stone = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		if (Rock && Stone)
		{
			Fragments = NewObject<UInstancedStaticMeshComponent>(this);
			Decorative(Fragments, GetRootComponent());
			Fragments->SetStaticMesh(Rock);
			if (UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Stone, this))
			{
				Paint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.052f, 0.028f, 0.084f));
				Fragments->SetMaterial(0, Paint);
			}
			Fragments->RegisterComponent();
		}
	}
	if (Packs.GetValueOnGameThread() <= 0) { return; }

	FName BeamKey, PulseKey, ImpactKey;
	switch (Kind)
	{
	case EPWPsi::Bolt: BeamKey = TEXT("Core1"); break;
	case EPWPsi::Lance: BeamKey = TEXT("Core3"); PulseKey = TEXT("Flash3"); bDual = true; break;
	case EPWPsi::Drain: BeamKey = TEXT("Core2"); break;
	case EPWPsi::Storm: BeamKey = TEXT("Core3"); bDual = true; ImpactKey = TEXT("Shock"); break;
	case EPWPsi::Hit:
		bHitPulse = Life > 0.2f;
		PulseKey = !bHitPulse ? TEXT("Flash1") : Radius > 100.f ? TEXT("Hit3") : TEXT("Hit1");
		break;
	case EPWPsi::Burst:
		bHitPulse = true;
		PulseKey = TEXT("Hit2");
		if (Angle <= 0.f) { ImpactKey = TEXT("Rock"); }
		break;
	case EPWPsi::Flare: ImpactKey = TEXT("Wave"); break;
	case EPWPsi::Scream: PulseKey = TEXT("Flash2"); break;
	case EPWPsi::Mend: PulseKey = TEXT("Heal"); bSpell = true; break;
	case EPWPsi::Familiar: PulseKey = TEXT("Portal"); bSpell = true; break;
	case EPWPsi::Barrier: PulseKey = TEXT("Shield"); bSpell = true; break;
	default: return;
	}

	const UPWAssetSettings* Settings = UPWAssetSettings::Get();
	auto Make = [&](FName Slot, bool bRibbon) -> UNiagaraComponent*
	{
		if (Slot.IsNone()) { return nullptr; }
		UNiagaraSystem* System = Optional(Settings->PsiSystems, Slot);
		if (!System) { return nullptr; }
		const auto& ColorType = FNiagaraTypeDefinition::GetColorDef();
		if (bRibbon && !Has(System, TEXT("User.LaserEnd"), FNiagaraTypeDefinition::GetVec3Def())) { return nullptr; }
		if (bRibbon && bDual)
		{
			if (!Has(System, TEXT("User.Color_01"), ColorType) || !Has(System, TEXT("User.Color_02"), ColorType)) { return nullptr; }
		}
		else if (!bSpell && !Has(System, TEXT("User.Color"), ColorType)) { return nullptr; }

		UNiagaraComponent* Part = NewObject<UNiagaraComponent>(this, NAME_None, RF_Transient);
		Decorative(Part, GetRootComponent());
		Part->SetAutoDestroy(false);
		Part->SetTranslucentSortPriority(4);
		Part->SetAsset(System, true);
		Part->ComponentTags.Add(Slot);
		Part->RegisterComponent();
		return Part->IsRegistered() ? Part : nullptr;
	};
	Beam = Make(BeamKey, true);
	Pulse = Make(PulseKey, false);
	if (Pulse)
	{
		UNiagaraSystem* System = Pulse->GetAsset();
		if (Has(System, TEXT("User.Color"), FNiagaraTypeDefinition::GetColorDef()))
		{
			Pulse->SetVariableLinearColor(TEXT("User.Color"), Palette());
		}
		if (!bSpell)
		{
			const float Size = Kind == EPWPsi::Lance ? 1.1f : 0.65f;
			if (Has(System, TEXT("User.Scale"), FNiagaraTypeDefinition::GetFloatDef())) { Pulse->SetVariableFloat(TEXT("User.Scale"), Size); }
			else if (Has(System, TEXT("User.Scale"), FNiagaraTypeDefinition::GetVec3Def())) { Pulse->SetVariableVec3(TEXT("User.Scale"), FVector(Size)); }
			if (bHitPulse) { Gate(Pulse, true); }
			if (Kind == EPWPsi::Lance || Kind == EPWPsi::Scream) { Pulse->SetWorldRotation((EndPoint - Here).Rotation()); }
		}
		if (bTrackingHands && (Kind == EPWPsi::Lance || Kind == EPWPsi::Hit || Kind == EPWPsi::Scream))
		{
			Pulse->SetWorldLocation((Palm + OtherPalm) * 0.5);
		}
		Pulse->Activate(true);
	}
	else if (Kind == EPWPsi::Mend) { ImpactKey = TEXT("Mend"); }

	if (!ImpactKey.IsNone())
	{
		if (UParticleSystem* System = Optional(Settings->PsiImpacts, ImpactKey))
		{
			Impact = NewObject<UParticleSystemComponent>(this);
			Decorative(Impact, GetRootComponent());
			Impact->SetTemplate(System);
			Impact->SetRelativeScale3D(FVector(Kind == EPWPsi::Burst ? 0.8 : 0.52));
			Impact->RegisterComponent();
			Impact->ActivateSystem(true);
		}
	}
}

void APWPsychicFX::UpdateAccents(float Fade)
{
	if (IsValid(Pulse.Get()) && bTrackingHands && (Kind == EPWPsi::Lance || Kind == EPWPsi::Hit || Kind == EPWPsi::Scream))
	{
		Pulse->SetWorldLocation((Palm + OtherPalm) * 0.5);
	}
	if (IsValid(Pulse.Get()) && Age >= (bSpell ? 0.62f : 0.075f))
	{
		if (bHitPulse) { PWPsiV2::Gate(Pulse, false); }
		if (bSpell) { Pulse->DestroyComponent(); }
		else { Pulse->Deactivate(); }
		Pulse = nullptr;
	}
	if (!IsValid(Beam.Get())) { return; }
	// The pack takes an absolute world-space end. Both endpoints come from the existing cast.
	FVector From = Here, To = EndPoint;
	if (Kind == EPWPsi::Bolt)
	{
		From = BoltTail();
		To = Here;
	}
	else if (Kind == EPWPsi::Storm)
	{
		From = Rift();
		To = Here;
	}
	if (FVector::DistSquared(From, To) < 1.) { return; }
	Beam->SetWorldLocationAndRotation(From, (To - From).Rotation());
	Beam->SetVariableVec3(TEXT("User.LaserEnd"), To);
	const float Gain = Fade * (Kind == EPWPsi::Storm ? 0.12f + 0.88f * FMath::Square(1.f - FMath::Frac(3.f * Age / Life)) : 1.f);
	FLinearColor Pale = FMath::Lerp(Palette(), FLinearColor::White, 0.76f) * Gain;
	Pale.A = 1.f;
	Beam->SetVariableLinearColor(bDual ? TEXT("User.Color_01") : TEXT("User.Color"), Pale);
	if (bDual)
	{
		FLinearColor Band = Palette() * Gain;
		Band.A = 1.f;
		Beam->SetVariableLinearColor(TEXT("User.Color_02"), Band);
	}
	if (Age == 0.f) { Beam->Activate(true); }
}

void APWPsychicFX::DrawV2(float U, float Fast, float Fade, float H)
{
	using PWPsiV2::Polar;
	const FVector X = FVector::ForwardVector, Y = FVector::RightVector, Z = FVector::UpVector;
	const FVector Foot = Here - Z * (H - 5.f), Head = Here + Z * (H * 0.84f);
	const float T = Age, Swell = FMath::Sin(PI * U);
	const int32 Step = bFine ? 1 : 2;
	// A brief pulse on the visible wrists peaks on the selected sample of the playing montage.
	if (bTrackingHands && HandBeat > 0.01f && Kind != EPWPsi::Hit)
	{
		for (int32 Index = 0; Index < (bOneHand ? 1 : 2); ++Index)
		{
			const FVector P = Index == 0 ? Palm : OtherPalm;
			const float Spin = T * (Index == 0 ? 19.f : -19.f);
			Arc(P, Polar(Spin), Z, 4.f + 11.f * HandBeat, 2.8f * HandBeat, true, Spin, 5.2f);
			Arc(P, X, Y, 7.f + 12.f * HandBeat, 1.9f * HandBeat, false, -Spin, 4.6f);
		}
	}
	// A solid spine, broken edge and a late fork. Sample a fixed curve so the crack never jitters.
	auto Fork = [&](FVector A, FVector B, FVector Side, float Seed, float Width)
	{
		const FVector D = B - A;
		const FVector Elbow = A + 0.54 * D + Side * (0.77f * FMath::Cos(Seed));
		const FVector Bend = A + 0.29 * D + Side * FMath::Sin(Seed);
		const FVector Tip = A + 0.79 * D - Side * 0.55;
		Line(A, Bend, Width);
		Line(Bend, Elbow, 0.76f * Width, true);
		Line(Elbow, Tip, 0.53f * Width);
		Line(Tip, B, 0.27f * Width, true);
		if (bFine) { Line(Elbow, Elbow + 0.23 * D + Side * 1.4, Width * 0.33f); }
	};
	auto Shard = [&](FVector P, FVector Tip, FVector Edge, float Width)
	{
		Line(P - Tip, P + Edge, Width);
		Line(P + Edge, P + Tip, Width, true);
		Line(P + Tip, P - Tip, Width * 0.64f);
	};
	switch (Kind)
	{
	case EPWPsi::Bolt:
	case EPWPsi::Lance:
	case EPWPsi::Drain:
	{
		const bool bBolt = Kind == EPWPsi::Bolt, bReturn = Kind == EPWPsi::Drain;
		const FVector Tail = bBolt ? BoltTail() : Here;
		const FVector Tip = bBolt ? Here : EndPoint;
		const FVector Path = Tip - Tail;
		const FVector Axis = Path.GetSafeNormal(UE_SMALL_NUMBER, X);
		FVector A, B;
		Axis.FindBestAxisVectors(A, B);
		const float Width = bBolt ? 9.f * Radius : bReturn ? 2.f : (12.f + 19.f * FMath::Square(1.f - U)) * Fade;
		Line(Tail, Tip, Width);
		Line(bBolt ? Tip - Axis * 31.f : Tail, Tip + Axis * (bBolt ? 9.f : 0.f), Width * 0.43f, true);
		const int32 Strands = bFine && !bBolt ? 3 : 2;
		const int32 Segments = (bBolt ? 18 : 36) / Step;
		for (int32 j = 0; j < Strands; ++j)
		{
			FVector Prev = Tail;
			for (int32 i = 1; i <= Segments; ++i)
			{
				const float V = float(i) / Segments;
				const float Phase = 2.f * PI * j / Strands + V * (bBolt ? 10.f : 19.f) - T * (bReturn ? 9.f : 27.f);
				const float Spread = bBolt ? 14.f * Radius : bReturn ? 66.f * (1.f - U * 0.72f) : 23.f + 16.f * Swell;
				const FVector P = Tail + Path * V + (A * FMath::Cos(Phase) + B * FMath::Sin(Phase)) * (Spread * FMath::Sin(PI * V));
				const bool bPacket = bReturn && FMath::Abs(V - FMath::Frac(U * 2.f + j * 0.33f)) < 0.07f;
				Line(Prev, P, bPacket ? 9.f : bBolt ? V * 5.f : 2.5f + 2.f * Fade, bPacket);
				Prev = P;
			}
		}
		if (bBolt)
		{
			Arc(Tip - Axis * 10.f, A, B, 13.f * Radius, 3.f, true, T * 32.f, 4.7f);
		}
		else if (bReturn)
		{
			Arc(Tip, A, B, 11.f + 37.f * (1.f - Fast), 3.f, true, -T * 11.f, 5.4f);
		}
		else
		{
			for (int32 i = 0; i < 3; ++i)
			{
				const float V = FMath::Clamp(1.5f * Fast - i * 0.23f, 0.f, 1.f);
				const FVector C = Tail + Path * V;
				Arc(C, A, B, 29.f + V * 43.f, 5.f * Fade, i == 1, T * 16.f + i * 2.f, 4.9f);
				Fork(C, C + (A * FMath::Cos(i * 2.1f) + B * FMath::Sin(i * 2.1f)) * (90.f * Swell), Axis * 23.f, i, 4.f);
			}
		}
		break;
	}
	case EPWPsi::Hit:
	case EPWPsi::Glance:
	case EPWPsi::Break:
	{
		const bool bHit = Kind == EPWPsi::Hit;
		Spray(Here, Radius, Fast, bHit ? 18 : 7, Radius * 0.88f);
		for (int32 i = 0; i < (bHit ? 9 : 4); i += Step)
		{
			const FVector D = Polar(i * 2.4f) + Z * FMath::Cos(i * 5.f);
			const FVector P = Here + D * (Radius * (0.08f + Fast * 0.72f));
			if (bHit) { Fork(Here, P, Polar(i * 2.4f + 1.57f) * Radius * 0.16f, i, 4.f * Fade); }
			Shard(P - Z * (U * U * 22.f), D * 8.f, Z * 4.f, 1.8f * Fade);
		}
		if (bHit) { Arc(Here, Polar(0.83f), Z, Radius * (0.15f + Fast), 4.f * Fade, true, T * 8.f, 5.f); }
		break;
	}
	case EPWPsi::Burst:
	{
		const float R = Radius * (0.04f + 0.96f * Fast);
		const float Bounce = 4.f * U * (1.f - U);
		Arc(Here, X, Y, R, 11.f * Fade);
		Arc(Here + Z * 8.f, X, Y, R * 0.93f, 3.f, true);
		for (int32 i = 0; i < 4; i += Step)
		{
			Arc(Here, Polar(i * PI * 0.25f), Z, R, 4.f * Fade, false, 0.f, Angle > 0.f ? 2.f * PI : PI);
		}
		for (int32 i = 0; i < 14; i += Step)
		{
			const FVector D = Polar(i * 2.4f), Side = FVector::CrossProduct(Z, D);
			const FVector P = Here + D * R * (0.61f + 0.31f * FMath::Sin(i * 4.f));
			Fork(Here + D * (R * 0.09f), P, Side * (R * 0.1f), i, 6.f * Fade);
			const FVector Lifted = P + Z * (Bounce * (48.f + 11.f * (i % 5)));
			Shard(Lifted, (Z * FMath::Cos(T * 18.f + i) + D) * 11.f, Side * 9.f, 3.f * Fade);
			if (Fragments)
			{
				const FTransform Pose(FQuat(Side, i + T * 9.f), Lifted - OriginPoint, FVector((0.38f + 0.18f * (i % 4)) * Fade));
				if (Fragments->GetInstanceCount() <= i) { Fragments->AddInstance(Pose); }
				else { Fragments->UpdateInstanceTransform(i, Pose, false, i == 13, true); }
			}
		}
		break;
	}
	case EPWPsi::Lift:
	case EPWPsi::Mend:
	{
		const bool bHeal = Kind == EPWPsi::Mend;
		for (int32 j = 0; j < 6; j += Step)
		{
			FVector Prev = Foot;
			for (int32 i = 0; i <= 12; ++i)
			{
				const float V = i / 12.f;
				const float Spin = j * PI / 3.f + T * (bHeal ? -5.f : 4.f) + V * (bHeal ? -4.f : 2.f);
				const float R = bHeal ? 12.f + 122.f * (1.f - V) * (1.f - Fast) : 39.f + 20.f * V;
				const FVector P = Foot + Polar(Spin) * R + Z * (H * (bHeal ? V + Fast * 0.6f : 2.f * V - 0.45f));
				if (i > 0) { Line(Prev, P, 1.3f + 4.f * V, FMath::Abs(V - FMath::Frac(T * 2.8f + j * 0.4f)) < 0.09f); }
				Prev = P;
			}
			if (!bHeal) { Shard(Prev, Z * 16.f, Polar(j) * 9.f, 3.f); }
		}
		if (bHeal) { Spray(Here, 127.f, 1.f - Fast, 24, H); }
		else { Arc(Foot, X, Y, 58.f, 4.f, true, T * 7.f, 5.7f); }
		break;
	}
	case EPWPsi::Scream:
	{
		const FVector F = FVector(EndPoint.X - Here.X, EndPoint.Y - Here.Y, 0.).GetSafeNormal(UE_SMALL_NUMBER, X);
		const FVector R = FVector::CrossProduct(Z, F);
		Arc(Here + Z * 45.f, R, Z, 14.f + 46.f * Fast, 4.f * Fade);
		for (int32 j = 0; j < 4; ++j)
		{
			const float V = FMath::Clamp(1.48f * U - 0.15f * j, 0.f, 1.f);
			if (V <= 0.f) { continue; }
			const FVector C = Here + Z * (42.f * (1.f - V));
			Arc(C, F, R, Radius * V, 11.f - 2.f * j, j == 1, -Angle, 2.f * Angle);
			for (int32 i = -4; i <= 4; i += Step)
			{
				const float Phi = i * Angle * 0.25f;
				const FVector D = F * FMath::Cos(Phi) + R * FMath::Sin(Phi);
				const FVector P = C + D * (Radius * V);
				Line(P, P - D * (V * 95.f) + Z * (FMath::Cos(i * 3.f + j) * 35.f), 3.f, i % 2 == 0);
			}
		}
		break;
	}
	case EPWPsi::Storm:
	{
		const FVector Sky = Rift();
		const float Beat = FMath::Frac(3.f * U);
		const float R = Radius * (0.22f + Swell * 0.47f);
		for (int32 i = 0; i < 6; i += Step)
		{
			const float Phase = i * PI / 3.f + T * 4.f;
			const FVector Rim = Sky + Polar(Phase) * R;
			Arc(Sky, X, Y * 0.67, R * (1.f - 0.08f * i), 7.f, i == 2, Phase, 2.8f);
			const FVector Strike = Here + Polar(i * 2.4f) * (Radius * (0.22f + 0.12f * i));
			Fork(Rim, Strike, Polar(i) * 90.f, i + FMath::FloorToFloat(3.f * U), 10.f * (1.f - Beat));
			Arc(Strike, X, Y, 8.f + Beat * 73.f, 3.f, true, Phase, 4.7f);
		}
		Arc(Here, X, Y, Radius * (0.07f + 0.93f * Fast), 5.f * Fade);
		break;
	}
	case EPWPsi::Barrier:
	{
		const float Response = FMath::Clamp(1.f - RippleAge * 3.f, 0.f, 1.f);
		const float R = H * (1.15f + 0.055f * Response + 0.03f * FMath::Sin(T * 3.f));
		if (Membrane && GlassTint)
		{
			Membrane->SetRelativeScale3D(FVector(R / 50.f));
			GlassTint->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.64f, 1.f, Fade * (0.065f + Response * 0.13f)));
		}
		for (int32 i = 0; i < 6; i += Step)
		{
			const float A = T * 0.46f + i * PI / 3.f;
			const FVector D = Polar(A);
			Arc(Here, D, Z, R, 1.4f, false, -1.25f, 2.5f);
			for (int32 Sign : { -1, 1 })
			{
				const FVector Node = Here + Polar(A + PI / 6.f) * (0.88f * R) + Z * (Sign * R * 0.47f);
				Line(Here + D * R, Node, 1.4f, i == 1);
				Line(Node, Here + Polar(A + PI / 3.f) * R, 1.3f);
			}
		}
		if (Response > 0.f)
		{
			FVector A, B;
			RippleNormal.FindBestAxisVectors(A, B);
			const float Phi = (1.f - Response) * 1.46f;
			Arc(Here + RippleNormal * (R * FMath::Cos(Phi)), A, B, R * FMath::Sin(Phi), 7.f * Response, true);
		}
		break;
	}
	case EPWPsi::Lock:
	case EPWPsi::Nightmare:
	{
		const bool bFear = Kind == EPWPsi::Nightmare;
		const float R = 43.f + 45.f * FMath::Max(0.f, 1.f - T * 5.f);
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = i * 2.0944f + T * (i == 1 ? -2.f : 2.f);
			const FVector D = Polar(A), S = Polar(A + PI * 0.5f);
			if (bFear)
			{
				Fork(Head + D * 14.f, Head + D * R + Z * (41.f + 19.f * FMath::Sin(T * 7.f + i)), S * 13.f, i, 3.f);
				Arc(Head, D, Z, 34.f, 2.f, i == 0, 0.1f, 2.8f);
			}
			else
			{
				const FVector P = Here + Z * ((i - 1) * H * 0.46f);
				Arc(P, D, S + Z * 0.37, R, 3.2f, false, 0.23f, 5.82f);
				Shard(P + D * R, S * 15.f, Z * 11.f, 2.4f);
				Line(P + D * R, Here + D * 38.f + Z * (0.72f * H), 1.7f, true);
			}
		}
		break;
	}
	case EPWPsi::Dread:
	case EPWPsi::Flare:
	case EPWPsi::Aura:
	{
		const bool bFire = Kind != EPWPsi::Dread;
		const bool bLoop = Kind == EPWPsi::Aura;
		const float Wave = bLoop ? 44.f : Radius * (0.055f + Fast * 0.945f);
		const FVector Base = bLoop ? Foot : Here;
		for (int32 i = 0; i < (bLoop ? 10 : 16); i += Step)
		{
			const float V = bLoop ? FMath::Frac(T * 1.27f + i * 0.382f) : U;
			const float Phase = i * 2.4f + (bLoop ? T * 2.f : 0.f);
			const FVector D = Polar(Phase);
			const FVector P = Base + D * Wave + Z * (bLoop ? 97.f * V : 0.f);
			const float Height = bLoop ? 55.f : (bFire ? 88.f : 172.f) * (0.25f + 0.75f * Swell);
			FVector Prev = P;
			for (int32 j = 1; j <= 6; ++j)
			{
				const float W = j / 6.f;
				const FVector Next = P + Z * (Height * W) + Polar(Phase + W * 5.f + T * 7.f) * (W * (bFire ? 20.f : 50.f))
					- D * (W * W * (bFire ? 10.f : 61.f));
				Line(Prev, Next, (bFire ? 9.f : 14.f) * (1.1f - W) * (1.f - V), bFire && j == 2);
				Prev = Next;
			}
		}
		Arc(Base, X, Y, bLoop ? Radius : Wave, bLoop ? 1.5f : 5.f, false, T, 5.8f);
		if (!bLoop) { Spray(Base, Radius, Fast * 0.77f, 18, 60.f); }
		break;
	}
	case EPWPsi::Focus:
	case EPWPsi::Turn:
	{
		const bool bTurn = Kind == EPWPsi::Turn;
		const FVector Crown = Head + Z * (bTurn ? 38.f : 26.f);
		const APWCharacterBase* Pawn = Cast<APWCharacterBase>(Anchor.Get());
		if (!bTurn && Pawn)
		{
			const FVector Face = Head + Pawn->GetActorForwardVector() * 13.f;
			for (int32 Sign : { -1, 1 })
			{
				const FVector Side = Pawn->GetActorRightVector() * Sign;
				Line(Face + Side * 2.f, Face + Side * 8.f, 2.1f, true);
				Arc(Pawn->GetMuzzleLocation(), Side, Z, 12.f + Sign * 3.f, 2.2f, Sign > 0, T * 8.f * Sign, 4.8f);
			}
		}
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = i * PI / 3.f + T * (bTurn && i % 2 ? -1.f : 1.f);
			const FVector C = Crown + Z * (bTurn ? 8.f * FMath::Sin(i * 3.f + T * 4.f) : 0.f);
			Arc(C, X, Y, bTurn ? 34.f : 21.f, 2.1f, i % 3 == 0, A, 0.74f);
			if (bTurn) { Shard(C + Polar(A) * 34.f, Z * 11.f, Polar(A + 1.57f) * 6.f, 2.f); }
		}
		break;
	}
	case EPWPsi::Echo:
	case EPWPsi::Veil:
	{
		const bool bCopy = Kind == EPWPsi::Echo;
		const float Build = FMath::Min(T * 2.f, 1.f);
		if (bCopy && Build < 1.f)
		{
			const FVector Seam = Foot + Z * (2.f * H * Build);
			Fork(FMath::Lerp(EndPoint, Seam, Build), Seam, Y * 28.f, 2.f, 5.f);
			Arc(Seam, X, Y, 55.f, 4.f, true);
		}
		for (int32 i = 0; i < 8; i += Step)
		{
			const float V = FMath::Frac(T * (bCopy ? 0.63f : -0.37f) + i * 0.125f + 1.f);
			const float W = V < 0.f ? V + 1.f : V;
			const FVector C = Foot + Z * (W * 2.f * H);
			const float R = 22.f + 20.f * FMath::Sin(W * PI) + (1.f - Build) * 42.f;
			const float A = i * 2.4f + T * 1.6f;
			Arc(C, X, Y, R, bCopy ? 2.f : 1.2f, bCopy && i % 3 == 0, A, bCopy ? 2.7f : 1.2f);
			if (!bCopy) { Arc(C + Z * 4.f, X, Y, R + 3.f, 0.9f, true, A + 0.21f, 0.65f); }
		}
		break;
	}
	case EPWPsi::Familiar:
	{
		const float Open = 1.f - FMath::SmoothStep(0.23f, 0.96f, T);
		if (Open > 0.f)
		{
			for (int32 j = 0; j < 3; ++j)
			{
				Arc(Here + X * (j * 9.f), Y, Z, (117.f - 12.f * j) * Open, 6.f * Open, j == 1, T * 7.f + j * 2.f, 5.2f);
			}
		}
		for (int32 i = 0; i < 4; ++i)
		{
			const float A = T * 2.2f + i * PI * 0.5f;
			const FVector P = Here + Polar(A) * (50.f + Open * 68.f) + Z * (28.f * FMath::Sin(A * 2.f));
			Shard(P, Z * 18.f, Polar(A + 1.57f) * 11.f, 2.6f);
			Line(P, P - Polar(A + 1.57f) * 18.f, 1.4f, true);
		}
		break;
	}
	case EPWPsi::Hush:
	case EPWPsi::Dream:
	{
		const bool bSleep = Kind == EPWPsi::Dream;
		const FVector C = bSleep ? Head + Z * 31.f : Here;
		const float R = bSleep ? 19.f : Radius * (0.05f + U * 0.95f);
		for (int32 j = 0; j < 3; ++j)
		{
			const FVector P = C + Z * (8.f * FMath::Sin(T * 2.3f + j) + j * 6.f);
			Arc(P, bSleep ? Polar(T * 0.48f + j) : X, bSleep ? Z : Y, R * (1.f - 0.19f * j), 2.f, j == 1, 0.7f, bSleep ? 4.5f : 6.2f);
		}
		for (int32 i = 0; i < (bSleep ? 4 : 18); i += Step)
		{
			const float V = FMath::Frac(T * 0.48f + i * 0.382f);
			const FVector P = C + Polar(i * 2.4f + T * 0.27f) * R * (1.f - V * 0.72f) + Z * ((1.f - V) * (bSleep ? 27.f : 93.f));
			Line(P, P + Z * 6.f, 2.2f, true);
		}
		break;
	}
	}
}
