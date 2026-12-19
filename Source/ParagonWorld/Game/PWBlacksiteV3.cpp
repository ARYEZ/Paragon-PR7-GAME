#include "Game/PWFractureMode.h"
#include "Core/PWAssetSettings.h"
#include "Game/PWPlayerState.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Camera/CameraComponent.h"
#include "Components/LightComponentBase.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/Package.h"
#include "Misc/Paths.h"
#include "CollisionShape.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"

namespace PWBlacksite
{
	// Measure the actual collision in the installed level. Demo maps need not contain a nav volume.
	struct FSurvey
	{
		UWorld* World;
		FCollisionQueryParams Query;
		TArray<FVector> Floor;
		TArray<int32> Distance;
		TSet<FIntVector> Seen;

		FSurvey(UWorld* InWorld, AActor* Hero)
			: World(InWorld), Query(SCENE_QUERY_STAT(PWBlacksiteFloor), false, Hero) {}

		bool GroundAt(const FVector& Probe, FVector& Feet, double Below) const
		{
			FHitResult Hit;
			if (!World->LineTraceSingleByChannel(Hit, Probe, Probe - FVector(0,0,Below), ECC_Pawn, Query)
				|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < .73) { return false; }
			Feet = Hit.ImpactPoint;
			return !World->OverlapBlockingTestByChannel(Feet + FVector(0,0,101), FQuat::Identity,
				ECC_Pawn, FCollisionShape::MakeCapsule(43.f, 96.f), Query);
		}

		bool Clear(const FVector& A, const FVector& B, float Radius, ECollisionChannel Channel) const
		{
			return !World->SweepTestByChannel(A, B, FQuat::Identity, Channel, FCollisionShape::MakeSphere(Radius), Query);
		}

		void Grow(const FVector& Root)
		{
			Floor.Reset();
			Distance.Reset();
			Seen.Reset();
			Floor.Add(Root);
			Distance.Add(0);
			Seen.Add(FIntVector(0,0,0));
			const FVector Step[] = { FVector(125,0,0), FVector(-125,0,0), FVector(0,125,0), FVector(0,-125,0) };
			const FVector Chest(0,0,100);
			for (int32 I = 0; I < Floor.Num() && Floor.Num() < 2600; ++I)
			{
				const FVector Here = Floor[I];
				for (const FVector& D : Step)
				{
					FVector There;
					if (!GroundAt(Here + D + Chest, There, 205.) || FMath::Abs(There.Z - Here.Z) > 85.) { continue; }
					const FVector P = There - Root;
					const FIntVector Key(FMath::RoundToInt(P.X / 125.), FMath::RoundToInt(P.Y / 125.), FMath::RoundToInt(P.Z / 75.));
					if (Seen.Contains(Key) || !Clear(Here + Chest, There + Chest, 40.f, ECC_Pawn)) { continue; }
					Seen.Add(Key);
					Floor.Add(There);
					const int32 NextDistance = Distance[I] + 1;
					Distance.Add(NextDistance);
				}
			}
		}

		bool FindDeck(const TArray<FVector>& Seeds)
		{
			FVector Best = FVector::ZeroVector;
			int32 Largest = 0;
			int32 Tries = 0;
			for (const FVector& Seed : Seeds)
			{
				FVector Feet;
				if (!GroundAt(Seed, Feet, 550.) || (Largest > 0 && FVector::DistSquared(Feet, Best) < 90000.)) { continue; }
				Grow(Feet);
				if (Floor.Num() > Largest) { Largest = Floor.Num(); Best = Feet; }
				if (Largest >= 110 || ++Tries >= 24) { break; }
			}
			if (Largest < 12) { return false; }
			Grow(Best);
			return true;
		}

