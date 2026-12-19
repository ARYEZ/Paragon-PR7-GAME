#include "Core/PWSound.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Sound/AmbientSound.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundWave.h"

namespace PWSoundTable
{
	enum class EKind : uint8 { Fight, Step, Wind, Traffic, Button };

	struct FRow
	{
		int32 Variants = 1;     // S_<Name>, or S_<Name>_1.._N
		float Loudness = 1.f;
		float Near = 700.f;     // full loudness up to here (the camera hangs 5 m behind the hero)
		float Far = 5000.f;     // silent this much further on
		float Gap = 0.05f;      // seconds before the same name may play again
		float Wobble = 0.06f;   // how much the pitch differs from one time to the next
		EKind Kind = EKind::Fight;
		FName Group;            // only one of a group within its gap: effects that always come in pairs
	};

	static const TMap<FName, FRow>& GetRows()
	{
		static const FName Support(TEXT("Support"));
		static const TMap<FName, FRow> Rows = {
			// feet
			{ TEXT("Step"),      FRow{ 5, 0.40f, 600.f, 1500.f, 0.07f, 0.08f, EKind::Step } },
			{ TEXT("StepGiant"), FRow{ 2, 1.60f, 900.f, 5000.f, 0.15f, 0.06f, EKind::Step } },
			{ TEXT("Land"),      FRow{ 1, 1.10f, 600.f, 2500.f, 0.10f } },
			{ TEXT("LandHard"),  FRow{ 1, 1.80f, 900.f, 6000.f, 0.15f } },
			// air
			{ TEXT("Swing"),     FRow{ 2, 0.60f, 600.f, 2000.f, 0.06f, 0.12f } },
			{ TEXT("TakeOff"),   FRow{ 1, 1.00f, 700.f, 3000.f, 0.20f } },
			{ TEXT("WindLoop"),  FRow{ 1, 2.60f, 0.f, 0.f, 0.f, 0.f, EKind::Wind } },
			// blows
			{ TEXT("Hit"),       FRow{ 3, 1.25f, 700.f, 3500.f, 0.05f, 0.09f } },
			{ TEXT("HitHeavy"),  FRow{ 3, 1.60f, 800.f, 5000.f, 0.07f, 0.07f } },
			{ TEXT("BodyFall"),  FRow{ 3, 1.10f, 700.f, 3000.f, 0.08f, 0.08f } },
			{ TEXT("Slam"),      FRow{ 1, 1.80f, 1200.f, 9000.f, 0.15f } },
			{ TEXT("Break"),     FRow{ 1, 0.90f, 700.f, 3500.f, 0.08f, 0.10f } },
			// the hero's powers
			{ TEXT("PsiCast"),   FRow{ 2, 0.90f, 800.f, 4500.f } },
			{ TEXT("PsiHit"),    FRow{ 2, 1.00f, 800.f, 4500.f } },
			{ TEXT("PsiBeam"),   FRow{ 1, 1.00f, 800.f, 5000.f } },
			{ TEXT("PsiBurst"),  FRow{ 1, 1.30f, 900.f, 7000.f, 0.10f } },
			{ TEXT("PsiStorm"),  FRow{ 1, 1.50f, 1200.f, 9000.f, 0.15f } },
			{ TEXT("PsiHold"),   FRow{ 1, 0.90f, 800.f, 4000.f, 0.12f } },
			{ TEXT("FireCast"),  FRow{ 1, 1.00f, 800.f, 4500.f } },
			{ TEXT("FireHit"),   FRow{ 1, 1.10f, 800.f, 5000.f, 0.08f } },
			{ TEXT("FireBurst"), FRow{ 1, 1.50f, 900.f, 7000.f, 0.10f } },
			{ TEXT("ArcCast"),   FRow{ 2, 0.90f, 800.f, 4500.f, 0.05f, 0.05f } },
			{ TEXT("ArcHit"),    FRow{ 2, 1.10f, 800.f, 5000.f, 0.05f, 0.07f } },
			{ TEXT("ArcCannon"), FRow{ 1, 1.30f, 900.f, 6000.f } },
			{ TEXT("ArcBlast"),  FRow{ 1, 1.50f, 1000.f, 8000.f, 0.10f } },
			{ TEXT("ArcWave"),   FRow{ 1, 1.30f, 900.f, 6000.f, 0.10f } },
			{ TEXT("ArcCharge"), FRow{ 1, 0.80f, 800.f, 4000.f, 0.10f, 0.f } },
			{ TEXT("ArcBeam"),   FRow{ 1, 1.60f, 1000.f, 9000.f, 0.10f } },
			{ TEXT("ArcNova"),   FRow{ 1, 2.00f, 1400.f, 12000.f, 0.20f } },
			{ TEXT("Heal"),      FRow{ 1, 0.60f, 800.f, 3500.f, 0.20f, 0.02f, EKind::Fight, Support } },
			{ TEXT("Shield"),    FRow{ 1, 0.70f, 800.f, 3500.f, 0.20f, 0.02f, EKind::Fight, Support } },
			{ TEXT("Buff"),      FRow{ 1, 0.60f, 800.f, 3500.f, 0.20f, 0.04f, EKind::Fight, Support } },
			{ TEXT("Teleport"),  FRow{ 1, 0.80f, 800.f, 4000.f, 0.25f } },
			// a mission door
			{ TEXT("Shutter"),   FRow{ 1, 0.90f, 600.f, 3000.f, 1.50f, 0.03f } },
			{ TEXT("DoorThrough"), FRow{ 1, 1.00f, 800.f, 4000.f, 0.50f, 0.03f } },
			// the other side
			{ TEXT("EnemyShot"), FRow{ 2, 0.80f, 700.f, 4500.f, 0.05f, 0.10f } },
			{ TEXT("Spit"),      FRow{ 1, 0.80f, 700.f, 3500.f, 0.06f, 0.12f } },
			{ TEXT("Mortar"),    FRow{ 1, 1.50f, 900.f, 8000.f, 0.10f } },
			// rewards and buttons
			{ TEXT("LevelUp"),     FRow{ 1, 0.90f, 0.f, 0.f, 0.5f, 0.f, EKind::Button } },
			{ TEXT("MissionDone"), FRow{ 1, 0.85f, 0.f, 0.f, 0.5f, 0.f, EKind::Button } },
			{ TEXT("Pickup"),      FRow{ 1, 0.60f, 0.f, 0.f, 0.15f, 0.f, EKind::Button } },
			{ TEXT("Click"),       FRow{ 1, 0.35f, 0.f, 0.f, 0.03f, 0.02f, EKind::Button } },
			{ TEXT("Deny"),        FRow{ 1, 0.35f, 0.f, 0.f, 0.5f, 0.f, EKind::Button } },
			// the city
			{ TEXT("CarLoop"),   FRow{ 1, 1.30f, 350.f, 3000.f, 0.f, 0.f, EKind::Traffic } },
			{ TEXT("Horn"),      FRow{ 2, 0.60f, 600.f, 5000.f, 2.0f, 0.05f, EKind::Traffic } },
		};
		return Rows;
	}

