#include "Game/PWZones.h"
#include "Core/PWAssetSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "MoviePlayer.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace PWTravel
{
	// Art keys do not register new travel destinations or change saved IDs.
	struct FCard
	{
		const TCHAR* Id;
		const TCHAR* File;
		const TCHAR* Tip;
	};

	static const FCard Cards[] = {
		{ TEXT("City"), TEXT("T_Zone_City.png"), TEXT("Press M to find your way around the city.") },
		{ TEXT("PW_Meridian"), TEXT("01-Neo-Meridian.png"), TEXT("Press Tab to cycle targets in a crowd.") },
		{ TEXT("PW_Aeternum"), TEXT("02-Aeternum.png"), TEXT("Use R to rest between fights.") },
		{ TEXT("PW_Kemet"), TEXT("03-Kemet.png"), TEXT("Press L to review your current mission.") },
		{ TEXT("PW_Vespera"), TEXT("04-Vespera.png"), TEXT("Switch travel powers with T. Use F to activate one.") },
		{ TEXT("PW_Xenolith"), TEXT("05-Xenolith.png"), TEXT("Watch your endurance while flying.") },
		{ TEXT("PW_Avalon"), TEXT("06-Avalon.png"), TEXT("Press G to toggle auto-attack on your target.") },
		{ TEXT("PW_Shinrai"), TEXT("07-Shinrai.png"), TEXT("Use Shift to toggle sprint.") },
		{ TEXT("PW_Frostfall"), TEXT("08-Frostfall.png"), TEXT("While flying, hold Space to climb or C to descend.") },
		{ TEXT("PW_Atlantis"), TEXT("09-New-Atlantis.png"), TEXT("Press H to review your controls.") },
		{ TEXT("PW_Fracture"), TEXT("10-The-Fracture.png"), TEXT("Use Y to switch power trays.") },
		{ TEXT("Junction"), TEXT("T_Zone_KestrelJunction.png"), TEXT("Press E near the stationmaster to speak to her.") },
	};

	static const FCard* Lookup(FName Id)
	{
		for (const FCard& Card : Cards)
		{
			if (Id == FName(Card.Id)) { return &Card; }
		}
		return nullptr;
	}

	static const TCHAR* General[] = {
		TEXT("Press H to see the controls."),
		TEXT("Open your mission journal with L."),
		TEXT("Press Y to switch between power trays."),
		TEXT("Use Tab to cycle through nearby targets."),
		TEXT("Press F7 to toggle comic ink."),
		TEXT("Press N to manage enhancements.")
	};

	// Only immutable text, a brush and a real-time clock are used during blocking travel.
	struct FPresentation
	{
		UTexture2D* Texture;
		FString Title;
		const TCHAR* Hint;
		uint32 Sequence;
		double Start;
	};

	class SPWTravelCard : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPWTravelCard) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, const FPresentation& Data, bool bFade)
		{
			UTexture2D* Texture = Data.Texture;
			const TCHAR* Hint = Data.Hint;
			const uint32 Sequence = Data.Sequence;
			Started = Data.Start;
			bFadeIn = bFade;
			SetVisibility(EVisibility::HitTestInvisible);
			SetRenderOpacity(bFade ? 0.01f : 1.f);
			const FLinearColor Pearl = FLinearColor::FromSRGBColor(FColor(232,232,234));
			const FLinearColor Orange = FLinearColor::FromSRGBColor(FColor(255,122,26));
			TSharedPtr<SWidget> Picture;
			if (Texture)
			{
				Art.DrawAs = ESlateBrushDrawType::Image;
				Art.SetResourceObject(Texture);
				Art.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
				Picture = SNew(SImage).Image(&Art);
			}
			else
			{
				Picture = SNew(STextBlock).Text(FText::FromString(Data.Title))
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 40)).ColorAndOpacity(Pearl);
			}

			// Change the opening tip on repeat trips, then cycle while waiting for the ground.
			constexpr int32 Count = UE_ARRAY_COUNT(General);
			if (Hint && Sequence % 2 == 0) { Tips.Add(FText::FromString(Hint)); }
			for (int32 I = 0; I < Count; ++I)
			{
				Tips.Add(FText::FromString(General[(Sequence/2 + I) % Count]));
			}
			if (Hint && Sequence % 2 != 0) { Tips.Add(FText::FromString(Hint)); }

			ChildSlot
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor::FromSRGBColor(FColor(6,4,7)))
				.Padding(0.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().FillHeight(1.f)
					[
						SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
						.StretchDirection(Texture ? EStretchDirection::Both : EStretchDirection::DownOnly)
						.HAlign(HAlign_Center).VAlign(VAlign_Center)
						[ Picture.ToSharedRef() ]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(22.f, 10.f, 22.f, 14.f)
					[
						SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly)
						.HAlign(HAlign_Center).VAlign(VAlign_Center)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[ SNew(SThrobber).NumPieces(5).Period(0.9f) ]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16.f,0.f,24.f,0.f)
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("TRAVELLING")))
								.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14)).ColorAndOpacity(Orange)
							]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
							[
								SNew(STextBlock).Text(this, &SPWTravelCard::CurrentTip)
								.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).ColorAndOpacity(Pearl)
							]
						]
					]
				]
			];
		}

		virtual void Tick(const FGeometry& Geometry, const double Now, const float Delta) override
		{
			SCompoundWidget::Tick(Geometry, Now, Delta);
			if (bFadeIn)
			{
				const float Alpha = FMath::Clamp(float((FPlatformTime::Seconds()-Started)/0.45),0.f,1.f);
				SetRenderOpacity(Alpha);
				bFadeIn = Alpha < 1.f;
			}
		}

	private:
		FText CurrentTip() const
		{
			const int32 Index = FMath::Max(0, int32((FPlatformTime::Seconds()-Started)/6.0));
			return Tips[Index % Tips.Num()];
		}

		FSlateBrush Art;
		TArray<FText> Tips;
		double Started = 0.;
		bool bFadeIn = false;
	};
}