		void Plan(TArray<FVector>& Starts, TArray<FVector>& Ends, TArray<FVector>& Targets) const
		{
			TArray<int32> Anchors;
			Anchors.Add(0);
			// Space the twelve shots throughout the connected floor, then travel from near to far.
			while (Anchors.Num() < 12)
			{
				double BestScore = -1.;
				int32 Pick = 0;
				for (int32 I = 0; I < Floor.Num(); ++I)
				{
					double Score = 1.e20;
					for (int32 K : Anchors) { Score = FMath::Min(Score, FVector::DistSquared(Floor[I], Floor[K])); }
					if (Score > BestScore) { Pick = I; BestScore = Score; }
				}
				Anchors.Add(Pick);
			}
			Anchors.Sort([this](int32 A, int32 B) { return Distance[A] < Distance[B]; });
			for (int32 J = 0; J < Anchors.Num(); ++J)
			{
				const FVector Eye = Floor[Anchors[J]] + FVector(0,0,157);
				FVector Forward = FVector::ForwardVector;
				double Longest = -1.;
				for (int32 Ray = 0; Ray < 32; ++Ray)
				{
					const FVector Dir = FRotator(0, Ray * 11.25, 0).Vector();
					FHitResult Hit;
					const double Depth = World->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 2200., ECC_Visibility, Query) ? Hit.Distance : 2200.;
					double Score = FMath::Min(Depth, 1800.);
					const FVector Side = FVector::CrossProduct(FVector::UpVector, Dir);
					for (double Hand : {-1., 1.})
					{
						if (Clear(Eye, Eye + Dir * 440. + Side * (Hand * 140.), 12.f, ECC_Visibility)) { Score += 180.; }
					}
					if (Score > Longest) { Longest = Score; Forward = Dir; }
				}
				const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
				FVector End = Eye;
				for (int32 N = 1; N <= 14; ++N)
				{
					const FVector Test = Eye + (Forward + Right * (J % 2 ? .16 : -.16)) * (N * 35.);
					FVector GroundPoint;
					if (!GroundAt(Test, GroundPoint, 218.) || FMath::Abs(Test.Z - GroundPoint.Z - 157.) > 48.
						|| !Clear(Eye, Test, 24.f, ECC_Visibility) || !Clear(Eye, Test, 24.f, ECC_Pawn)
						|| !Clear(Test, Test + Forward * 90., 12.f, ECC_Visibility)) { break; }
					End = Test;
				}
				Starts.Add(Eye);
				Ends.Add(End);
				Targets.Add(End + Forward * 625. + FVector(0,0,(J % 3 - 1) * 43.));
			}
		}
	};
}

void APWFractureMode::StartBlacksite()
{
	const auto& Maps = UPWAssetSettings::Get()->Interiors;
	const FString Loaded = GetWorld()->GetOutermost()->GetName();
	for (int32 I = 0; I < 2 && I < Maps.Num(); ++I)
	{
		if (Maps[I].Map.GetLongPackageName() == Loaded) { BlacksiteWing = I; }
	}
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Hero || BlacksiteWing == INDEX_NONE || Maps.Num() < 2 || !APWPlayerState::IsAjaxPreview())
	{
		UE_LOG(LogTemp, Error, TEXT("Blacksite V3 requires Ajax and a configured native interior. Got %s"), *Loaded);
		FinishOmegaTour();
		return;
	}
	if (PC->PlayerCameraManager) { PC->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false); }
	Hero->GetCharacterMovement()->DisableMovement();
	Hero->SetActorEnableCollision(false);
	StopLevelCinematics();
	GetWorldTimerManager().SetTimer(FractureTimer, this, &APWFractureMode::SurveyBlacksite, 2.f, false);
}