	struct FEffectSound { FName Key; float Loudness = 1.f; };

	static const TMap<FName, FEffectSound>& GetEffectSounds()
	{
		// (Blows themselves are heard where they are felt: APWCharacterBase::FeelHit.)
		static const TMap<FName, FEffectSound> Map = {
			{ TEXT("BoltCast"), { TEXT("PsiCast"), 1.f } },
			{ TEXT("BoltImpact"), { TEXT("PsiHit"), 1.f } },
			{ TEXT("BoltHitWorld"), { TEXT("PsiHit"), 0.6f } },
			{ TEXT("BeamImpact"), { TEXT("PsiBeam"), 1.f } },
			{ TEXT("Burst"), { TEXT("PsiBurst"), 1.f } },
			{ TEXT("BigBurst"), { TEXT("PsiStorm"), 1.f } },
			{ TEXT("TargetHit"), { TEXT("PsiHold"), 1.f } },
			{ TEXT("SelfBuff"), { TEXT("Buff"), 1.f } },
			{ TEXT("Heal"), { TEXT("Heal"), 1.f } },
			{ TEXT("Shield"), { TEXT("Shield"), 1.f } },
			{ TEXT("PsiShield"), { TEXT("Shield"), 1.f } },
			{ TEXT("FireCast"), { TEXT("FireCast"), 1.f } },
			{ TEXT("FireHit"), { TEXT("FireHit"), 1.f } },
			{ TEXT("FireHitWorld"), { TEXT("FireHit"), 0.6f } },
			{ TEXT("FireBeamHit"), { TEXT("FireHit"), 1.f } },
			{ TEXT("FireBurst"), { TEXT("FireBurst"), 1.f } },
			{ TEXT("ArcCast"), { TEXT("ArcCast"), 1.f } },
			{ TEXT("ArcHeavyCast"), { TEXT("ArcCannon"), 1.f } },
			{ TEXT("ArcHit"), { TEXT("ArcHit"), 1.f } },
			{ TEXT("ArcHeavyHit"), { TEXT("ArcHit"), 1.4f } },
			{ TEXT("ArcHitWorld"), { TEXT("ArcHit"), 0.6f } },
			{ TEXT("TeleportOut"), { TEXT("Teleport"), 1.f } },
			{ TEXT("SpawnIn"), { TEXT("Teleport"), 0.6f } },
			{ TEXT("MeleeHit"), { TEXT("Swing"), 1.f } },
			{ TEXT("BossHit"), { TEXT("Swing"), 1.6f } },
			{ TEXT("BiteHit"), { TEXT("Swing"), 1.f } },
			{ TEXT("MinionMuzzle"), { TEXT("EnemyShot"), 1.f } },
			{ TEXT("SiegeMuzzle"), { TEXT("Mortar"), 1.f } },
			{ TEXT("SpitMuzzle"), { TEXT("Spit"), 1.f } },
			{ TEXT("SpitHit"), { TEXT("Spit"), 0.6f } },
			{ TEXT("BossSlam"), { TEXT("Slam"), 0.85f } },
			{ TEXT("MonsterSlam"), { TEXT("Slam"), 1.f } },
			{ TEXT("BreakMelee"), { TEXT("Break"), 1.f } },
			{ TEXT("BreakRanged"), { TEXT("Break"), 1.f } },
			{ TEXT("BreakSuper"), { TEXT("Break"), 1.2f } },
			{ TEXT("BreakSiege"), { TEXT("Break"), 1.2f } },
			{ TEXT("BreakHollow"), { TEXT("Spit"), 1.2f } },
			{ TEXT("BreakBrute"), { TEXT("Break"), 1.2f } },
			{ TEXT("LevelUp"), { TEXT("LevelUp"), 1.f } },
		};
		return Map;
	}