UTexture2D* UPWZoneSubsystem::LoadTravelArt(FName Destination)
{
	const auto* Ref = UPWAssetSettings::Get()->ZoneTravelArt.Find(Destination);
	if (Ref && !Ref->IsNull() && FPackageName::DoesPackageExist(Ref->ToSoftObjectPath().GetLongPackageName()))
	{
		if (UTexture2D* Texture = Ref->LoadSynchronous()) { return Texture; }
	}
	const PWTravel::FCard* Card = PWTravel::Lookup(Destination);
	if (!Card) { return nullptr; }
	const FString Path = FPaths::ProjectContentDir() / TEXT("PW/UI/LoadingScreens/PNG") / Card->File;
	TArray<uint8> Bytes;
	if (FPaths::FileExists(Path) && FFileHelper::LoadFileToArray(Bytes, *Path) && Bytes.Num() > 0)
	{
		return FImageUtils::ImportBufferAsTexture2D(TArrayView64<const uint8>(Bytes.GetData(), Bytes.Num()));
	}
	return nullptr;
}

void UPWZoneSubsystem::ShowTravelScreen(FName Destination, bool bOpeningMap)
{
	UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	if (!Viewport || !FSlateApplication::IsInitialized() || IsRunningDedicatedServer()) { return; }
	// A world change may detach viewport widgets. Reattach on arrival without resetting the tip clock.
	if (TravelScreen.IsValid())
	{
		Viewport->RemoveViewportWidgetContent(TravelScreen.ToSharedRef());
		TravelScreen.Reset();
	}
	if (bOpeningMap || TravelScreenZone != Destination)
	{
		TravelTexture = LoadTravelArt(Destination);
		TravelScreenZone = Destination;
		TravelScreenStart = FPlatformTime::Seconds();
		++TipSequence;
		UE_LOG(LogTemp, Display, TEXT("Zone card %s: %s"), *Destination.ToString(), TravelTexture ? TEXT("art") : TEXT("text fallback"));
	}
	const FPWZoneDef* Def = Find(Destination);
	const FString Title = Def ? Def->DisplayName : Destination.ToString();
	const PWTravel::FCard* Card = PWTravel::Lookup(Destination);
	const TCHAR* Hint = Card ? Card->Tip : nullptr;
	const PWTravel::FPresentation Presentation{ TravelTexture.Get(), Title, Hint, TipSequence-1, TravelScreenStart };
	TravelScreen = SNew(PWTravel::SPWTravelCard, Presentation, bOpeningMap);
	Viewport->AddViewportWidgetContent(TravelScreen.ToSharedRef(), 10000);

	// Only the map load is owned by MoviePlayer. Never wait for a world timer on the loading thread.
	if (bOpeningMap && GetWorld() && GetWorld()->WorldType == EWorldType::Game && IsMoviePlayerEnabled())
	{
		if (IGameMoviePlayer* Player = GetMoviePlayer())
		{
			FLoadingScreenAttributes Screen;
			Screen.bAutoCompleteWhenLoadingCompletes = true;
			Screen.bWaitForManualStop = false;
			Screen.bMoviesAreSkippable = false;
			Screen.WidgetLoadingScreen = SNew(PWTravel::SPWTravelCard, Presentation, false);
			Player->SetupLoadingScreen(Screen);
		}
	}
}

void UPWZoneSubsystem::HideTravelScreen()
{
	if (TravelScreen.IsValid())
	{
		if (UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient())
		{
			Viewport->RemoveViewportWidgetContent(TravelScreen.ToSharedRef());
		}
		TravelScreen.Reset();
	}
	TravelTexture = nullptr;
	TravelScreenZone = NAME_None;
}

void UPWZoneSubsystem::Deinitialize()
{
	HideTravelScreen();
	Super::Deinitialize();
}

bool UPWZoneSubsystem::CheckTravelArt(bool bRequireImages)
{
	TSet<FName> Keys;
	TSet<FString> Paths;
	for (const PWTravel::FCard& Card : PWTravel::Cards)
	{
		const FName Id(Card.Id);
		const auto* Ref = UPWAssetSettings::Get()->ZoneTravelArt.Find(Id);
		if (!Ref || Ref->IsNull() || !*Card.Tip) { return false; }
		Keys.Add(Id);
		Paths.Add(Ref->ToSoftObjectPath().ToString());
		if (bRequireImages)
		{
			const UTexture2D* Image = LoadTravelArt(Id);
			if (!Image || Image->GetSizeX()!=2160 || Image->GetSizeY()!=1080)
			{
				UE_LOG(LogTemp, Warning, TEXT("Missing or unexpected zone image size: %s"), Card.Id);
				return false;
			}
		}
	}
	return Keys.Num()==12 && Paths.Num()==12 && !PWTravel::Lookup(FName(TEXT("ProbeAbsent")));
}