void APWFractureMode::SurveyBlacksite()
{
	StopLevelCinematics();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Hero
		|| !Hero->GetMesh() || !Hero->GetMesh()->GetSkeletalMeshAsset()
		|| Hero->GetMesh()->GetSkeletalMeshAsset() != UPWAssetSettings::Get()->PreviewHero.LoadSynchronous())
	{
		UE_LOG(LogTemp, Error, TEXT("Blacksite V3: Ajax mesh is not active"));
		FinishOmegaTour();
		return;
	}
	const auto& Def = UPWAssetSettings::Get()->Interiors[BlacksiteWing];
	TArray<FVector> Seeds;
	TArray<FVector> OtherSeeds;
	if (!Def.Entry.IsNearlyZero()) { Seeds.Add(Def.Entry + FVector(0,0,120)); }
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It) { Seeds.Add(It->GetActorLocation() + FVector(0,0,30)); }
	const FString Root = FPaths::GetPath(FPaths::GetPath(Def.Map.GetLongPackageName())) + TEXT("/");
	int32 LightCount = 0;
	int32 DynamicCount = 0;
	int32 MeshCount = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Item = *It;
		if (Item == Hero || Item->IsA<APlayerController>()) { continue; }
		TInlineComponentArray<ULightComponentBase*> Lamps(Item);
		for (ULightComponentBase* Lamp : Lamps)
		{
			++LightCount;
			// Lumen does not display the baked contribution of static lights.
			if (Lamp->Mobility == EComponentMobility::Static)
			{
				Lamp->SetMobility(EComponentMobility::Movable);
				++DynamicCount;
			}
		}
		TInlineComponentArray<UStaticMeshComponent*> Pieces(Item);
		for (UStaticMeshComponent* Piece : Pieces)
		{
			UStaticMesh* Asset = Piece->GetStaticMesh();
			if (!Asset || !Asset->GetOutermost()->GetName().StartsWith(Root) || !Piece->IsRegistered()) { continue; }
			++MeshCount;
			const FBox Box = Piece->Bounds.GetBox();
			const FVector Size = Box.GetSize();
			if (Size.X > 85. && Size.Y > 85. && Size.Z < 120. && Size.GetMax() < 15000.)
			{
				const FVector Surface(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z + 110.);
				if (Asset->GetName().Contains(TEXT("Floor"))) { Seeds.Add(Surface); }
				else { OtherSeeds.Add(Surface); }
			}
		}
	}
	Seeds.Append(OtherSeeds);
	PWBlacksite::FSurvey Survey(GetWorld(), Hero);
	if (MeshCount < 10 || LightCount < 1 || !Survey.FindDeck(Seeds))
	{
		UE_LOG(LogTemp, Error, TEXT("Blacksite V3 failed floor or pack check: %s meshes=%d lamps=%d seeds=%d"), *Def.Name, MeshCount, LightCount, Seeds.Num());
		FinishOmegaTour();
		return;
	}
	Survey.Plan(BlacksiteFrom, BlacksiteTo, BlacksiteAim);
	BlacksiteEntry = Survey.Floor[0] + FVector(0,0,Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.);
	UE_LOG(LogTemp, Display, TEXT("Blacksite V3 native %s meshes=%d lamps=%d promoted=%d floor=%d shots=%d"), *Def.Map.GetLongPackageName(), MeshCount, LightCount, DynamicCount, Survey.Floor.Num(), BlacksiteFrom.Num());
	bZoneReady = true;
	RecallBlacksite();
	if (PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, .65f, FLinearColor::Black, false, false);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("PWRecordOmega")))
	{
		StartOmegaTour();
		return;
	}
	ShowMessage(BlacksiteWing == 0 ? TEXT("BLACKSITE OMEGA  /  01   INTAKE     PgDn: lower lab     Home: recall") : TEXT("BLACKSITE OMEGA  /  02   LOWER LAB     PgUp: intake     Home: recall"), FLinearColor(1.f,.54f,.2f), 10.f);
	GetWorldTimerManager().SetTimer(FractureTimer, this, &APWFractureMode::UpdateBlacksite, .05f, true);
}

void APWFractureMode::RecallBlacksite()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Hero = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Hero) { return; }
	Hero->SetActorLocation(BlacksiteEntry, false, nullptr, ETeleportType::TeleportPhysics);
	Hero->SetActorEnableCollision(true);
	Hero->GetCharacterMovement()->StopMovementImmediately();
	Hero->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	PC->SetControlRotation((BlacksiteAim[0] - BlacksiteFrom[0]).Rotation());
	PC->SetViewTarget(Hero);
}

void APWFractureMode::UpdateBlacksite()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) { return; }
	if (PC->IsInputKeyDown(EKeys::Home) || PC->GetPawn()->GetActorLocation().Z < BlacksiteEntry.Z - 6000.) { RecallBlacksite(); }
	if ((BlacksiteWing == 0 && PC->IsInputKeyDown(EKeys::PageDown)) || (BlacksiteWing == 1 && PC->IsInputKeyDown(EKeys::PageUp)))
	{
		GetWorldTimerManager().ClearTimer(FractureTimer);
		const FString Next = UPWAssetSettings::Get()->Interiors[1 - BlacksiteWing].Map.GetLongPackageName();
		UGameplayStatics::OpenLevel(this, FName(*Next), true, TEXT("game=/Script/ParagonWorld.PWFractureMode"));
	}
}

void APWFractureMode::MoveBlacksiteCamera()
{
	const int32 FramesInMove = bOmegaUHD ? 225 : 150;
	const int32 I = OmegaFrameIndex / FramesInMove;
	const double T = double(OmegaFrameIndex % FramesInMove) / double(FramesInMove - 1);
	const double U = T * T * (3. - 2. * T);
	const FVector Eye = FMath::Lerp(BlacksiteFrom[I], BlacksiteTo[I], U);
	const double Pan = (U - .5) * (I % 2 ? -1. : 1.) * (FVector::Dist(BlacksiteFrom[I], BlacksiteTo[I]) < 70. ? 54. : 13.);
	FRotator Look = (BlacksiteAim[I] - Eye).Rotation();
	Look.Yaw += Pan;
	PostcardCamera->SetActorLocationAndRotation(Eye, Look);
	PostcardCamera->GetCameraComponent()->SetFieldOfView(79.f + 5.f * float(1. - U));
}

