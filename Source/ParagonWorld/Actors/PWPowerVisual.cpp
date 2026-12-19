#include "Actors/PWPowerVisual.h"
#include "Actors/PWEnergyFX.h"
#include "Core/PWSound.h"
#include "Core/PWFeel.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystemComponent.h"
#include "Particles/ParticleSystem.h"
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
		float Opacity = 0.3f;
		if (Radius > 150.f)
		{
			Visual->AddActorWorldOffset(FVector(0.f, 0.f, -50.f));
			// Big area pulses are a shockwave ring running out over the ground (our own shape: a band 50 across, facing
			// along X), not a filled ball: a ball that size is a wall of colour to anyone standing in it.
			if (UStaticMesh* Ring = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/PW/Energy/SM_Ring.SM_Ring")))
			{
				Visual->Mesh->SetStaticMesh(Ring);
				Visual->SetActorRotation(FRotator(90.f, 0.f, 0.f));
				Visual->BaseScale = FVector(FMath::Clamp(Radius / 120.f, 1.5f, 5.f), Radius / 50.f, Radius / 50.f);
				Visual->bIsRing = true;
				Opacity = 0.42f;
			}
			else
			{
				// Without it, a flat disc, so that at least it never swallows the camera.
				Visual->BaseScale.Z = 0.5f;
			}
		}
		Visual->Mesh->SetWorldScale3D(Visual->BaseScale * 0.2f);
		Visual->Duration = InDuration;
		Visual->InitGlow(Color, Opacity, FMath::Clamp(Radius * 1.5f, 200.f, 1500.f));
	}
	return Visual;
}

namespace
{
	int32 GEffectsPlayed = 0;