	static int32 NumPlayed = 0;
	static const int32 MaxLicensed = 6; // S_<Name>, or S_<Name>_1.._6
	static TSet<FName> Licensed;
	static TMap<FName, int32> Counts;
	static TMap<FName, double> LastTime;

	static float KindLoudness(EKind Kind)
	{
		const FPWSoundSettings& S = PWSound::Get();
		const float Part = Kind == EKind::Step ? S.Footsteps : Kind == EKind::Wind ? S.Wind : Kind == EKind::Traffic ? S.Traffic : Kind == EKind::Button ? S.Buttons : S.Fights;
		return FMath::Clamp(S.Volume, 0.f, 2.f) * FMath::Clamp(Part, 0.f, 2.f);
	}

	static const TArray<USoundWave*>& FindWaves(FName Key)
	{
		// Loaded once and kept for the whole game (rooted below, so the plain pointers stay good).
		static TMap<FName, TArray<USoundWave*>> Loaded;
		if (const TArray<USoundWave*>* Known = Loaded.Find(Key)) { return *Known; }
		TArray<USoundWave*> Waves;
		if (const FRow* Row = GetRows().Find(Key))
		{
			// Sounds mixed from a bought sound library (Tools/make_licensed_sounds.py) take the place of our own when
			// they are there. They are never part of the repository, so the game must do without them too.
			for (int32 i = 0; i <= MaxLicensed && PWSound::Get().bUseLicensed; ++i)
			{
				const FString Name = i ? FString::Printf(TEXT("S_%s_%d"), *Key.ToString(), i) : FString::Printf(TEXT("S_%s"), *Key.ToString());
				if (USoundWave* Wave = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/PW/SoundsLicensed/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					Wave->AddToRoot();
					Waves.Add(Wave);
				}
				else if (i > 0) { break; }
			}
			if (Waves.Num() > 0)
			{
				Licensed.Add(Key);
				return Loaded.Add(Key, MoveTemp(Waves));
			}
			for (int32 i = 1; i <= Row->Variants; ++i)
			{
				const FString Name = Row->Variants > 1 ? FString::Printf(TEXT("S_%s_%d"), *Key.ToString(), i) : FString::Printf(TEXT("S_%s"), *Key.ToString());
				if (USoundWave* Wave = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/PW/Sounds/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					Wave->AddToRoot();
					Waves.Add(Wave);
				}
			}
		}
		return Loaded.Add(Key, MoveTemp(Waves));
	}

