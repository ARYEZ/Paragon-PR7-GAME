#include "Game/PWLazarusMode.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"
#include "HAL/PlatformMisc.h"
#include "UnrealClient.h"
#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

void APWLazarusMode::StartTour()
{
#if PLATFORM_WINDOWS
	FString SessionId;
	FGuid ParsedId;
	if (!bReady || !HasDressing() || !FParse::Value(FCommandLine::Get(), TEXT("PWTourPipe="), SessionId)
		|| !FGuid::ParseExact(SessionId, EGuidFormats::Digits, ParsedId))
	{
		UE_LOG(LogTemp, Error, TEXT("Lazarus capture requires a validated level and a recorder session."));
		FinishTour();
		return;
	}
	APlayerController* TourPC = GetWorld()->GetFirstPlayerController();
	if (!TourPC || !TourPC->GetWorld()->GetGameViewport())
	{
		FinishTour();
		return;
	}
	TourCamera = GetWorld()->SpawnActor<ACameraActor>();
	if (!TourCamera.IsValid()) { FinishTour(); return; }
	const FString PipePath = TEXT("\\\\.\\pipe\\PWLazarus-") + ParsedId.ToString(EGuidFormats::Digits).ToLower();
	PipeHandle = ::CreateFileW(*PipePath, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
	if (PipeHandle == INVALID_HANDLE_VALUE)
	{
		PipeHandle = nullptr;
		UE_LOG(LogTemp, Error, TEXT("Could not connect to the Lazarus video encoder."));
		FinishTour();
		return;
	}
	if (APawn* TourPawn = TourPC->GetPawn()) { TourPawn->SetActorHiddenInGame(true); }
	if (AHUD* TourHud = TourPC->GetHUD()) { TourHud->bShowHUD = false; }
	TourPC->SetIgnoreMoveInput(true);
	TourPC->SetIgnoreLookInput(true);

	FApp::SetFixedDeltaTime(1.0 / 30.0);
	FApp::SetUseFixedTimeStep(true);


	TourPC->SetViewTarget(TourCamera.Get());
	TourPC->GetWorld()->GetGameViewport()->OnScreenshotCaptured().AddUObject(this, &APWLazarusMode::WriteFrame);
	FCoreDelegates::OnBeginFrame.AddUObject(this, &APWLazarusMode::StepTour);
	UE_LOG(LogTemp, Display, TEXT("Lazarus camera connected, warming up."));
#else
	FinishTour();
#endif
}

void APWLazarusMode::StepTour()
{
	if (!PipeHandle) { return; }
	const int32 CaptureLimit = 5400;
	if (FrameIndex >= CaptureLimit || !TourCamera.IsValid())
	{
		FinishTour();
		return;
	}
	if (bWaiting)
	{
		if (++WaitTicks > 120) { UE_LOG(LogTemp, Error, TEXT("Lazarus frame readback timed out.")); FinishTour(); }
		return;
	}
	const auto Point = [](double East, double South, double Z) { return FVector(-South,East,Z) * 100.; };
	struct FView { FVector Start, End, Aim; };
	static const FView Views[] = {
		// Admissions
		{ Point(0, 26, 1.65), Point(0, 20.8, 1.85), Point(0, 12, 3.1) },
		{ Point(5, 22, 1.4), Point(1, 22, 1.6), Point(-3.7, 19, 1.5) },
		// Records
		{ Point(-14, 18, 1.65), Point(-22, 18, 1.8), Point(-29, 18, 1.5) },
		{ Point(-22, 20.4, 2.8), Point(-22, 14, 1.5), Point(-22, 10, 1.7) },
		// Winter Garden
		{ Point(3, 10.7, 1.75), Point(2, 6, 2.6), Point(0, 0, 4.4) },
		{ Point(-5.6, 4, 3.6), Point(-5.6, -4, 5.2), Point(0, 0, 3.3) },
		// Ward B
		{ Point(-22, 10, 1.68), Point(-22, 1, 1.65), Point(-23, -10, 1.7) },
		{ Point(-21, 0, 1.43), Point(-21, -9.6, 1.8), Point(-29, -5, 1.1) },
		// Echo Hall
		{ Point(-29, -16, 1.7), Point(-20, -16, 1.6), Point(-14, -17, 1.7) },
		{ Point(-23, -15, 1.62), Point(-16, -15.8, 1.62), Point(-18, -19.5, 1.48) },
		// Operating Theatre
		{ Point(-8, -15, 1.8), Point(-3, -15.8, 2.6), Point(0, -22, 3.1) },
		{ Point(6, -28, 4.4), Point(-5, -28, 3.6), Point(0, -22, 2.6) },
		// Sleep Lab
		{ Point(16, -17.6, 1.65), Point(25, -17.6, 2.25), Point(24, -21, 2.6) },
		{ Point(22, -22, 2.3), Point(22, -14, 1.63), Point(22, -9, 1.6) },
		// Hydrotherapy
		{ Point(22, -10, 1.55), Point(22, -1.2, 2.15), Point(16.5, -5, 1) },
		{ Point(22, 0, 2.3), Point(22, 10, 1.8), Point(27, 6.7, 0.9) },
		// Boiler House
		{ Point(22, 13, 1.66), Point(22, 19, 1.7), Point(16, 21, 2.4) },
		{ Point(20.8, 18, 2.85), Point(14.4, 18, 1.65), Point(9, 18, 1.9) },
	};
	static_assert(UE_ARRAY_COUNT(Views) * 300 == 5400);
	const FView& Shot = Views[FrameIndex / 300];
	const double U = double(FrameIndex % 300) / 299.;
	const FVector Eye = FMath::Lerp(Shot.Start, Shot.End, U*U*(3.-2.*U));
	TourCamera->SetActorLocationAndRotation(Eye,(Shot.Aim-Eye).Rotation());
	TourCamera->GetCameraComponent()->SetFieldOfView(80.f);
	if (Settle > 0) { --Settle; return; }
	if (FScreenshotRequest::IsScreenshotRequested()) { return; }
	WaitTicks = 0;
	bWaiting = true;
	FScreenshotRequest::RequestScreenshot(TEXT("PWFrame"), false, false, false);
}

void APWLazarusMode::WriteFrame(int32 PixelWidth, int32 PixelHeight, const TArray<FColor>& Pixels)
{
#if PLATFORM_WINDOWS
	if (!bWaiting || !PipeHandle) { return; }
	bWaiting = false;
	const int32 ExpectedX = 3840;
	const int32 ExpectedY = 2160;
	if (PixelWidth != ExpectedX || PixelHeight != ExpectedY || Pixels.Num() != ExpectedX * ExpectedY)
	{
		UE_LOG(LogTemp, Error, TEXT("Expected %dx%d SDR, received %dx%d"), ExpectedX, ExpectedY, PixelWidth, PixelHeight);
		FinishTour();
		return;
	}
	const uint8* Cursor = reinterpret_cast<const uint8*>(Pixels.GetData());
	uint32 RemainingBytes = uint32(Pixels.Num()) * 4u;
	while (RemainingBytes > 0)
	{
		unsigned long ByteCount = 0;
		if (!::WriteFile(PipeHandle, Cursor, RemainingBytes, &ByteCount, nullptr) || ByteCount == 0)
		{
			UE_LOG(LogTemp, Error, TEXT("Lazarus encoder stopped during frame %d"), FrameIndex);
			FinishTour();
			return;
		}
		RemainingBytes -= ByteCount;
		Cursor += ByteCount;
	}
	++FrameIndex;
	if (FrameIndex % 300 == 0)
	{
		Settle = 10;
		UE_LOG(LogTemp, Display, TEXT("Lazarus tour %d / %d"), FrameIndex, 5400);
	}
#endif
}

void APWLazarusMode::CloseStream()
{
	FCoreDelegates::OnBeginFrame.RemoveAll(this);
	if (GetWorld() && GetWorld()->GetGameViewport())
	{
		GetWorld()->GetGameViewport()->OnScreenshotCaptured().RemoveAll(this);
	}
#if PLATFORM_WINDOWS
	if (PipeHandle) { ::CloseHandle(PipeHandle); PipeHandle = nullptr; }
#endif
}

void APWLazarusMode::FinishTour()
{
	CloseStream();
	FPlatformMisc::RequestExit(false);
}

void APWLazarusMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (PipeHandle) { CloseStream(); }
	Super::EndPlay(Reason);
}