	const TMap<FName, const TCHAR*>& GetEffectPaths()
	{
		static const TMap<FName, const TCHAR*> Paths = {
			{ TEXT("BoltCast"),        TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Primary/FX/P_PhasePrimaryCastR.P_PhasePrimaryCastR") },
			{ TEXT("BoltTrail"),       TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Primary/FX/P_PhaseProjectileRibbons.P_PhaseProjectileRibbons") },
			{ TEXT("BoltImpact"),      TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Primary/FX/P_PhasePrimaryImpact.P_PhasePrimaryImpact") },
			{ TEXT("BoltHitWorld"),    TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Primary/FX/P_PhasePrimaryHitWorld.P_PhasePrimaryHitWorld") },
			{ TEXT("BeamImpact"),      TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Beam/FX/P_BeamImpactDamage.P_BeamImpactDamage") },
			{ TEXT("Burst"),           TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Flash/FX/P_PhaseFlash.P_PhaseFlash") },
			{ TEXT("TargetHit"),       TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Link/FX/P_PhaseLinkImpact.P_PhaseLinkImpact") },
			{ TEXT("SelfBuff"),        TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Link/FX/P_PhaseLinkActivate.P_PhaseLinkActivate") },
			{ TEXT("MeleeHit"),        TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_melee/FX/Impacts/P_Minion_Impact_Default.P_Minion_Impact_Default") },
			{ TEXT("EnemyBoltImpact"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_melee/FX/Impacts/P_Minion_Impact_Default.P_Minion_Impact_Default") },
			{ TEXT("BossHit"),         TEXT("/Game/ParagonGrux/FX/Particles/Abilities/Primary/FX/P_Grux_Melee_SucessfulImpact.P_Grux_Melee_SucessfulImpact") },
			{ TEXT("BossSlam"),        TEXT("/Game/ParagonGrux/FX/Particles/Abilities/HardKnocks/FX/P_Hardknocks_AOE.P_Hardknocks_AOE") },
			{ TEXT("MinionMuzzle"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Shared/P_MinionMuzzle.P_MinionMuzzle") },
			{ TEXT("SiegeMuzzle"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Shared/P_Minion_Seige_Muzzle.P_Minion_Seige_Muzzle") },
			{ TEXT("SpitMuzzle"), TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Black/Abilities/RangedAttack/FX/P_SpitAttack_MuzzleFlash.P_SpitAttack_MuzzleFlash") },
			{ TEXT("SpitHit"), TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Blue/FX/P_Spit_Attack_Impact.P_Spit_Attack_Impact") },
			{ TEXT("BiteHit"), TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Black/Abilities/MeleeAttack/FX/P_BiteAttack_Impact.P_BiteAttack_Impact") },
			{ TEXT("BreakMelee"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_melee/FX/Death/P_MeleeMinion_Chunks_Ranged.P_MeleeMinion_Chunks_Ranged") },
			{ TEXT("BreakRanged"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_melee/FX/Death/P_RangedMinion_Chunks3.P_RangedMinion_Chunks3") },
			{ TEXT("BreakSuper"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_Super/FX/Death/P_SuperMinion_Chunks.P_SuperMinion_Chunks") },
			{ TEXT("BreakSiege"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Minion_Siege/FX/Death/P_SiegeMinion_Chunks.P_SiegeMinion_Chunks") },
			{ TEXT("BreakHollow"), TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Blue/FX/P_Buff_Bug_Death.P_Buff_Bug_Death") },
			{ TEXT("BreakBrute"), TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_White/FX/P_JungleMinion_DeathChunks.P_JungleMinion_DeathChunks") },
			{ TEXT("LevelUp"), TEXT("/Game/ParagonMinions/FX/Particles/SharedGameplay/States/LevelUp/P_LevelUp.P_LevelUp") },
			{ TEXT("Shield"), TEXT("/Game/ParagonMinions/FX/Particles/SharedGameplay/States/Shield/P_Shield_Activated.P_Shield_Activated") },
			{ TEXT("Heal"), TEXT("/Game/ParagonMinions/FX/Particles/PlayerBuffs/P_DroppedBuff_HealthRegen.P_DroppedBuff_HealthRegen") },
			{ TEXT("SpawnIn"), TEXT("/Game/ParagonMinions/FX/Particles/Minions/Shared/P_MinionSpawn.P_MinionSpawn") },
			{ TEXT("BossRoar"), TEXT("/Game/ParagonGrux/FX/Particles/Abilities/Ultimate/FX/Rework/P_GruxUlt_Roar.P_GruxUlt_Roar") },
			{ TEXT("BossShockwave"), TEXT("/Game/ParagonGrux/FX/Particles/Abilities/Primary/FX/P_Grux_Melee_ShockwaveImpact.P_Grux_Melee_ShockwaveImpact") },
			{ TEXT("BigBurst"), TEXT("/Game/ParagonPhase/FX/Particles/Abilities/Ultimate/FX/P_PhaseUlt.P_PhaseUlt") },
			{ TEXT("Stunned"),         TEXT("/Game/ParagonMinions/FX/Particles/SharedGameplay/States/Stun/P_StunnedLoop.P_StunnedLoop") },
			{ TEXT("FireCast"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_FireBall_Strong_MuzzFlash_01.P_FireBall_Strong_MuzzFlash_01") },
			{ TEXT("FireTrail"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_FireBall_Strong.P_FireBall_Strong") },
			{ TEXT("FireHit"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_Ranged_Firey_ImpactLg.P_Ranged_Firey_ImpactLg") },
			{ TEXT("FireHitWorld"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_Ranged_Firey_Impact.P_Ranged_Firey_Impact") },
			{ TEXT("FireBeamHit"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_FireBall_Strong_Death_01.P_FireBall_Strong_Death_01") },
			{ TEXT("FireBurst"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Mobile/Fire/combat/P_Fire_AOE_Blast_mobile.P_Fire_AOE_Blast_mobile") },
			{ TEXT("OnFire"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Ambient/Fire/P_Env_Fire_Grate_01.P_Env_Fire_Grate_01") },
			{ TEXT("PsiShield"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Ability/Defense/P_Shield_Sphere_Buff.P_Shield_Sphere_Buff") },
			{ TEXT("TeleportOut"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Archive/P_Teleport_Target.P_Teleport_Target") },
			{ TEXT("DustStep"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Combat_Base/Notifies/P_FootSteps_Run.P_FootSteps_Run") },
			{ TEXT("HeavyHit"), TEXT("/Game/InfinityBladeEffects/Effects/FX_Combat_Base/Impact/P_Impact_Enemy_Strong.P_Impact_Enemy_Strong") },
			{ TEXT("MonsterSlam"),     TEXT("/Game/ParagonMinions/FX/Particles/Buffs/Buff_Red/FX/P_Buff_Red_BigSmash_Impact.P_Buff_Red_BigSmash_Impact") },
		};
		return Paths;
	}

	/** What to play instead when a pack is not installed. */
	FName GetStandIn(FName Key)
	{
		static const TMap<FName, FName> StandIns = {
			{ TEXT("FireCast"), TEXT("BoltCast") }, { TEXT("FireTrail"), TEXT("BoltTrail") }, { TEXT("FireHit"), TEXT("BoltImpact") }, { TEXT("FireHitWorld"), TEXT("BoltHitWorld") },
			{ TEXT("FireBeamHit"), TEXT("BeamImpact") }, { TEXT("FireBurst"), TEXT("Burst") }, { TEXT("PsiShield"), TEXT("Shield") }, { TEXT("TeleportOut"), TEXT("Burst") } };
		const FName* Found = StandIns.Find(Key);
		return Found ? *Found : NAME_None;
	}

	UParticleSystem* FindEffect(FName Key)
	{
		// Loaded once and kept: a null entry means "looked, not there".
		static TMap<FName, TWeakObjectPtr<UParticleSystem>> Loaded;
		if (const TWeakObjectPtr<UParticleSystem>* Known = Loaded.Find(Key))
		{
			return Known->Get();
		}
		const TCHAR* const* Path = GetEffectPaths().Find(Key);
		UParticleSystem* Effect = Path ? LoadObject<UParticleSystem>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (Effect)
		{
			Effect->AddToRoot(); // never garbage collected, so no reload hitch mid-fight
		}
		else if (!GetStandIn(Key).IsNone())
		{
			Effect = FindEffect(GetStandIn(Key));
		}
		Loaded.Add(Key, Effect);
		return Effect;
	}
}

namespace
{
	UParticleSystemComponent* PlayParticles(UWorld* World, UParticleSystem* Effect, const FVector& Location, const FRotator& Rotation, float Scale, USceneComponent* AttachTo);
}

bool APWPowerVisual::HasEffect(FName Key)
{
	return !Key.IsNone() && (APWEnergyFX::Handles(Key) ? APWEnergyFX::GetMissing().IsEmpty() : FindEffect(Key) != nullptr);
}

void APWPowerVisual::SpawnEffectOrPulse(const UObject* WorldContext, FName Key, const FVector& Location, float PulseRadius, const FLinearColor& PulseColor, float PulseDuration, const FRotator& Rotation, float Scale)
{
	if (!SpawnEffect(WorldContext, Key, Location, Rotation, Scale) && !(APWEnergyFX::Handles(Key) && HasEffect(Key)))
	{
		SpawnPulse(WorldContext, Location, PulseRadius, PulseColor, PulseDuration);
	}
}

UParticleSystemComponent* APWPowerVisual::SpawnEffect(const UObject* WorldContext, FName Key, const FVector& Location, const FRotator& Rotation, float Scale, USceneComponent* AttachTo)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UParticleSystem* Effect = (World && !Key.IsNone()) ? FindEffect(Key) : nullptr;
	PWSound::ForEffect(World, Key, AttachTo ? AttachTo->GetComponentLocation() : Location);
	if (World && APWEnergyFX::Handles(Key))
	{
		// The energy powers are built from our own shapes, not from a pack's particles.
		APWEnergyFX::Play(World, Key, Location, Rotation, Scale, AttachTo);
		return nullptr;
	}
	return PlayParticles(World, Effect, Location, Rotation, Scale, AttachTo);
}

UParticleSystemComponent* APWPowerVisual::SpawnEffectAsset(const UObject* WorldContext, const TCHAR* AssetPath, const FVector& Location, const FRotator& Rotation, float Scale, USceneComponent* AttachTo)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UParticleSystem* Effect = (World && AssetPath) ? LoadObject<UParticleSystem>(nullptr, AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
	return PlayParticles(World, Effect, Location, Rotation, Scale, AttachTo);
}

namespace
{
UParticleSystemComponent* PlayParticles(UWorld* World, UParticleSystem* Effect, const FVector& Location, const FRotator& Rotation, float Scale, USceneComponent* AttachTo)
{
	if (!World || !Effect)
	{
		return nullptr;
	}
	UParticleSystemComponent* Component = AttachTo
		? UGameplayStatics::SpawnEmitterAttached(Effect, AttachTo, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale), EAttachLocation::KeepRelativeOffset, true)
		: UGameplayStatics::SpawnEmitterAtLocation(World, Effect, Location, Rotation, FVector(Scale), true);
	if (Component && !AttachTo)
	{
		// Some of the packs' effects loop forever; nothing loose outlives the moment it was for.
		TWeakObjectPtr<UParticleSystemComponent> Weak(Component);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Weak]()
		{
			if (Weak.IsValid())
			{
				Weak->DestroyComponent();
			}
		}), 4.f, false);
	}
	GEffectsPlayed += Component ? 1 : 0;
	return Component;
}
}

namespace
{
	int32 GVoicesPlayed = 0;

	const TMap<FName, const TCHAR*>& GetVoicePaths()
	{
		static const TMap<FName, const TCHAR*> Paths = {
			{ TEXT("HeroCast"),      TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Sounds/SoundCues/Phase_Effort_Ability_Primary.Phase_Effort_Ability_Primary") },
			{ TEXT("HeroPain"),      TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Sounds/SoundCues/Phase_Effort_Pain.Phase_Effort_Pain") },
			{ TEXT("HeroPainHeavy"), TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Sounds/SoundCues/Phase_Effort_PainHeavy.Phase_Effort_PainHeavy") },
			{ TEXT("HeroDeath"),     TEXT("/Game/ParagonPhase/Characters/Heroes/Phase/Sounds/SoundCues/Phase_Effort_Death.Phase_Effort_Death") },
			{ TEXT("BossAttack"),    TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundCues/Grux_Effort_Attack.Grux_Effort_Attack") },
			{ TEXT("BossSlam"),      TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundCues/Grux_Effort_Ability_Ultimate.Grux_Effort_Ability_Ultimate") },
			{ TEXT("BossPain"),      TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundCues/Grux_Effort_Pain.Grux_Effort_Pain") },
			{ TEXT("BossDeath"),     TEXT("/Game/ParagonGrux/Characters/Heroes/Grux/Sounds/SoundCues/Grux_Effort_Death.Grux_Effort_Death") },
		};
		return Paths;
	}

	USoundBase* FindVoice(FName Key)
	{
		static TMap<FName, TWeakObjectPtr<USoundBase>> Loaded;
		if (const TWeakObjectPtr<USoundBase>* Known = Loaded.Find(Key))
		{
			return Known->Get();
		}
		const TCHAR* const* Path = GetVoicePaths().Find(Key);
		USoundBase* Sound = Path ? LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (Sound)
		{
			Sound->AddToRoot();
		}
		Loaded.Add(Key, Sound);
		return Sound;
	}
}

bool APWPowerVisual::PlayVoice(const AActor* Speaker, FName Key, float MinGap, float Pitch)
{
	UWorld* World = Speaker ? Speaker->GetWorld() : nullptr;
	USoundBase* Sound = World ? FindVoice(Key) : nullptr;
	if (!Sound)
	{
		return false;
	}
	// (World time restarts with each play session, so a timestamp from the future is stale.)
	static TMap<FName, double> LastPlayed;
	const double Now = World->GetTimeSeconds();
	double& Last = LastPlayed.FindOrAdd(Key, -1000.0);
	if (Now >= Last && Now - Last < MinGap)
	{
		return false;
	}
	Last = Now;
	UGameplayStatics::PlaySoundAtLocation(World, Sound, Speaker->GetActorLocation(), 0.8f, Pitch);
	++GVoicesPlayed;
	return true;
}

int32 APWPowerVisual::GetVoicesPlayed()
{
	return GVoicesPlayed;
}

void APWPowerVisual::PreloadEffects()
{
	PWFeel::Preload();
	PWSound::Preload();
	APWEnergyFX::Preload();
	for (const TPair<FName, const TCHAR*>& Entry : GetVoicePaths())
	{
		FindVoice(Entry.Key);
	}
	for (const TPair<FName, const TCHAR*>& Entry : GetEffectPaths())
	{
		FindEffect(Entry.Key);
	}
}

int32 APWPowerVisual::GetEffectsPlayed()
{
	return GEffectsPlayed;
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