	static USoundAttenuation* FindReach(const FRow& Row)
	{
		static TMap<FIntPoint, USoundAttenuation*> Made;
		const FIntPoint Reach(FMath::RoundToInt(Row.Near), FMath::RoundToInt(Row.Far));
		USoundAttenuation*& Out = Made.FindOrAdd(Reach);
		if (!Out)
		{
			Out = NewObject<USoundAttenuation>(GetTransientPackage());
			Out->AddToRoot();
			FSoundAttenuationSettings& A = Out->Attenuation;
			A.bAttenuate = true;
			A.bSpatialize = true;
			A.AttenuationShape = EAttenuationShape::Sphere;
			A.AttenuationShapeExtents = FVector(Row.Near);
			A.FalloffDistance = Row.Far;
			A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
			A.dBAttenuationAtMax = -40.f;
			// Far away only the low part of a sound is left.
			A.bAttenuateWithLPF = true;
			A.LPFRadiusMin = Row.Near;
			A.LPFRadiusMax = Row.Near + Row.Far;
			A.LPFFrequencyAtMin = 20000.f;
			A.LPFFrequencyAtMax = 2500.f;
		}
		return Out;
	}

	/** A big fight may ask for dozens of sounds at once: the nearest and newest few are enough. */
	static USoundConcurrency* FindCrowdLimit(EKind Kind)
	{
		static USoundConcurrency* Limits[5] = {};
		USoundConcurrency*& Out = Limits[static_cast<int32>(Kind)];
		if (!Out)
		{
			Out = NewObject<USoundConcurrency>(GetTransientPackage());
			Out->AddToRoot();
			Out->Concurrency.MaxCount = Kind == EKind::Fight ? 14 : Kind == EKind::Step ? 6 : 5;
			Out->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopFarthestThenOldest;
		}
		return Out;
	}

	static bool Start(const UObject* WorldContext, FName Key, const FVector* Where, float Loudness, float Pitch)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const FRow* Row = GetRows().Find(Key);
		if (!World || !World->IsGameWorld() || !Row) { return false; }
		const TArray<USoundWave*>& Waves = FindWaves(Key);
		const float Loud = Loudness * Row->Loudness * KindLoudness(Row->Kind);
		if (Waves.IsEmpty() || Loud < 0.005f) { return false; }
		if (Where)
		{
			// Out of earshot: not worth starting, and it must not hold back a nearer one.
			const APlayerCameraManager* View = UGameplayStatics::GetPlayerCameraManager(World, 0);
			if (View && FVector::DistSquared(View->GetCameraLocation(), *Where) > FMath::Square(Row->Near + Row->Far)) { return false; }
		}
		const FName Group = Row->Group.IsNone() ? Key : Row->Group;
		const double Now = World->GetTimeSeconds();
		const double* Last = LastTime.Find(Group);
		if (Last && Now >= *Last && Now - *Last < Row->Gap) { return false; } // (world time restarts with each play session)
		LastTime.Add(Group, Now);

		static TMap<FName, int32> LastVariant;
		int32& Variant = LastVariant.FindOrAdd(Key, 0);
		Variant = Waves.Num() > 1 ? (Variant + FMath::RandRange(1, Waves.Num() - 1)) % Waves.Num() : 0; // never the same one twice running
		const float Tone = Pitch * FMath::FRandRange(1.f - Row->Wobble, 1.f + Row->Wobble);
		if (Where) { UGameplayStatics::PlaySoundAtLocation(World, Waves[Variant], *Where, FRotator::ZeroRotator, Loud, Tone, 0.f, FindReach(*Row), FindCrowdLimit(Row->Kind)); }
		else { UGameplayStatics::PlaySound2D(World, Waves[Variant], Loud, Tone); }
		++NumPlayed;
		++Counts.FindOrAdd(Key);
		return true;
	}
}

const FPWSoundSettings& PWSound::Get()
{
	return UPWAssetSettings::Get()->Sound;
}

bool PWSound::Play(const UObject* WorldContext, FName Key, const FVector& Where, float Loudness, float Pitch)
{
	return PWSoundTable::Start(WorldContext, Key, &Where, Loudness, Pitch);
}

bool PWSound::Play2D(const UObject* WorldContext, FName Key, float Loudness, float Pitch)
{
	return PWSoundTable::Start(WorldContext, Key, nullptr, Loudness, Pitch);
}

void PWSound::ForEffect(const UObject* WorldContext, FName Effect, const FVector& Where)
{
	const PWSoundTable::FEffectSound* Sound = PWSoundTable::GetEffectSounds().Find(Effect);
	if (!Sound) { return; }
	const PWSoundTable::FRow* Row = PWSoundTable::GetRows().Find(Sound->Key);
	const bool bNoPlace = Row && Row->Kind == PWSoundTable::EKind::Button;
	PWSoundTable::Start(WorldContext, Sound->Key, bNoPlace ? nullptr : &Where, Sound->Loudness, 1.f);
}

UAudioComponent* PWSound::MakeLoop(AActor* Owner, FName Key, USceneComponent* Parent)
{
	const PWSoundTable::FRow* Row = PWSoundTable::GetRows().Find(Key);
	const TArray<USoundWave*>& Waves = PWSoundTable::FindWaves(Key);
	if (!Row || Waves.IsEmpty() || !Owner || !Owner->GetWorld()) { return nullptr; }
	UAudioComponent* Loop = NewObject<UAudioComponent>(Owner);
	Loop->bAutoActivate = false;
	Loop->bAutoDestroy = false;
	Loop->bStopWhenOwnerDestroyed = true;
	Loop->SetSound(Waves[0]);
	if (Parent)
	{
		Loop->AttenuationSettings = PWSoundTable::FindReach(*Row);
		Loop->SetupAttachment(Parent);
	}
	else
	{
		Loop->bAllowSpatialization = false;
	}
	Loop->RegisterComponent();
	return Loop;
}

void PWSound::DriveLoop(UAudioComponent* Loop, FName Key, float Loudness, float Pitch)
{
	const PWSoundTable::FRow* Row = PWSoundTable::GetRows().Find(Key);
	if (!Loop || !Row) { return; }
	const float Loud = Loudness * Row->Loudness * PWSoundTable::KindLoudness(Row->Kind);
	if (Loud < 0.01f)
	{
		if (Loop->IsPlaying()) { Loop->Stop(); }
		return;
	}
	Loop->SetVolumeMultiplier(Loud);
	Loop->SetPitchMultiplier(Pitch);
	if (!Loop->IsPlaying())
	{
		Loop->Play(FMath::FRandRange(0.f, 3.f)); // two cars never hum in step
		++PWSoundTable::Counts.FindOrAdd(Key);
	}
}

void PWSound::SetStreet(UWorld* World)
{
	// The level's own background of streets and birds: turned down a little, so that it lies under the fights.
	const float Street = FMath::Clamp(Get().Volume * Get().Street, 0.f, 2.f);
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		if (UAudioComponent* Hum = It->GetAudioComponent()) { Hum->SetVolumeMultiplier(Hum->VolumeMultiplier * Street); }
	}
}

void PWSound::Preload()
{
	for (const TPair<FName, PWSoundTable::FRow>& Row : PWSoundTable::GetRows()) { PWSoundTable::FindWaves(Row.Key); }
}

int32 PWSound::GetNumPlayed() { return PWSoundTable::NumPlayed; }
int32 PWSound::GetNumPlayed(FName Key) { return PWSoundTable::Counts.FindRef(Key); }

TArray<FString> PWSound::GetMissing()
{
	TArray<FString> Out;
	for (const TPair<FName, PWSoundTable::FRow>& Row : PWSoundTable::GetRows())
	{
		const int32 Found = PWSoundTable::FindWaves(Row.Key).Num();
		// (A licensed sound may come in any number.)
		if (Found < (PWSoundTable::Licensed.Contains(Row.Key) ? 1 : Row.Value.Variants)) { Out.Add(Row.Key.ToString()); }
	}
	return Out;
}

TArray<FString> PWSound::GetLicensed()
{
	Preload();
	TArray<FString> Out;
	for (const FName& Key : PWSoundTable::Licensed) { Out.Add(Key.ToString()); }
	Out.Sort();
	return Out;
}

TArray<FString> PWSound::GetUnknown()
{
	TArray<FString> Out;
	for (const TPair<FName, PWSoundTable::FEffectSound>& Entry : PWSoundTable::GetEffectSounds())
	{
		if (!PWSoundTable::GetRows().Contains(Entry.Value.Key)) { Out.Add(Entry.Key.ToString()); }
	}
	return Out;
}
