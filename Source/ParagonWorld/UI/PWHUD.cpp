#include "UI/PWHUD.h"
#include "Actors/PWArchive.h"
#include "Actors/PWCityLife.h"
#include "Actors/PWZoneBuilder.h"
#include "Actors/PWHostage.h"
#include "GAS/PWPlayerPowers.h"
#include "AI/PWEnemyAIController.h"
#include "Actors/PWMissionObject.h"
#include "Actors/PWMissionDoor.h"
#include "Actors/PWExplorationMarker.h"
#include "Actors/PWPlaque.h"
#include "Actors/PWStoryStage.h"
#include "Game/PWFieldFiles.h"
#include "Game/PWMastery.h"
#include "Characters/PWAllyCharacter.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWContactNPC.h"
#include "Game/PWGameMode.h"
#include "Game/PWZones.h"
#include "Game/PWPlayerState.h"
#include "GAS/PWGameplayAbility.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "Fonts/FontMeasure.h"
#include "EngineFontServices.h"
#include "Misc/Paths.h"
#include "Core/PWAssetSettings.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "UI/PWHUDArt.h"
#include "Actors/PWCityLook.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"

namespace
{
	// --- PR7 family look (general UI only) ---------------------------------------------------------
	// Onyx blacks and greys, pearl text, and accents from the family's pink -> red -> orange range.
	// Values are the OBSIDIAN finish used by the other PR7 apps. Colours that carry meaning (health,
	// endurance, threat, factions, status effects) are NOT part of this and keep their own values.
	FLinearColor PR7Hex(uint32 RGB, float Alpha = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor((RGB >> 16) & 0xFF, (RGB >> 8) & 0xFF, RGB & 0xFF));
		C.A = Alpha;
		return C;
	}
	const FLinearColor PR7Accent = PR7Hex(0xF4353A);     // titles, frames, labels
	const FLinearColor PR7Orange = PR7Hex(0xFF7A1A);     // secondary accent
	const FLinearColor PR7Edge = PR7Hex(0x27222A);       // quiet panel edges
	const FLinearColor PR7Pearl = PR7Hex(0xE8E8EA);      // body text
	const FLinearColor PR7Dim = PR7Hex(0x8A8A92);        // secondary text
	/** Background of a full screen (info, map, journal...). */
	FLinearColor PR7Screen(float Alpha) { return PR7Hex(0x060407, Alpha); }
	const FLinearColor PanelColor = PR7Hex(0x0C0A0D, 0.8f); // small HUD panels
	const FLinearColor InkBlack(0.f, 0.f, 0.f, 1.f);          // comic outlines
	const FLinearColor PR7Onyx = PR7Hex(0x0C0A0D);           // text on pearl caption boxes
	float InkHash(int32 I, int32 Seed) { return FMath::Frac(FMath::Sin(I * 12.9898f + Seed * 78.233f) * 43758.5453f); }
	const FLinearColor HealthColor(0.15f, 0.8f, 0.25f);
	const FLinearColor EnduranceColor(0.2f, 0.45f, 1.f);
	const FLinearColor XPColor(0.85f, 0.7f, 0.15f);
	const FLinearColor EnemyHealthColor(0.85f, 0.15f, 0.15f);
}

// ---------------------------------------------------------------------------
// Lettering
// ---------------------------------------------------------------------------

FSlateFontInfo APWHUD::MakeFont(EPWFace Face, float Scale, float& OutDrawScale) const
{
	static const FName Names[] = { TEXT("Text"), TEXT("Text"), TEXT("Text"), TEXT("Head"), TEXT("Head") };
	static const float Sizes[] = { 9.2f, 10.8f, 14.f, 11.8f, 15.5f };
	if (!Letters)
	{
		const FString Folder = FPaths::EngineContentDir() / TEXT("Slate/Fonts/");
		const FString Text = Folder + TEXT("Roboto-Medium.ttf"), Head = Folder + TEXT("Roboto-BoldCondensed.ttf");
		if (FPaths::FileExists(Text) && FPaths::FileExists(Head))
		{
			// (The canvas only draws letters that belong to a font object.)
			Letters = NewObject<UFont>(const_cast<APWHUD*>(this), NAME_None, RF_Transient);
			Letters->FontCacheType = EFontCacheType::Runtime;
			FTypeface& Faces = Letters->GetMutableInternalCompositeFont().DefaultTypeface;
			Faces.AppendFont(TEXT("Text"), Text, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			Faces.AppendFont(TEXT("Head"), Head, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		}
	}
	// The letters are made at the size they have on the real screen and drawn back through the HUD's scale.
	const int32 i = static_cast<int32>(Face);
	const float Wanted = Sizes[i] * Scale * HudScale;
	// Text that grows and shrinks (damage numbers) uses a few sizes only, or every frame would make new letters.
	const bool bPlain = FMath::IsNearlyEqual(Scale, 1.f);
	const float Made = bPlain ? FMath::RoundToFloat(Wanted * 4.f) / 4.f : FMath::Max(8.f, FMath::RoundToFloat(Wanted / 4.f) * 4.f);
	OutDrawScale = bPlain ? 1.f / HudScale : Wanted / (Made * HudScale);
	// Without the files, the engine's own outline font: the same family, in its nearest weights.
	return Letters ? FSlateFontInfo(Letters.Get(), Made, Names[i]) : FSlateFontInfo(LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")), Made, i >= 3 ? TEXT("Bold") : TEXT("Regular"));
}

void APWHUD::GetTextSize(const FString& Text, float& OutW, float& OutH, EPWFace Font, float Scale) const
{
	float Draw = 1.f;
	const FSlateFontInfo Info = MakeFont(Font, Scale, Draw);
	OutW = OutH = 0.f;
	if (const TSharedPtr<FSlateFontMeasure> Measure = FEngineFontServices::Get().GetFontMeasure())
	{
		const FVector2D Size(Measure->Measure(Text, Info));
		OutW = Size.X * Draw;
		OutH = Size.Y * Draw;
	}
}

void APWHUD::DrawText(const FString& Text, const FLinearColor& Color, float X, float Y, EPWFace Font, float Scale)
{
	if (!Canvas || Text.IsEmpty() || Color.A <= 0.f)
	{
		return;
	}
	float Draw = 1.f;
	const FSlateFontInfo Info = MakeFont(Font, Scale, Draw);
	// On whole pixels of the real screen, or the letters turn soft.
	const FVector2D At(FMath::RoundToFloat(X * HudScale) / HudScale, FMath::RoundToFloat(Y * HudScale) / HudScale);
	FCanvasTextItem Item(At, FText::FromString(Text), Info, Color);
	Item.Scale = FVector2D(Draw, Draw);
	if (Color.GetLuminance() > 0.15f)
	{
		const float Pixel = FMath::Max(1.f, FMath::RoundToFloat(HudScale)) / HudScale;
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.75f * Color.A), FVector2D(Pixel, Pixel));
	}
	Canvas->DrawItem(Item);
}

float APWHUD::PickHudScale(float ViewW, float ViewH, float Size)
{
	// Laid out for 1280x720. Smaller windows get all of it, smaller; larger ones a larger display, but not by the
	// full amount, so there is more street to see on a big screen.
	const float Fit = FMath::Min(ViewW / 1280.f, ViewH / 720.f);
	const float Wanted = (Fit <= 1.f ? Fit : 1.f + (Fit - 1.f) * 0.8f) * FMath::Clamp(Size, 0.6f, 2.f);
	return FMath::Clamp(FMath::Min(Wanted, Fit), 0.4f, 6.f);
}

void APWHUD::DrawHUD()
{
	Super::DrawHUD();
	bComic = IsComic();
	if (!Canvas)
	{
		return;
	}

	// Laid out for at least 1280x720, and drawn through a scale transform as if the canvas had that size.
	const float RealClipX = Canvas->ClipX, RealClipY = Canvas->ClipY;
	HudScale = PickHudScale(RealClipX, RealClipY, UPWAssetSettings::Get()->Feel.HudSize);
	const bool bScaled = !FMath::IsNearlyEqual(HudScale, 1.f, 0.001f) && Canvas->Canvas != nullptr;
	if (bScaled)
	{
		Canvas->Canvas->PushAbsoluteTransform(FScaleMatrix(FVector(HudScale, HudScale, 1.f)));
		Canvas->ClipX = RealClipX / HudScale;
		Canvas->ClipY = RealClipY / HudScale;
	}
	else
	{
		HudScale = 1.f;
	}

	APlayerController* PC = GetOwningPlayerController();
	const APWPlayerState* PS = PC ? PC->GetPlayerState<APWPlayerState>() : nullptr;
	const APWPlayerCharacter* Hero = Cast<APWPlayerCharacter>(GetOwningPawn());
	const APWGameMode* GM = GetWorld()->GetAuthGameMode<APWGameMode>();

	if (Hero && Hero->IsTalking())
	{
		// A conversation has the screen to itself.
		DrawTalk(Hero);
		if (bScaled)
		{
			Canvas->Canvas->PopTransform();
			Canvas->ClipX = RealClipX;
			Canvas->ClipY = RealClipY;
		}
		return;
	}
	if (Hero)
	{
		DrawImpactFrame();
		DrawDamageFlash();
		DrawPlaceCard();
		DrawNameplates(Hero);
		DrawFloatingText(RenderDelta);
		if (!Hero->IsDead())
		{
			DrawCrosshair(Hero->GetAimedEnemy() != nullptr);
		}
		// An open screen has the middle to itself; what matters in a fight (health, powers, radar) stays.
		const bool bScreen = Hero->IsEnhanceScreenOpen() || Hero->IsInfoScreenOpen() || Hero->IsMapOpen() || Hero->IsJournalOpen() || bShowHelp;
		if (!bScreen) { DrawTargetWindow(Hero); }
		DrawVitals(Hero, PS);
		DrawHotbar(Hero, PS);
		DrawInspirations(PS);
		if (!bScreen) { DrawCombatLog(); }
		DrawRadar(Hero, GM);
		DrawInteractPrompt(Hero, GM);
		if (GM) { DrawStory(Hero, GM); }
		if (GM) { DrawArc(Hero, GM); }
		if (GM && GM->GetReading().bOpen) { DrawReading(GM); }
		else if (const APWPlaque* Near = GM && !GM->IsHeroInside() ? GM->FindPlaqueInReach(Hero) : nullptr)
		{
			DrawPrompt(Near->IsDesk() ? TEXT("[E] Ask at the recovery desk") : TEXT("[E] Read plaque"), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, PR7Orange);
		}
	}
	if (GM)
	{
		DrawMission(Hero, GM);
	}
	if (Hero && PS && Hero->IsEnhanceScreenOpen())
	{
		DrawEnhancements(Hero, PS);
	}
	else if (Hero && PS && Hero->IsInfoScreenOpen())
	{
		DrawInfo(Hero, PS);
	}
	else if (Hero && PS && Hero->IsCreateScreenOpen())
	{
		DrawCreate(PS);
	}
	else if (Hero && GM && Hero->IsMapOpen())
	{
		DrawMap(Hero, GM, PS);
	}
	else if (Hero && GM && PS && Hero->IsJournalOpen())
	{
		if (Hero->GetJournalPage() >= 3) { DrawFiles(PS, Hero->GetJournalPage() == 4); }
		else if (Hero->GetJournalPage() == 2) { DrawCase(GM); }
		else if (Hero->GetJournalPage() == 1) { DrawMastery(GM, PS); }
		else { DrawJournal(GM, PS); }
	}
	else if (PS)
	{
		DrawPowerChoice(PS);
		if (Hero)
		{
			DrawTip(Hero);
		}
	}
	if (GM)
	{
		// After the screens, so a "press again to confirm" line is never hidden under one.
		const bool bScreenOpen = Hero && (Hero->IsEnhanceScreenOpen() || Hero->IsInfoScreenOpen() || Hero->IsMapOpen() || Hero->IsJournalOpen());
		DrawMessages(GM, bScreenOpen);
	}
	if (bShowIconSheet)
	{
		DrawIconSheet();
	}
	if (bShowHelp)
	{
		DrawHelp();
	}
	else
	{
		DrawKeyed(TEXT("[H] Controls"), 24.f, Canvas->ClipY - 28.f, PR7Hex(0xE8E8EA, 0.8f), SmallFont());
	}
	if (GM)
	{
		// Over everything: the card that hides a change of zone until the hero stands on solid ground.
		FString Where;
		const float Cover = GM->GetTravelCover(Where);
		if (Cover > 0.f)
		{
			const float Mid = Canvas->ClipX * 0.5f, Y = Canvas->ClipY * 0.42f;
			float TW = 0.f, TH = 0.f;
			GetTextSize(Where, TW, TH, EPWFace::Title, 1.6f);
			DrawRect(PR7Screen(Cover), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
			UPWZoneSubsystem* Zones = UPWZoneSubsystem::Get(this);
			if (UTexture2D* Art = Zones ? Zones->GetZoneArt(GM->GetTravelZone()) : nullptr)
			{
				// The zone's own picture, whole and as wide as the screen (its name is painted in its corner).
				const float Wide = Canvas->ClipX, Tall = Wide * Art->GetSizeY() / FMath::Max(1, Art->GetSizeX());
				const float Top = (Canvas->ClipY - Tall) * 0.5f;
				DrawTexture(Art, 0.f, Top, Wide, Tall, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, Cover), BLEND_Translucent);
				DrawText(FString(TEXT("Travelling")), PR7Hex(0xFF7A1A, Cover), 28.f, FMath::Max(8.f, Top - 30.f), EPWFace::Medium, 1.f);
			}
			else
			{
			DrawRect(PR7Hex(0xF4353A, Cover), Mid - FMath::Max(TW * 0.5f + 40.f, 180.f), Y - 6.f, FMath::Max(TW + 80.f, 360.f), 2.f);
			DrawTextCentered(Where, Mid, Y, PR7Hex(0xE8E8EA, Cover), 1.6f, EPWFace::Title);
			DrawTextCentered(TEXT("Travelling"), Mid, Y + TH + 6.f, PR7Hex(0xFF7A1A, Cover), 1.f, EPWFace::Medium);
			}
		}
	}

	if (bScaled)
	{
		Canvas->Canvas->PopTransform();
		Canvas->ClipX = RealClipX;
		Canvas->ClipY = RealClipY;
	}
}

// ---------------------------------------------------------------------------
// Primitives
// ---------------------------------------------------------------------------

bool APWHUD::bShowIconSheet = false;

UTexture2D* APWHUD::GetIcon(const FString& Glyph, const FLinearColor& Color, float DrawSize)
{
	const int32 Pixels = DrawSize * HudScale > 48.f ? 128 : 64;
	const FString Key = FString::Printf(TEXT("%s#%s@%d"), *Glyph, *Color.ToFColor(true).ToHex(), Pixels);
	if (const TObjectPtr<UTexture2D>* Found = ArtCache.Find(Key)) { return *Found; }
	return ArtCache.Add(Key, PWHUDArt::MakeIcon(Glyph, Color, Pixels));
}

UTexture2D* APWHUD::GetFrameArt()
{
	if (const TObjectPtr<UTexture2D>* Found = ArtCache.Find(TEXT("frame"))) { return *Found; }
	return ArtCache.Add(TEXT("frame"), PWHUDArt::MakeFrame(160));
}

UTexture2D* APWHUD::GetBarArt()
{
	if (const TObjectPtr<UTexture2D>* Found = ArtCache.Find(TEXT("bar"))) { return *Found; }
	return ArtCache.Add(TEXT("bar"), PWHUDArt::MakeBarFill());
}

void APWHUD::DrawIcon(const FString& Glyph, const FLinearColor& Color, float X, float Y, float Size, const FLinearColor& Tint)
{
	if (UTexture2D* Icon = GetIcon(Glyph, Color, Size))
	{
		DrawTexture(Icon, X, Y, Size, Size, 0.f, 0.f, 1.f, 1.f, Tint);
	}
	else
	{
		DrawRect(Color * 0.55f, X, Y, Size, Size);
	}
}

void APWHUD::DrawIconFrame(float X, float Y, float Size, const FLinearColor& Color)
{
	if (UTexture2D* Frame = GetFrameArt())
	{
		// The frame picture keeps a margin for its glow: the button is the middle 0.8 of it.
		const float Big = Size / 0.8f;
		DrawTexture(Frame, X - (Big - Size) * 0.5f, Y - (Big - Size) * 0.5f, Big, Big, 0.f, 0.f, 1.f, 1.f, Color);
	}
	else
	{
		DrawFrame(X, Y, Size, Size, Color, 2.f);
	}
}

void APWHUD::DrawIconSheet()
{
	static const FLinearColor Colors[] = { FLinearColor(0.7f, 0.3f, 1.f), FLinearColor(0.3f, 0.6f, 1.f), FLinearColor(1.f, 0.8f, 0.3f), FLinearColor(1.f, 0.4f, 0.15f), FLinearColor(0.3f, 1.f, 0.4f), FLinearColor(1.f, 0.4f, 0.8f), FLinearColor(0.3f, 0.9f, 0.9f) };
	const TArray<FString> Names = PWHUDArt::GetGlyphNames();
	const int32 Columns = 9;
	const float Size = 84.f, GapX = 48.f, GapY = 34.f;
	const float W = Columns * (Size + GapX), X0 = (Canvas->ClipX - W) * 0.5f + GapX * 0.5f;
	DrawRect(PR7Screen(0.96f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		const float X = X0 + (i % Columns) * (Size + GapX), Y = 40.f + (i / Columns) * (Size + GapY);
		DrawIcon(Names[i], Colors[i % UE_ARRAY_COUNT(Colors)], X, Y, Size);
		DrawTextCentered(Names[i], X + Size * 0.5f, Y + Size + 3.f, PR7Pearl, 1.f, SmallFont());
	}
	// The same button in every state, and at the small sizes the trays use.
	const float Y = 40.f + ((Names.Num() + Columns - 1) / Columns) * (Size + GapY) + 10.f;
	DrawIcon(TEXT("Bolt"), Colors[0], X0, Y, 64.f);
	DrawIcon(TEXT("Bolt"), Colors[0], X0 + 90.f, Y, 64.f);
	DrawIconFrame(X0 + 90.f, Y, 64.f, PR7Accent);
	DrawIcon(TEXT("Bolt"), Colors[0], X0 + 180.f, Y, 64.f, FLinearColor(0.75f, 0.25f, 0.25f));
	DrawIcon(TEXT("Bolt"), Colors[0], X0 + 270.f, Y, 44.f);
	DrawIcon(TEXT("Second Wind"), FLinearColor(0.3f, 0.9f, 0.35f), X0 + 340.f, Y, 34.f);
	DrawIcon(TEXT("Surge"), FLinearColor(1.f, 0.35f, 0.25f), X0 + 384.f, Y, 34.f);
	DrawBar(X0 + 450.f, Y, 320.f, 22.f, 0.7f, HealthColor, TEXT("Health 140 / 200"));
	DrawBar(X0 + 450.f, Y + 26.f, 320.f, 22.f, 0.45f, EnduranceColor, TEXT("Endurance 45 / 100"));
	DrawBar(X0 + 450.f, Y + 52.f, 320.f, 14.f, 0.3f, XPColor, TEXT("XP 30 / 100"));
}

void APWHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill, const FString& Label, const FString& Value, float Ghost)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.85f), X, Y, W, H);
	// The empty part keeps a faint trace of the bar's colour, so its full length reads at a glance.
	const float In = 1.f, Full = W - In * 2.f;
	DrawRect(FLinearColor(Fill.R * 0.12f, Fill.G * 0.12f, Fill.B * 0.12f, 0.9f), X + In, Y + In, Full, H - In * 2.f);
	const float FillW = Full * FMath::Clamp(Fraction, 0.f, 1.f);
	const float GhostW = Full * FMath::Clamp(Ghost, 0.f, 1.f) - FillW;
	if (GhostW > 0.5f) { DrawRect(FLinearColor(1.f, 0.85f, 0.75f, 0.75f), X + In + FillW, Y + In, GhostW, H - In * 2.f); }
	if (FillW > 0.f)
	{
		if (UTexture2D* Art = GetBarArt()) { DrawTexture(Art, X + In, Y + In, FillW, H - In * 2.f, 0.f, 0.f, 1.f, 1.f, Fill); }
		else { DrawRect(Fill, X + In, Y + In, FillW, H - In * 2.f); }
		if (FillW > 2.f && Fraction < 0.995f) { DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.6f), X + In + FillW - 1.5f, Y + In, 1.5f, H - In * 2.f); }
	}
	float TW = 0.f, TH = 0.f;
	GetTextSize(TEXT("0"), TW, TH, HeadFont());
	const float TextY = Y + (H - TH) * 0.5f;
	DrawText(Label, FLinearColor::White, X + 7.f, TextY, HeadFont());
	if (!Value.IsEmpty())
	{
		GetTextSize(Value, TW, TH, HeadFont());
		DrawText(Value, FLinearColor::White, X + W - 7.f - TW, TextY, HeadFont());
	}
}

UTexture2D* APWHUD::GetShape(const TCHAR* Name)
{
	if (const TObjectPtr<UTexture2D>* Found = ArtCache.Find(Name)) { return *Found; }
	const FString Which(Name);
	return ArtCache.Add(Which, Which.StartsWith(TEXT("panel")) ? PWHUDArt::MakePanel(Which.EndsWith(TEXT("edge"))) : PWHUDArt::MakeDisc(Which == TEXT("ring")));
}

void APWHUD::DrawRounded(float X, float Y, float W, float H, const FLinearColor& Color, bool bEdge, float Corner)
{
	UTexture2D* Art = GetShape(bEdge ? TEXT("panel edge") : TEXT("panel"));
	if (!Art) { DrawRect(Color, X, Y, W, H); return; }
	Corner = FMath::Min3(Corner, W * 0.5f, H * 0.5f);
	const float XS[] = { X, X + Corner, X + W - Corner, X + W }, YS[] = { Y, Y + Corner, Y + H - Corner, Y + H };
	for (int32 j = 0; j < 3; ++j)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const float PW = XS[i + 1] - XS[i], PH = YS[j + 1] - YS[j];
			if (PW > 0.01f && PH > 0.01f && !(bEdge && i == 1 && j == 1)) { DrawTexture(Art, XS[i], YS[j], PW, PH, i / 3.f, j / 3.f, 1.f / 3.f, 1.f / 3.f, Color); }
		}
	}
}

void APWHUD::DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color, bool bRing)
{
	if (UTexture2D* Art = GetShape(bRing ? TEXT("ring") : TEXT("disc"))) { DrawTexture(Art, Center.X - Radius, Center.Y - Radius, Radius * 2.f, Radius * 2.f, 0.f, 0.f, 1.f, 1.f, Color); }
}

void APWHUD::DrawDiamond(const FVector2D& Center, float Radius, const FLinearColor& Color)
{
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const float R = Pass == 0 ? Radius + 2.f : Radius;
		const FLinearColor C = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.8f * Color.A) : Color;
		DrawTriangle(Center + FVector2D(0.f, -R), Center + FVector2D(R, 0.f), Center + FVector2D(-R, 0.f), C);
		DrawTriangle(Center + FVector2D(0.f, R), Center + FVector2D(-R, 0.f), Center + FVector2D(R, 0.f), C);
	}
}

float APWHUD::DrawKeyed(const FString& Text, float X, float Y, const FLinearColor& Color, EPWFace Font, bool bDraw)
{
	const float Start = X;
	float TW = 0.f, TH = 0.f;
	FString Rest = Text;
	while (!Rest.IsEmpty())
	{
		int32 Open = INDEX_NONE, Close = INDEX_NONE;
		if (Rest.FindChar(TEXT('['), Open)) { Close = Rest.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Open); }
		const FString Plain = Close == INDEX_NONE ? Rest : Rest.Left(Open);
		if (!Plain.IsEmpty())
		{
			GetTextSize(Plain, TW, TH, Font);
			if (bDraw) { DrawText(Plain, Color, X, Y, Font); }
			X += TW;
		}
		if (Close == INDEX_NONE) { break; }
		const FString Key = Rest.Mid(Open + 1, Close - Open - 1);
		GetTextSize(Key, TW, TH, Font);
		const float CapW = FMath::Max(TW + 10.f, TH + 2.f);
		if (bDraw)
		{
			DrawRounded(X, Y - 1.f, CapW, TH + 3.f, PR7Hex(0x2B2530, 0.95f * Color.A), false, 4.f);
			DrawRounded(X, Y - 1.f, CapW, TH + 3.f, PR7Hex(0x8A8A92, 0.9f * Color.A), true, 4.f);
			DrawText(Key, PR7Hex(0xE8E8EA, Color.A), X + (CapW - TW) * 0.5f, Y, Font);
		}
		X += CapW + 2.f;
		Rest = Rest.Mid(Close + 1);
	}
	return X - Start;
}

void APWHUD::DrawKeyedCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, EPWFace Font)
{
	DrawKeyed(Text, CenterX - DrawKeyed(Text, 0.f, 0.f, Color, Font, false) * 0.5f, Y, Color, Font);
}

void APWHUD::DrawPrompt(const FString& Text, float CenterX, float Y, const FLinearColor& Color)
{
	const float W = DrawKeyed(Text, 0.f, 0.f, Color, MediumFont(), false) + 28.f;
	DrawPanel(CenterX - W * 0.5f, Y - 8.f, W, 34.f);
	DrawKeyedCentered(Text, CenterX, Y, Color, MediumFont());
}

void APWHUD::DrawScreen(float X, float Y, float W, float H, const FString& Title)
{
	DrawRounded(X - 5.f, Y - 5.f, W + 10.f, H + 10.f, FLinearColor(0.f, 0.f, 0.f, 0.28f), false, 12.f);
	DrawRounded(X, Y, W, H, PR7Screen(0.95f), false, 9.f);
	DrawRounded(X, Y, W, H, bComic ? InkBlack : PR7Hex(0x4A414F, 0.95f), true, 9.f);
	DrawTextCentered(Title.ToUpper(), X + W * 0.5f, Y + 7.f, PR7Pearl, 1.f, EPWFace::Title);
	// The family's red running out into orange, under the title.
	const float Line = FMath::Min(W - 40.f, 260.f);
	DrawRect(PR7Accent, X + (W - Line) * 0.5f, Y + 32.f, Line * 0.5f, 2.f);
	DrawRect(PR7Orange, X + W * 0.5f, Y + 32.f, Line * 0.5f, 2.f);
}

float APWHUD::Trail(FName Bar, const UObject* Whose, float Fraction)
{
	FTrail& T = Trails.FindOrAdd(Bar);
	if (T.Whose.Get() != Whose || Fraction > T.Value) { T.Whose = Whose; T.Value = Fraction; }
	else { T.Value = FMath::Max(Fraction, T.Value - RenderDelta * FMath::Max(0.18f, (T.Value - Fraction) * 1.6f)); }
	return T.Value;
}

void APWHUD::DrawTextCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale, EPWFace Font)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, Color, CenterX - W * 0.5f, Y, Font, Scale);
}

void APWHUD::DrawFrame(float X, float Y, float W, float H, const FLinearColor& Color, float T)
{
	DrawRect(Color, X, Y, W, T);
	DrawRect(Color, X, Y + H - T, W, T);
	DrawRect(Color, X, Y, T, H);
	DrawRect(Color, X + W - T, Y, T, H);
}

// ---------------------------------------------------------------------------
// Sections
// ---------------------------------------------------------------------------

void APWHUD::DrawVitals(const APWPlayerCharacter* Hero, const APWPlayerState* PS)
{
	const float X = 24.f, W = 320.f;
	float Y = 22.f;
	DrawPanel(X - 10.f, Y - 8.f, W + 20.f, 108.f);

	const int32 Level = PS ? PS->GetHeroLevel() : 1;
	DrawText(PS ? PS->GetTitledName(Hero->GetCharacterName().ToString()) : Hero->GetCharacterName().ToString(), FLinearColor::White, X, Y, HeadFont());
	float TW = 0.f, TH = 0.f;
	const FString LevelText = FString::Printf(TEXT("LEVEL %d"), Level);
	GetTextSize(LevelText, TW, TH, HeadFont());
	DrawText(LevelText, PR7Orange, X + W - TW, Y, HeadFont());
	Y += 22.f;

	const float Health = Hero->GetMaxHealth() > 0.f ? Hero->GetHealth() / Hero->GetMaxHealth() : 0.f;
	DrawBar(X, Y, W, 22.f, Health, HealthColor, TEXT("Health"),
		FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(Hero->GetHealth()), FMath::RoundToInt(Hero->GetMaxHealth())), Trail(TEXT("Hero"), Hero, Health));
	Y += 25.f;
	DrawBar(X, Y, W, 18.f, Hero->GetMaxEndurance() > 0.f ? Hero->GetEndurance() / Hero->GetMaxEndurance() : 0.f, EnduranceColor, TEXT("Endurance"),
		FString::Printf(TEXT("%d / %d"), FMath::RoundToInt(Hero->GetEndurance()), FMath::RoundToInt(Hero->GetMaxEndurance())));
	Y += 21.f;
	if (PS)
	{
		const bool bMax = PS->IsMaxLevel();
		DrawBar(X, Y, W, 6.f, bMax ? 1.f : static_cast<float>(PS->GetXP()) / FMath::Max(1, PS->GetXPForNextLevel()), XPColor, FString());
		FString XPText = bMax ? FString(TEXT("Top level")) : FString::Printf(TEXT("XP %s / %s"), *FText::AsNumber(PS->GetXP()).ToString(), *FText::AsNumber(PS->GetXPForNextLevel()).ToString());
		if (!bMax && PS->GetXPDebt() > 0) { XPText += FString::Printf(TEXT("  debt %d"), PS->GetXPDebt()); }
		else if (!bMax && PS->GetPatrolXP() > 0) { XPText += FString::Printf(TEXT("  patrol +%d"), PS->GetPatrolXP()); }
		DrawText(XPText, PR7Hex(0xE8E8EA, 0.85f), X, Y + 9.f, SmallFont());
		float XPW = 0.f;
		GetTextSize(XPText, XPW, TH, SmallFont());
		const FString Money = FString::Printf(TEXT("Influence %s"), *FText::AsNumber(PS->GetInfluence()).ToString());
		FString Wealth = Money + FString::Printf(TEXT("    Badges %d/%d"), PS->GetBadgeCount(), APWPlayerState::NumBadges);
		GetTextSize(Wealth, TW, TH, SmallFont());
		if (XPW + TW > W - 12.f)
		{
			// Debt or patrol XP needs the room: the badges are on the hero screen too.
			Wealth = Money;
			GetTextSize(Wealth, TW, TH, SmallFont());
		}
		DrawText(Wealth, FLinearColor(1.f, 0.85f, 0.4f), X + W - TW, Y + 9.f, SmallFont());
	}

	// What is working on the hero right now: one strip each, marked in its colour.
	Y = 128.f;
	auto Chip = [&](const FString& Text, const FLinearColor& Color)
	{
		float CW = 0.f, CH = 0.f;
		GetTextSize(Text, CW, CH, SmallFont());
		DrawRounded(X - 10.f, Y, CW + 24.f, 20.f, PanelColor, false, 4.f);
		DrawRect(Color, X - 10.f, Y + 3.f, 3.f, 14.f);
		DrawText(Text, Color, X, Y + (20.f - CH) * 0.5f, SmallFont());
		Y += 22.f;
	};
	if (Hero->IsFlying())
	{
		Chip(TEXT("FLYING  (Space up / C down)"), FLinearColor(0.4f, 0.9f, 1.f));
	}
	if (Hero->IsStunned())
	{
		Chip(TEXT("HELD - you cannot move or act"), FLinearColor(1.f, 0.9f, 0.3f));
	}
	if (Hero->IsPoisonImmune())
	{
		Chip(FString::Printf(TEXT("PURGED  poison protection  (%.0fs)"), Hero->GetPoisonImmunityLeft()), FLinearColor(0.2f, 0.9f, 0.8f));
	}
	if (Hero->IsPoisoned())
	{
		Chip(FString::Printf(TEXT("POISONED  losing health  (%ds)"), Hero->GetPoisonSecondsLeft()), FLinearColor(0.5f, 1.f, 0.3f));
	}
	if (Hero->IsVeiled())
	{
		Chip(TEXT("VEILED  next hit is an ambush"), FLinearColor(0.8f, 0.7f, 1.f));
	}
	if (Hero->IsPowerActive(UPWAbility_MindfireAura::StaticClass()))
	{
		Chip(TEXT("MINDFIRE AURA  burning nearby villains"), FLinearColor(1.f, 0.55f, 0.9f));
	}
	if (Hero->GetSlowRemaining() > 0.f)
	{
		Chip(FString::Printf(TEXT("SLOWED  -%d%% speed  (%ds)"), FMath::RoundToInt((1.f - Hero->GetSlowFactor()) * 100.f), FMath::CeilToInt(Hero->GetSlowRemaining())), FLinearColor(1.f, 0.9f, 0.3f));
	}
	if (Hero->GetStunImmunityRemaining() > 0.f)
	{
		Chip(FString::Printf(TEXT("BREAK FREE  hold protection  (%ds)"), FMath::CeilToInt(Hero->GetStunImmunityRemaining())), FLinearColor(1.f, 0.9f, 0.3f));
	}
	if (Hero->GetDodgeRemaining() > 0.f)
	{
		Chip(FString::Printf(TEXT("LUCKY BREAK  villains miss more  (%ds)"), FMath::CeilToInt(Hero->GetDodgeRemaining())), FLinearColor(0.72f, 0.5f, 1.f));
	}
	for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetAllyOwner() == Hero)
		{
			Chip(FString::Printf(TEXT("PSIONIC ECHO  %d%% health  (%ds)"), FMath::RoundToInt(100.f * It->GetHealth() / FMath::Max(1.f, It->GetMaxHealth())), FMath::CeilToInt(It->GetTimeRemaining())),
				FLinearColor(0.6f, 0.5f, 1.f));
		}
	}
	if (Hero->IsResting())
	{
		Chip(TEXT("RESTING  (recovering - move or R to stop)"), FLinearColor(0.5f, 1.f, 0.6f));
	}
	if (Hero->IsSprinting() && !Hero->IsFlying())
	{
		Chip(TEXT("SPRINT  (Shift to stop)"), FLinearColor(1.f, 0.9f, 0.5f));
	}
	if (Hero->GetDamageBoostRemaining() > 0.f)
	{
		Chip(FString::Printf(TEXT("DAMAGE BOOST  +%d%%  (%ds)"), FMath::RoundToInt((Hero->GetDamageMultiplier() / (1.f + APWCharacterBase::ResonancePerStack * Hero->GetResonanceStacks()) - 1.f) * 100.f), FMath::CeilToInt(Hero->GetDamageBoostRemaining())),
			FLinearColor(1.f, 0.4f, 0.3f));
	}
	if (Hero->GetResonanceStacks() > 0)
	{
		Chip(FString::Printf(TEXT("RESONANCE  +%d%% damage  x%d  (%ds)"), FMath::RoundToInt(APWCharacterBase::ResonancePerStack * Hero->GetResonanceStacks() * 100.f), Hero->GetResonanceStacks(), FMath::CeilToInt(Hero->GetResonanceRemaining())),
			FLinearColor(1.f, 0.55f, 0.35f));
	}
	if (Hero->GetDamageResistanceRemaining() > 0.f)
	{
		const bool bFull = Hero->GetDamageResistance() >= 0.99f;
		Chip(bFull
				? FString::Printf(TEXT("PROTECTED  no damage  (%ds)"), FMath::CeilToInt(Hero->GetDamageResistanceRemaining()))
				: FString::Printf(TEXT("%s  -%d%% damage  (%ds)"), Hero->bResistanceFromInspiration ? TEXT("IRON HIDE") : TEXT("PSI BARRIER"), FMath::RoundToInt(Hero->GetDamageResistance() * 100.f), FMath::CeilToInt(Hero->GetDamageResistanceRemaining())),
			FLinearColor(0.3f, 0.9f, 0.9f));
	}
}

void APWHUD::DrawHotbar(const APWPlayerCharacter* Hero, const APWPlayerState* PS)
{
	const TArray<TSubclassOf<UPWGameplayAbility>> Empty;
	const TArray<TSubclassOf<UPWGameplayAbility>>& Powers = PS ? PS->GetPowers() : Empty;

	// Nine powers to a tray. The tray the number keys drive sits at the bottom; the others stack above
	// it, smaller and without key numbers, so their recharge can still be watched.
	const int32 PerTray = APWPlayerCharacter::TraySize;
	const int32 Trays = Hero->GetTrayCount();
	const int32 Active = FMath::Clamp(Hero->GetActiveTray(), 0, Trays - 1);
	const float Size = 64.f, Gap = 8.f;
	const int32 First = Active * PerTray;
	const int32 InTray = FMath::Clamp(Powers.Num() - First, 0, PerTray);
	const int32 Count = FMath::Max(InTray, Trays > 1 ? PerTray : 0) + 1; // + travel power
	const float TotalW = Count * Size + (Count - 1) * Gap + 24.f;
	const float Left = (Canvas->ClipX - TotalW) * 0.5f;
	float X = Left;
	const float Y = Canvas->ClipY - Size - 28.f;

	DrawPanel(X - 10.f, Y - 10.f, TotalW + 20.f, Size + 30.f);

	for (int32 i = 0; i < InTray; ++i)
	{
		DrawPowerButton(Hero, Powers[First + i], FString::FromInt(i + 1), X, Y, Size);
		X += Size + Gap;
	}

	X = Left + (Count - 1) * (Size + Gap) + 24.f; // separate the travel power
	DrawPowerButton(Hero, Hero->GetTravelPower(), TEXT("F"), X, Y, Size);

	if (Trays > 1)
	{
		const float Small = 44.f;
		float RowY = Y - 10.f - Small - 22.f;
		for (int32 Tray = 0; Tray < Trays; ++Tray)
		{
			if (Tray == Active)
			{
				continue;
			}
			const int32 TrayFirst = Tray * PerTray;
			const int32 TrayCount = FMath::Clamp(Powers.Num() - TrayFirst, 0, PerTray);
			const float RowW = TrayCount * (Small + Gap) + 150.f;
			DrawPanel(Left - 10.f, RowY - 6.f, RowW, Small + 26.f);
			float RX = Left;
			for (int32 i = 0; i < TrayCount; ++i)
			{
				DrawPowerButton(Hero, Powers[TrayFirst + i], FString(), RX, RowY, Small);
				RX += Small + Gap;
			}
			DrawKeyed(FString::Printf(TEXT("Tray %d   [Y] swaps"), Tray + 1), RX + 6.f, RowY + 14.f, PR7Hex(0xE8E8EA, 0.8f), SmallFont());
			RowY -= Small + 30.f;
		}
		// Which tray the number keys drive, above the travel button where the stacked rows do not reach.
		DrawText(FString::Printf(TEXT("Tray %d"), Active + 1), PR7Orange, X + 8.f, Y - 32.f, HeadFont());
	}
}

void APWHUD::DrawPowerButton(const APWPlayerCharacter* Hero, TSubclassOf<UPWGameplayAbility> Power, const FString& Key, float X, float Y, float Size)
{
	if (!Power)
	{
		return;
	}
	const UPWGameplayAbility* CDO = Power->GetDefaultObject<UPWGameplayAbility>();

	const float Remaining = Hero->GetCooldownRemaining(Power);
	const float Duration = Hero->GetCooldownDuration(Power);
	const bool bActive = Hero->IsPowerActive(Power);
	const float PowerCost = CDO->EnduranceCost * Hero->GetPowerCostScale(Power);
	const bool bCanAfford = Hero->GetEndurance() >= PowerCost;

	// The power's own picture; dull red when there is not the endurance for it.
	DrawIcon(CDO->ShortName, CDO->PowerColor, X, Y, Size, bCanAfford ? FLinearColor::White : FLinearColor(0.7f, 0.22f, 0.22f));

	// Cooldown: dark overlay that shrinks from the top as it recharges, with a bright line at its edge.
	if (Remaining > 0.f && Duration > 0.f)
	{
		const float Fraction = Remaining / Duration;
		const float Inset = Size * 0.05f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.68f), X + Inset, Y + Inset, Size - Inset * 2.f, (Size - Inset * 2.f) * Fraction);
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.5f), X + Inset, Y + Inset + (Size - Inset * 2.f) * Fraction - 1.f, Size - Inset * 2.f, 1.f);
		DrawTextCentered(Remaining < 10.f ? FString::Printf(TEXT("%.1f"), Remaining) : FString::FromInt(FMath::CeilToInt(Remaining)), X + Size * 0.5f, Y + Size * 0.5f - (Size > 50.f ? 12.f : 9.f), FLinearColor::White, 1.f, Size > 50.f ? EPWFace::Title : EPWFace::Head);
	}

	if (bActive) { DrawIconFrame(X, Y, Size, PR7Accent); }
	const APWPlayerState* AutoPS = Hero->GetPlayerState<APWPlayerState>();
	if (Hero->IsAutoAttacking() && AutoPS && AutoPS->GetPowers().Num() > 0 && AutoPS->GetPowers()[0] == Power)
	{
		DrawIconFrame(X, Y, Size, FLinearColor(0.4f, 1.f, 0.4f));
		DrawTextCentered(TEXT("AUTO"), X + Size * 0.5f, Y + Size - 32.f, FLinearColor(0.6f, 1.f, 0.6f), 1.f, SmallFont());
	}
	if (Hero->GetQueuedPower() == Power)
	{
		// Queued: fires as soon as it has recharged.
		DrawIconFrame(X, Y, Size, FLinearColor(1.f, 0.25f, 0.2f));
		DrawTextCentered(TEXT("QUEUED"), X + Size * 0.5f, Y + Size - 18.f, FLinearColor(1.f, 0.6f, 0.5f), 1.f, SmallFont());
	}

	if (!Key.IsEmpty())
	{
		float KW = 0.f, KH = 0.f;
		GetTextSize(Key, KW, KH, HeadFont());
		DrawRounded(X + 2.f, Y + 2.f, KW + 7.f, 17.f, FLinearColor(0.f, 0.f, 0.f, 0.7f), false, 4.f);
		DrawText(Key, PR7Pearl, X + 5.5f, Y + 2.f, HeadFont());
	}
	if (CDO->EnduranceCost > 0.f)
	{
		const FString Cost = FString::Printf(TEXT("%d"), FMath::RoundToInt(PowerCost));
		float W = 0.f, H = 0.f;
		GetTextSize(Cost, W, H, SmallFont());
		DrawRounded(X + Size - W - 8.f, Y + 2.f, W + 6.f, 15.f, FLinearColor(0.f, 0.f, 0.f, 0.6f), false, 4.f);
		DrawText(Cost, bCanAfford ? EnduranceColor * 1.4f : FLinearColor(1.f, 0.3f, 0.3f), X + Size - W - 4.f, Y + 2.f, SmallFont());
	}
	DrawTextCentered(CDO->ShortName, X + Size * 0.5f, Y + Size + 2.f, FLinearColor::White, 1.f, SmallFont());

	// Slotted enhancements as small pips along the bottom edge.
	if (const APWPlayerState* PS = Hero->GetPlayerState<APWPlayerState>())
	{
		const TArray<EPWEnhancement>& Slots = PS->GetEnhancements(Power);
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			DrawRect(APWPlayerState::GetEnhancementColor(Slots[i]), X + 4.f + i * 10.f, Y + Size - 10.f, 7.f, 7.f);
		}
	}
}

void APWHUD::DrawCrosshair(bool bOnEnemy)
{
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const FLinearColor C = bOnEnemy ? FLinearColor(1.f, 0.25f, 0.2f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.85f);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		// A dark edge first, so it shows against the sky as well as against the street.
		const float E = Pass == 0 ? 1.f : 0.f;
		const FLinearColor Use = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, 0.5f) : C;
		DrawRect(Use, CX - 10.f - E, CY - 0.75f - E, 6.f + E * 2.f, 1.5f + E * 2.f);
		DrawRect(Use, CX + 4.f - E, CY - 0.75f - E, 6.f + E * 2.f, 1.5f + E * 2.f);
		DrawRect(Use, CX - 0.75f - E, CY - 10.f - E, 1.5f + E * 2.f, 6.f + E * 2.f);
		DrawRect(Use, CX - 0.75f - E, CY + 4.f - E, 1.5f + E * 2.f, 6.f + E * 2.f);
	}
}

void APWHUD::DrawNameplates(const APWPlayerCharacter* Hero)
{
	const FVector HeroLoc = Hero->GetActorLocation();
	// The framed plate is the selected target (or, with none selected, whoever is under the crosshair).
	const APWCharacterBase* Aimed = Hero->IsDead() ? nullptr : Hero->GetPowerTarget();
	const int32 HeroLevel = Hero->GetCharacterLevel();

	struct FPlate
	{
		const APWEnemyCharacter* Enemy = nullptr;
		FVector Screen = FVector::ZeroVector;
		float DistSq = 0.f;
	};
	TArray<FPlate> Plates;
	// Indoors a wall hides whoever is behind it: no names floating on the wall of the next room.
	const APWGameMode* Mode = GetWorld()->GetAuthGameMode<APWGameMode>();
	const bool bWalls = Mode && Mode->IsHeroInside() && PlayerOwner && PlayerOwner->PlayerCameraManager;
	const FVector Eye = bWalls ? PlayerOwner->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	NumPlatesBehindWalls = 0;

	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
	{
		const APWEnemyCharacter* Enemy = *It;
		if (Enemy->IsDead())
		{
			continue;
		}
		const float DistSq = FVector::DistSquared(Enemy->GetActorLocation(), HeroLoc);
		const bool bBoss = Enemy->GetRank() == EPWEnemyRank::Boss;
		const bool bHurt = Enemy->GetHealth() < Enemy->GetMaxHealth();
		// Keep the screen calm: far-away, untouched minions do not get a plate.
		const float MaxDist = (Enemy == Aimed || bBoss) ? 6000.f : (bHurt ? 4500.f : 2500.f);
		if (DistSq > FMath::Square(MaxDist))
		{
			continue;
		}

		const float HeadZ = Enemy->GetSimpleCollisionHalfHeight() + 30.f;
		FVector Screen = Project(Enemy->GetActorLocation() + FVector(0.f, 0.f, HeadZ), true);
		if (Screen.Z <= 0.f)
		{
			continue; // behind the camera
		}
		if ((Screen.X < 420.f && Screen.Y < 145.f) || (Screen.X > Canvas->ClipX - 460.f && Screen.Y < 100.f))
		{
			continue; // under the hero's or the mission's panel
		}
		if (IsPlaceCardShown() && FMath::Abs(Screen.Y - Canvas->ClipY * 0.3f) < Canvas->ClipY * 0.1f)
		{
			continue; // under the name of the place, for the few seconds it is up
		}
		if (bWalls && Enemy != Aimed && !bHurt)
		{
			FHitResult Wall;
			FCollisionQueryParams Params(FName(TEXT("PWPlateSight")), false, Enemy);
			Params.AddIgnoredActor(Hero);
			if (GetWorld()->LineTraceSingleByChannel(Wall, Eye, Enemy->GetActorLocation() + FVector(0.f, 0.f, HeadZ - 40.f), ECC_WorldStatic, Params)
				&& !Cast<APawn>(Wall.GetActor()))
			{
				++NumPlatesBehindWalls;
				continue;
			}
		}
		FPlate& Plate = Plates.AddDefaulted_GetRef();
		Plate.Enemy = Enemy;
		Plate.Screen = Screen;
		Plate.DistSq = DistSq;
	}

	// Nearest first; plates that would land on top of an earlier one are nudged upward.
	Plates.Sort([Aimed](const FPlate& A, const FPlate& B)
	{
		if ((A.Enemy == Aimed) != (B.Enemy == Aimed)) { return A.Enemy == Aimed; }
		return A.DistSq < B.DistSq;
	});

	TArray<FBox2D> Used;
	for (const FPlate& Plate : Plates)
	{
		const APWEnemyCharacter* Enemy = Plate.Enemy;
		const bool bBoss = Enemy->GetRank() == EPWEnemyRank::Boss;
		const bool bAimed = Enemy == Aimed;
		const float W = bBoss ? 160.f : 90.f;
		const float H = bBoss ? 10.f : 6.f;
		const float Fraction = Enemy->GetMaxHealth() > 0.f ? Enemy->GetHealth() / Enemy->GetMaxHealth() : 0.f;

		float X = Plate.Screen.X;
		float Y = Plate.Screen.Y;
		const float HalfW = FMath::Max(W, 130.f) * 0.5f;
		for (int32 Try = 0; Try < 6; ++Try)
		{
			const FBox2D Box(FVector2D(X - HalfW, Y - 20.f), FVector2D(X + HalfW, Y + H + 2.f));
			const bool bOverlap = Used.ContainsByPredicate([&Box](const FBox2D& Other) { return Box.Intersect(Other); });
			if (!bOverlap)
			{
				break;
			}
			Y -= 30.f;
		}
		Used.Add(FBox2D(FVector2D(X - HalfW, Y - 20.f), FVector2D(X + HalfW, Y + H + 2.f)));

		FLinearColor NameColor = GetConColor(Enemy->GetCharacterLevel(), HeroLevel);
		FString Label = FString::Printf(TEXT("%s  [%d]"), *Enemy->GetCharacterName().ToString(), Enemy->GetCharacterLevel());
		if (Enemy->IsStunned())
		{
			Label += Enemy->IsAsleep() ? TEXT("  (asleep)") : TEXT("  (held)");
			NameColor = FLinearColor(0.75f, 0.6f, 1.f);
		}
		if (Enemy->IsSummoned())
		{
			Label += FString::Printf(TEXT("  (your ally, %.0fs)"), Enemy->GetConfuseRemaining());
			NameColor = FLinearColor(0.5f, 0.8f, 1.f);
		}
		else if (Enemy->IsConfused())
		{
			Label += TEXT("  (confused - on your side)");
			NameColor = FLinearColor(0.6f, 1.f, 0.7f);
		}
		if (bAimed)
		{
			DrawFrame(X - W * 0.5f - 3.f, Y - 3.f, W + 6.f, H + 6.f, FLinearColor(1.f, 0.9f, 0.3f), 1.f);
		}
		float LW = 0.f, LH = 0.f;
		GetTextSize(Label, LW, LH, HeadFont());
		DrawInkText(Label, X - LW * 0.5f, Y - 20.f, NameColor, 1.f, HeadFont(), 1.f);
		DrawBar(X - W * 0.5f, Y, W, H, Fraction, EnemyHealthColor, FString());
	}
}

void APWHUD::DrawMission(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	const float W = 380.f;
	const float X = Canvas->ClipX - W - 24.f;
	const float Y = 24.f;

	FString Objective = GM->GetMissionObjectiveText();
	const AActor* Marker = GM->GetObjectiveActor();
	if (Hero && Marker)
	{
		const float Meters = FVector::Dist(Hero->GetActorLocation(), Marker->GetActorLocation()) / 100.f;
		Objective += FString::Printf(TEXT("  (%dm)"), FMath::RoundToInt(Meters));

		// On-screen marker over the objective.
		const FVector MarkerLoc = Marker->GetActorLocation() + FVector(0.f, 0.f, 220.f);
		FVector Screen = Project(MarkerLoc, true);
		const bool bOnScreen = Screen.Z > 0.f && Screen.X > 0.f && Screen.X < Canvas->ClipX && Screen.Y > 0.f && Screen.Y < Canvas->ClipY;
		if (bOnScreen)
		{
			const FString Away = FString::Printf(TEXT("%d m"), FMath::RoundToInt(Meters));
			float AW = 0.f, AH = 0.f;
			GetTextSize(Away, AW, AH, HeadFont());
			DrawDiamond(FVector2D(Screen.X, Screen.Y), 8.f, FLinearColor(1.f, 0.85f, 0.2f));
			DrawInkText(Away, Screen.X - AW * 0.5f, Screen.Y + 12.f, FLinearColor(1.f, 0.85f, 0.2f), 1.f, HeadFont(), 1.f);
		}
		else
		{
			DrawObjectiveArrow(MarkerLoc);
		}
	}
	// Hidden places: a label on the pillar of light once the hero is within 120 m of it.
	for (const TWeakObjectPtr<APWExplorationMarker>& Place : GM->GetExplorationMarkers())
	{
		if (!Hero || !Place.IsValid())
		{
			continue;
		}
		const float Meters = FVector::Dist(Hero->GetActorLocation(), Place->GetFootLocation()) / 100.f;
		const FVector PlaceScreen = Project(Place->GetActorLocation() + FVector(0.f, 0.f, 340.f), true);
		if (Meters < 120.f && PlaceScreen.Z > 0.f && PlaceScreen.X > 0.f && PlaceScreen.X < Canvas->ClipX && PlaceScreen.Y > 0.f && PlaceScreen.Y < Canvas->ClipY)
		{
			// Keep the whole label on the screen, and off the combat log in the bottom right corner.
			const FString Label = FString::Printf(TEXT("? unexplored place%s  (%dm)"), Place->IsRooftop() ? TEXT(" - rooftop") : TEXT(""), FMath::RoundToInt(Meters));
			float LW = 0.f, LH = 0.f;
			GetTextSize(Label, LW, LH, SmallFont(), 1.f);
			const float LabelX = FMath::Clamp(static_cast<float>(PlaceScreen.X), LW * 0.5f + 8.f, Canvas->ClipX - LW * 0.5f - 8.f);
			float LabelY = PlaceScreen.Y;
			if (LabelX + LW * 0.5f > Canvas->ClipX - 340.f && LabelY > Canvas->ClipY - 250.f)
			{
				LabelY = Canvas->ClipY - 250.f - LH;
			}
			DrawTextCentered(Label, LabelX, LabelY, FLinearColor(0.4f, 0.95f, 1.f), 1.f, SmallFont());
		}
	}

	// A running clock turns the objective red for its last half minute.
	const float TimeLeft = GM->GetMissionTimeLeft();
	const bool bUrgent = TimeLeft > 0.f && TimeLeft < 30.f && FMath::Fmod(TimeLeft, 1.f) > 0.4f;
	// A long objective goes on two smaller lines, so the panel never reaches the radar.
	TArray<FString> Rows;
	WrapText(Objective, MediumFont(), W - 24.f, Rows);
	const EPWFace RowFont = Rows.Num() > 1 ? SmallFont() : MediumFont();
	if (Rows.Num() > 1) { Rows.Reset(); WrapText(Objective, SmallFont(), W - 24.f, Rows); }
	const float H = Rows.Num() > 1 ? 64.f : 54.f;
	if (bComic) { DrawCaption(X, Y - 10.f, W, H); }
	else { DrawPanel(X, Y - 10.f, W, H); DrawRect(PR7Accent, X, Y - 3.f, 3.f, H - 14.f); }
	DrawText(TEXT("MISSION"), PR7Accent, X + 14.f, Y - 5.f, HeadFont());
	for (int32 i = 0; i < FMath::Min(Rows.Num(), 2); ++i)
	{
		DrawText(Rows[i], bUrgent ? FLinearColor(1.f, 0.3f, 0.2f) : bComic ? PR7Onyx : FLinearColor::White, X + 14.f, Y + 16.f + i * 17.f, RowFont);
	}

	// Street event, under the radar.
	if (GM->HasEvent())
	{
		const FLinearColor Orange = GM->IsRiftOpen() ? FLinearColor(0.5f, 1.f, 0.3f) : GM->IsMonsterEvent() ? FLinearColor(1.f, 0.35f, 0.15f) : FLinearColor(1.f, 0.6f, 0.2f);
		const float EW = 300.f;
		const float EX = Canvas->ClipX - EW - 24.f;
		const float EY = 256.f;
		DrawPanel(EX, EY, EW, 46.f);
		DrawRect(Orange, EX, EY + 7.f, 3.f, 32.f);
		DrawText(GM->IsRiftOpen() ? TEXT("RIFT") : GM->IsRobbery() ? TEXT("ROBBERY") : GM->IsMonsterEvent() ? TEXT("CITY ALERT") : TEXT("STREET EVENT"), Orange, EX + 14.f, EY + 4.f, HeadFont());
		FString Line = GM->GetEventText();
		const APWEnemyCharacter* Runner = GM->IsBagmanRunning() ? GM->GetRobberyBagman() : nullptr;
		if (Hero && Runner)
		{
			// Two distances matter in a chase: say plainly which is which.
			Line = FString::Printf(TEXT("Bagman %d m from you, %d m from his getaway"), FMath::RoundToInt(FVector::Dist(Hero->GetActorLocation(), Runner->GetActorLocation()) / 100.f),
				FMath::RoundToInt(FVector::Dist2D(Runner->GetActorLocation(), GM->GetRobberyGetaway()) / 100.f));
		}
		else if (Hero)
		{
			Line += FString::Printf(TEXT("  (%dm)"), FMath::RoundToInt(FVector::Dist(Hero->GetActorLocation(), GM->GetEventLocation()) / 100.f));
		}
		DrawText(Line, FLinearColor::White, EX + 14.f, EY + 24.f, SmallFont());
	}
}

void APWHUD::DrawMessages(const APWGameMode* GM, bool bScreenOpen)
{
	const double Now = GetWorld()->GetTimeSeconds();
	// With a screen open the lines move to the top edge, above the screen's title, and only the newest one shows (a second would sit on the title).
	float Y = bScreenOpen ? 6.f : Canvas->ClipY * 0.18f;
	const float WrapW = bScreenOpen ? FMath::Min(520.f, Canvas->ClipX - 80.f) : FMath::Min(760.f, Canvas->ClipX - 80.f);
	// Only the five newest messages: a longer stack would run into the panels below it.
	int32 Live = 0;
	for (const FPWHudMessage& Msg : GM->GetMessages())
	{
		Live += Msg.ExpireTime >= Now ? 1 : 0;
	}
	int32 Skip = FMath::Max(0, Live - (bScreenOpen ? 1 : 5));
	for (const FPWHudMessage& Msg : GM->GetMessages())
	{
		if (Msg.ExpireTime < Now || Skip-- > 0)
		{
			continue;
		}
		const float Remaining = static_cast<float>(Msg.ExpireTime - Now);
		FLinearColor Color = Msg.Color;
		if (FMath::IsNearlyEqual(Color.R, 1.f, 0.01f) && FMath::IsNearlyEqual(Color.G, 0.85f, 0.01f) && FMath::IsNearlyEqual(Color.B, 0.2f, 0.01f))
		{
			Color = PR7Orange; // the plain "notice" gold: the PR7 family has no yellow
		}
		Color.A = FMath::Clamp(Remaining, 0.f, 1.f);
		// A dark strip behind each line keeps it readable over the street and over nameplates.
		// A long line (a contact's briefing) is wrapped so it stays clear of the panels at the sides.
		TArray<FString> Lines;
		WrapText(Msg.Text, MediumFont(), WrapW, Lines);
		if (bScreenOpen && Lines.Num() > 1)
		{
			// Only one line fits above an open screen's title: the rest is cut, and shows in full once the screen closes.
			Lines.SetNum(1);
			Lines[0] += TEXT(" ...");
		}
		for (const FString& Row : Lines)
		{
			float TW = 0.f, TH = 0.f;
			GetTextSize(Row, TW, TH, MediumFont(), 1.f);
			DrawRounded(Canvas->ClipX * 0.5f - TW * 0.5f - 14.f, Y - 3.f, TW + 28.f, TH + 6.f, PR7Screen(0.78f * Color.A));
			DrawTextCentered(Row, Canvas->ClipX * 0.5f, Y, Color, 1.f, MediumFont());
			Y += 24.f;
		}
		Y += 4.f;
	}
}

void APWHUD::DrawTalk(const APWPlayerCharacter* Hero)
{
	const float Time = Hero->GetTalkTime();
	const float In = FMath::SmoothStep(0.f, 0.45f, Time);
	// Picture bars slide in, and the words go along the bottom.
	const float Bar = 58.f * In;
	DrawRect(FLinearColor::Black, 0.f, 0.f, Canvas->ClipX, Bar);
	DrawRect(FLinearColor::Black, 0.f, Canvas->ClipY - Bar, Canvas->ClipX, Bar + 1.f);
	if (In < 0.6f)
	{
		return;
	}
	const EPWFace Words = LargeFont();
	float CharW = 0.f, CharH = 0.f;
	GetTextSize(TEXT("Wg"), CharW, CharH, Words);
	const float Step = CharH + 8.f;
	const float W = FMath::Min(760.f, Canvas->ClipX - 80.f), X = (Canvas->ClipX - W) * 0.5f;
	TArray<FString> Rows;
	WrapText(Hero->GetTalkLine(), Words, W - 48.f, Rows);
	const float H = 22.f + (Rows.Num() + 1) * Step, Y = Canvas->ClipY - 58.f - 18.f - H;
	DrawRounded(X, Y, W, H, PR7Screen(0.86f));
	DrawRect(PR7Orange, X, Y + 8.f, 4.f, H - 16.f);
	DrawText(Hero->GetTalkName(), PR7Orange, X + 24.f, Y + 9.f, EPWFace::Title);
	// The words come at the pace of speech.
	int32 Show = FMath::FloorToInt((Time - 0.3f) * 60.f);
	for (int32 i = 0; i < Rows.Num() && Show > 0; ++i)
	{
		DrawText(Rows[i].Left(Show), PR7Pearl, X + 24.f, Y + 12.f + (i + 1) * Step, Words);
		Show -= Rows[i].Len();
	}
	DrawKeyedCentered(TEXT("[E] Carry on"), Canvas->ClipX * 0.5f, Canvas->ClipY - 38.f, PR7Hex(0xE8E8EA, 0.85f), SmallFont());
}

void APWHUD::WrapText(const FString& Text, EPWFace Font, float MaxW, TArray<FString>& OutRows)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Trial = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float TrialW = 0.f, TrialH = 0.f;
		GetTextSize(Trial, TrialW, TrialH, Font, 1.f);
		if (TrialW > MaxW && !Line.IsEmpty())
		{
			OutRows.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Trial;
		}
	}
	if (!Line.IsEmpty())
	{
		OutRows.Add(Line);
	}
}

void APWHUD::DrawTip(const APWPlayerCharacter* Hero)
{
	const int32 Tip = Hero->GetCurrentTip();
	if (Tip < 0)
	{
		return;
	}
	// A small panel between the interact prompt and the hotbar; it fades over its last second.
	const float Alpha = FMath::Clamp(Hero->GetTipRemaining(), 0.f, 1.f);
	const float W = 640.f;
	TArray<FString> Rows;
	WrapText(APWPlayerState::GetTipText(Tip), SmallFont(), W - 90.f, Rows);
	const float H = 14.f + 18.f * Rows.Num();
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = Canvas->ClipY * 0.745f - H;
	DrawRounded(X, Y, W, H, PR7Hex(0x0C0A0D, 0.88f * Alpha));
	DrawRect(PR7Hex(0xF4353A, Alpha), X, Y + 6.f, 3.f, H - 12.f);
	DrawText(TEXT("TIP"), PR7Hex(0xF4353A, Alpha), X + 16.f, Y + 6.f, HeadFont());
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		DrawText(Rows[i], PR7Hex(0xE8E8EA, Alpha), X + 64.f, Y + 7.f + 18.f * i, SmallFont());
	}
}

void APWHUD::DrawPowerChoice(const APWPlayerState* PS)
{
	const TArray<TSubclassOf<UPWGameplayAbility>>& Choices = PS->GetPendingChoices();
	if (Choices.Num() == 0)
	{
		return;
	}

	const float W = 520.f;
	// Each choice: its name, then its description wrapped to the panel (long ones take two or three lines).
	TArray<TArray<FString>> Wrapped;
	float RowsH = 0.f;
	for (const TSubclassOf<UPWGameplayAbility>& Choice : Choices)
	{
		TArray<FString>& Lines = Wrapped.AddDefaulted_GetRef();
		if (Choice)
		{
			const UPWGameplayAbility* CDO = Choice->GetDefaultObject<UPWGameplayAbility>();
			WrapText(FString::Printf(TEXT("%s   (End %d, Recharge %.0fs)"), *CDO->Description.ToString(), FMath::RoundToInt(CDO->EnduranceCost), CDO->CooldownDuration), SmallFont(), W - 82.f, Lines);
		}
		RowsH += 38.f + 18.f * FMath::Max(1, Lines.Num());
	}
	const float H = 50.f + RowsH;
	// Left side, under the status lines: the middle of the screen stays clear for the fight.
	const float X = 24.f;
	// (Below the message stack, which can reach down to about y = 290.)
	// Its bottom stays above the inspiration tray and its label (the top 236 lines up from the bottom edge).
	const float Y = FMath::Max(120.f, FMath::Min(305.f, Canvas->ClipY - H - 240.f));

	DrawScreen(X, Y, W, H, TEXT("Choose a new power"));

	float RowY = Y + 44.f;
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		const float RowH = 38.f + 18.f * FMath::Max(1, Wrapped[i].Num());
		if (Choices[i])
		{
			const UPWGameplayAbility* CDO = Choices[i]->GetDefaultObject<UPWGameplayAbility>();
			DrawRounded(X + 8.f, RowY - 3.f, W - 16.f, RowH - 4.f, PR7Hex(0x1D1820, 0.9f));
			DrawIcon(CDO->ShortName, CDO->PowerColor, X + 14.f, RowY + 3.f, 36.f);
			DrawKeyed(FString::Printf(TEXT("[F%d]  %s"), i + 1, *CDO->PowerName.ToString()), X + 60.f, RowY + 2.f, FLinearColor::White, HeadFont());
			for (int32 Line = 0; Line < Wrapped[i].Num(); ++Line)
			{
				DrawText(Wrapped[i][Line], FLinearColor(0.8f, 0.8f, 0.8f), X + 60.f, RowY + 24.f + 18.f * Line, SmallFont());
			}
		}
		RowY += RowH;
	}
}

void APWHUD::DrawStory(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	const APWArchive* Story = GM->GetArchive();
	const bool bInside = Story && Story->IsHeroInside();
	const float CX = Canvas->ClipX * 0.5f;
	if (GM->HasArchiveQuay() && !bInside)
	{
		const FVector Screen = Project(GM->GetArchiveQuay() + FVector(0.f, 0.f, 240.f), true);
		if (Screen.Z > 0.f && FVector::DistSquared(GM->GetArchiveQuay(), Hero->GetActorLocation()) < FMath::Square(12000.f))
		{
			DrawTextCentered(TEXT("Evi"), Screen.X, Screen.Y - 18.f, PR7Orange, 1.f, SmallFont());
			DrawTextCentered(TEXT("(the Survey lander)"), Screen.X, Screen.Y - 4.f, PR7Orange, 1.f, SmallFont());
		}
		if (GM->IsAtArchiveQuay(Hero) && !(Story && Story->IsBoarding()))
		{
			DrawPrompt(TEXT("[E] Ride up with Evi and the empty bed"), CX, Canvas->ClipY * 0.62f, PR7Orange);
		}
	}
	if (!Story || !(bInside || Story->IsBoarding()))
	{
		return;
	}
	if (bInside)
	{
		// A name over everyone who has one.
		for (const TPair<FString, TWeakObjectPtr<APWPedestrian>>& Person : Story->GetNamed())
		{
			if (!Person.Value.IsValid() || FVector::DistSquared(Person.Value->GetActorLocation(), Hero->GetActorLocation()) > FMath::Square(4500.f)) { continue; }
			const FVector Screen = Project(Person.Value->GetActorLocation() + FVector(0.f, 0.f, 120.f), true);
			if (Screen.Z > 0.f) { DrawTextCentered(Person.Key.TrimEnd(), Screen.X, Screen.Y - 10.f, FLinearColor(0.5f, 0.85f, 1.f), 1.f, SmallFont()); }
		}
		if (const FPWStoryProp* Prop = Story->FindPropInRange(Hero))
		{
			DrawPrompt(Prop->Prompt, CX, Canvas->ClipY * 0.62f, PR7Orange);
		}
		// What there is to do, under the top edge.
		float GoalW = 0.f, GoalH = 0.f;
		GetTextSize(Story->GetGoal(), GoalW, GoalH, EPWFace::Medium);
		DrawRounded(CX - GoalW * 0.5f - 16.f, 84.f, GoalW + 32.f, GoalH + 12.f, PR7Screen(0.7f));
		DrawTextCentered(Story->GetGoal(), CX, 90.f, PR7Pearl, 1.f, EPWFace::Medium);
	}
	FString Who, Words;
	if (Story->GetCaption(Who, Words))
	{
		// Spoken words along the bottom. The hero keeps the controls.
		const EPWFace Face = LargeFont();
		float CharW = 0.f, CharH = 0.f;
		GetTextSize(TEXT("Wg"), CharW, CharH, Face);
		const float Step = CharH + 6.f;
		const float W = FMath::Min(760.f, Canvas->ClipX - 80.f), X = (Canvas->ClipX - W) * 0.5f;
		TArray<FString> Rows;
		WrapText(Words, Face, W - 48.f, Rows);
		const float H = 20.f + (Rows.Num() + 1) * Step, Y = Canvas->ClipY * 0.74f - H;
		DrawRounded(X, Y, W, H, PR7Screen(0.82f));
		DrawRect(PR7Orange, X, Y + 8.f, 4.f, H - 16.f);
		DrawText(Who, PR7Orange, X + 24.f, Y + 8.f, EPWFace::Title);
		for (int32 i = 0; i < Rows.Num(); ++i)
		{
			DrawText(Rows[i], PR7Pearl, X + 24.f, Y + 10.f + (i + 1) * Step, Face);
		}
	}
}

void APWHUD::DrawInteractPrompt(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	if (!GM || Hero->IsDead())
	{
		return;
	}
	if (const APWHostage* Taken = GM->GetHostage())
	{
		// Name over the hostage's head, and the prompt when close enough to free them.
		const FVector Screen = Project(Taken->GetActorLocation() + FVector(0.f, 0.f, 125.f), true);
		if (Screen.Z > 0.f && FVector::DistSquared(Taken->GetActorLocation(), Hero->GetActorLocation()) < FMath::Square(6000.f))
		{
			const FLinearColor Friendly(0.5f, 0.85f, 1.f);
			DrawTextCentered(Taken->GetHostageName(), Screen.X, Screen.Y - 18.f, Friendly, 1.f, SmallFont());
			DrawTextCentered(Taken->IsCaptive() ? TEXT("(hostage)") : Taken->IsSafe() ? TEXT("(safe)") : TEXT("(following you)"), Screen.X, Screen.Y - 4.f, Friendly, 1.f, SmallFont());
		}
		if (Taken->IsCaptive() && Taken->IsInRange(Hero) && GM->GetMissionState() == EPWMissionState::Active)
		{
			const int32 Captors = GM->GetCaptorsLeft();
			DrawPrompt(Captors > 0 ? FString::Printf(TEXT("Defeat the captors first  (%d left)"), Captors) : FString::Printf(TEXT("[E] Free %s"), *Taken->GetHostageName()),
				Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, Captors > 0 ? FLinearColor(1.f, 0.7f, 0.4f) : PR7Orange);
			return;
		}
	}
	if (const APWMissionObject* Crate = (GM->GetMissionState() == EPWMissionState::Active && GM->IsObjectMission()) ? GM->FindObjectInRange(Hero) : nullptr)
	{
		const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.62f;
		const FLinearColor Gold = Crate->IsBomb() ? FLinearColor(1.f, 0.4f, 0.3f) : PR7Orange;
		if (Crate->IsBeingSearched())
		{
			DrawPrompt(Crate->IsBomb() ? TEXT("Defusing...") : TEXT("Searching..."), CX, CY, Gold);
			DrawBar(CX - 110.f, CY + 32.f, 220.f, 12.f, Crate->GetSearchProgress(), Gold, FString());
		}
		else
		{
			DrawPrompt(Crate->IsBomb() ? TEXT("[E] Defuse the bomb") : TEXT("[E] Search the stolen crate"), CX, CY, Gold);
		}
		return;
	}
	// The line's stops are named from a way off, as a contact is.
	for (const TWeakObjectPtr<APWTransitStop>& Far : GM->GetTransitStops())
	{
		if (Far.IsValid() && !GM->IsHeroInside() && FVector::DistSquared(Far->GetActorLocation(), Hero->GetActorLocation()) < FMath::Square(9000.f))
		{
			const FVector Screen = Project(Far->GetActorLocation() + FVector(0.f, 0.f, 400.f), true);
			if (Screen.Z > 0.f)
			{
				DrawTextCentered(TEXT("The line"), Screen.X, Screen.Y - 18.f, PR7Orange, 1.f, SmallFont());
				DrawTextCentered(FString::Printf(TEXT("to %s"), *Far->GetDestinationName()), Screen.X, Screen.Y - 4.f, PR7Orange, 1.f, SmallFont());
			}
		}
	}
	if (const APWTransitStop* Stop = GM->FindStopInRange(Hero))
	{
		DrawPrompt(FString::Printf(TEXT("[E] Take the line to %s"), *Stop->GetDestinationName()), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, PR7Orange);
		return;
	}
	if (const APWMissionDoor* Door = GM->FindDoorInRange(Hero))
	{
		DrawPrompt(Door->IsExit() ? FString::Printf(TEXT("[E] Leave %s"), *Door->GetPlaceName())
			: Door->IsOpen() ? FString::Printf(TEXT("[E] Enter %s"), *Door->GetPlaceName()) : FString(TEXT("The way in is not clear yet...")),
			Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, PR7Orange);
		return;
	}
	if (const APWContactNPC* Contact = GM->FindContactInRange(Hero))
	{
		DrawPrompt(FString::Printf(TEXT("[E] Talk to %s"), *Contact->GetContactName().ToString()),
			Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, FLinearColor(0.6f, 1.f, 0.7f));
	}
}

// ---------------------------------------------------------------------------
// Combat feedback
// ---------------------------------------------------------------------------

namespace
{
	APWHUD* FindLocalHUD(const UObject* WorldContext)
	{
		const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		return PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
	}
}

void APWHUD::AddFloatingText(const UObject* WorldContext, const FVector& WorldLocation, const FString& Text, const FLinearColor& Color, float Scale)
{
	if (APWHUD* HUD = FindLocalHUD(WorldContext))
	{
		if (HUD->FloatingTexts.Num() > 60)
		{
			HUD->FloatingTexts.RemoveAt(0);
		}
		FFloatingText& Entry = HUD->FloatingTexts.AddDefaulted_GetRef();
		Entry.WorldLocation = WorldLocation;
		Entry.Text = Text;
		Entry.Color = Color;
		Entry.Scale = Scale;
		Entry.Drift = FMath::FRandRange(-30.f, 30.f);
	}
}

void APWHUD::FlashDamage(const UObject* WorldContext)
{
	if (APWHUD* HUD = FindLocalHUD(WorldContext))
	{
		HUD->LastHitTime = HUD->GetWorld()->GetTimeSeconds();
	}
}

void APWHUD::ShowPlaceCard(const UObject* WorldContext, const FString& Title, const FString& Under)
{
	if (APWHUD* HUD = FindLocalHUD(WorldContext))
	{
		HUD->CardTitle = Title.ToUpper();
		HUD->CardUnder = Under;
		HUD->CardTime = HUD->GetWorld()->GetTimeSeconds();
	}
}

bool APWHUD::IsPlaceCardShown() const
{
	const float Since = GetWorld()->GetTimeSeconds() - CardTime;
	// (The clock is kept more exactly than this: the moment the card goes up can read as a hair before it.)
	return Since > -0.1f && Since < 3.6f && !CardTitle.IsEmpty();
}

void APWHUD::DrawPlaceCard()
{
	if (!IsPlaceCardShown())
	{
		return;
	}
	// In with the picture as it comes out of the dark, held, then gone.
	const float Since = GetWorld()->GetTimeSeconds() - CardTime;
	const float Alpha = FMath::Clamp(Since / 0.5f, 0.f, 1.f) * FMath::Clamp((3.6f - Since) / 0.8f, 0.f, 1.f);
	const float Mid = Canvas->ClipX * 0.5f;
	const float Y = Canvas->ClipY * 0.27f;
	float TW = 0.f, TH = 0.f;
	GetTextSize(CardTitle, TW, TH, EPWFace::Title, 1.6f);
	const float Half = FMath::Max(TW * 0.5f + 40.f, 180.f) * FMath::Clamp(Since / 0.6f, 0.f, 1.f);
	DrawRect(PR7Screen(0.55f * Alpha), 0.f, Y - 16.f, Canvas->ClipX, TH + 62.f);
	DrawRect(PR7Hex(0xF4353A, Alpha), Mid - Half, Y - 6.f, Half * 2.f, 2.f);
	DrawTextCentered(CardTitle, Mid, Y, PR7Hex(0xE8E8EA, Alpha), 1.6f, EPWFace::Title);
	if (!CardUnder.IsEmpty())
	{
		DrawTextCentered(CardUnder, Mid, Y + TH + 6.f, PR7Hex(0xFF7A1A, Alpha), 1.f, EPWFace::Medium);
	}
}

void APWHUD::AddSpeech(const AActor* Speaker, const FString& Text, float Duration)
{
	APWHUD* HUD = Speaker ? FindLocalHUD(Speaker) : nullptr;
	if (!HUD)
	{
		return;
	}
	// One line per speaker, and never a wall of chatter.
	HUD->Speeches.RemoveAll([Speaker](const FSpeech& S) { return S.Speaker.Get() == Speaker; });
	if (HUD->Speeches.Num() >= 4)
	{
		HUD->Speeches.RemoveAt(0);
	}
	FSpeech& Entry = HUD->Speeches.AddDefaulted_GetRef();
	Entry.Speaker = Speaker;
	Entry.Text = Text;
	Entry.ExpireTime = Speaker->GetWorld()->GetTimeSeconds() + Duration;
}

void APWHUD::DrawFloatingText(float DeltaSeconds)
{
	// Speech bubbles first, so damage numbers draw over them.
	const double SpeechNow = GetWorld()->GetTimeSeconds();
	for (int32 i = Speeches.Num() - 1; i >= 0; --i)
	{
		const FSpeech& Entry = Speeches[i];
		const AActor* Speaker = Entry.Speaker.Get();
		const APWCharacterBase* SpeakerCharacter = Cast<APWCharacterBase>(Speaker);
		if (!Speaker || SpeechNow >= Entry.ExpireTime || (SpeakerCharacter && SpeakerCharacter->IsDead()))
		{
			Speeches.RemoveAt(i);
			continue;
		}
		const FVector Screen = Canvas->Project(Speaker->GetActorLocation() + FVector(0.f, 0.f, Speaker->GetSimpleCollisionHalfHeight() + 45.f));
		if (Screen.Z <= 0.f || Screen.X < 0.f || Screen.X > Canvas->ClipX)
		{
			continue;
		}
		float TW = 0.f, TH = 0.f;
		GetTextSize(Entry.Text, TW, TH, SmallFont());
		const float BY = Screen.Y - 52.f;
		if (bComic)
		{
			// A speech balloon: pearl with a black edge and a tail pointing down at the speaker.
			const float BX = Screen.X - TW * 0.5f - 9.f;
			const float BW = TW + 18.f;
			const float BH = TH + 8.f;
			const float Top = BY - 4.f;
			DrawRect(InkBlack, BX - 2.f, Top - 2.f, BW + 4.f, BH + 4.f);
			DrawTriangle(FVector2D(Screen.X - 9.f, Top + BH), FVector2D(Screen.X + 9.f, Top + BH), FVector2D(Screen.X - 3.f, Top + BH + 15.f), InkBlack);
			DrawRect(PR7Pearl, BX, Top, BW, BH);
			DrawTriangle(FVector2D(Screen.X - 6.f, Top + BH - 1.f), FVector2D(Screen.X + 6.f, Top + BH - 1.f), FVector2D(Screen.X - 2.5f, Top + BH + 10.f), PR7Pearl);
			DrawTextCentered(Entry.Text, Screen.X, BY, PR7Onyx, 1.f, SmallFont());
			continue;
		}
		DrawRounded(Screen.X - TW * 0.5f - 9.f, BY - 3.f, TW + 18.f, TH + 6.f, FLinearColor(0.f, 0.f, 0.f, 0.65f));
		DrawTextCentered(Entry.Text, Screen.X, BY, FLinearColor(1.f, 0.95f, 0.75f), 1.f, SmallFont());
	}

	const float Lifetime = 1.1f;
	for (int32 i = FloatingTexts.Num() - 1; i >= 0; --i)
	{
		FFloatingText& Entry = FloatingTexts[i];
		Entry.Age += DeltaSeconds;
		if (Entry.Age >= Lifetime)
		{
			FloatingTexts.RemoveAt(i);
			continue;
		}
		FVector Screen = Canvas->Project(Entry.WorldLocation);
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		const float T = Entry.Age / Lifetime;
		FLinearColor Color = Entry.Color;
		Color.A = 1.f - T * T;
		if (bComic)
		{
			// Comic lettering: bigger, with a heavy black edge, popping in large and settling.
			const float Pop = 1.f + 0.6f * FMath::Clamp(1.f - Entry.Age / 0.12f, 0.f, 1.f);
			const float S = Entry.Scale * 1.25f * Pop;
			float TW = 0.f, TH = 0.f;
			GetTextSize(Entry.Text, TW, TH, MediumFont(), S);
			const float CX = Screen.X + Entry.Drift * T;
			const float CY = Screen.Y - 70.f * T;
			if (Entry.bBurst) { DrawBurst(CX, CY + TH * 0.5f, FMath::Max(TW * 0.72f, 30.f), Color.A, Entry.Seed); }
			DrawInkText(Entry.Text, CX - TW * 0.5f, CY, Color, S, MediumFont(), 2.f);
			continue;
		}
		float FW = 0.f, FH = 0.f;
		const float Size = Entry.Scale * 1.25f * (1.f + 0.35f * FMath::Clamp(1.f - Entry.Age / 0.1f, 0.f, 1.f));
		GetTextSize(Entry.Text, FW, FH, HeadFont(), Size);
		DrawInkText(Entry.Text, Screen.X + Entry.Drift * T - FW * 0.5f, Screen.Y - 70.f * T, Color, Size, HeadFont(), 1.f);
	}
}

bool APWHUD::IsComic() const
{
	if (!CityLook.IsValid()) { CityLook = APWCityLook::Get(this); }
	return CityLook.IsValid() && CityLook->IsInkOn();
}

void APWHUD::AddImpact(const UObject* WorldContext, const FVector& WorldLocation)
{
	APWHUD* HUD = FindLocalHUD(WorldContext);
	if (!HUD || !HUD->IsComic())
	{
		return;
	}
	// Never a strobe: at most one impact every 0.6 s however many big hits land.
	const float Now = HUD->GetWorld()->GetTimeSeconds();
	if (Now - HUD->LastImpactTime < 0.6f)
	{
		return;
	}
	HUD->LastImpactTime = Now;
	HUD->ImpactWhere = WorldLocation;
	++HUD->ImpactCount;
	static const TCHAR* Words[] = { TEXT("WHAM!"), TEXT("KRAK!"), TEXT("THOOM!"), TEXT("BAM!"), TEXT("KA-POW!"), TEXT("CRASH!"), TEXT("WHUD!"), TEXT("SMASH!") };
	FFloatingText& Entry = HUD->FloatingTexts.AddDefaulted_GetRef();
	Entry.WorldLocation = WorldLocation + FVector(0.f, 0.f, 70.f);
	Entry.Text = Words[HUD->ImpactCount % UE_ARRAY_COUNT(Words)];
	Entry.Color = PR7Accent;
	Entry.Scale = 1.5f;
	Entry.Drift = FMath::FRandRange(-20.f, 20.f);
	Entry.bBurst = true;
	Entry.Seed = HUD->ImpactCount;
}

void APWHUD::DrawTriangle(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color)
{
	if (!Canvas || !Canvas->DefaultTexture || !Canvas->DefaultTexture->GetResource())
	{
		return;
	}
	FCanvasTriangleItem Tri(A, B, C, Canvas->DefaultTexture->GetResource());
	Tri.SetColor(Color);
	Tri.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Tri);
}

void APWHUD::DrawInkText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, EPWFace Font, float Outline)
{
	const FLinearColor Edge(0.f, 0.f, 0.f, Color.A);
	for (int32 DY = -1; DY <= 1; ++DY)
	{
		for (int32 DX = -1; DX <= 1; ++DX)
		{
			if (DX != 0 || DY != 0) { DrawText(Text, Edge, X + DX * Outline, Y + DY * Outline, Font, Scale); }
		}
	}
	DrawText(Text, Color, X, Y, Font, Scale);
}

void APWHUD::DrawBurst(float CenterX, float CenterY, float Radius, float Alpha, int32 Seed)
{
	// A spiky star, wider than tall: black first and a little bigger, then pearl on top.
	const int32 Points = 16;
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const float Grow = Pass == 0 ? 5.f : 0.f;
		const FLinearColor Color = Pass == 0 ? FLinearColor(0.f, 0.f, 0.f, Alpha) : FLinearColor(PR7Pearl.R, PR7Pearl.G, PR7Pearl.B, Alpha);
		FVector2D Ring[16];
		for (int32 i = 0; i < Points; ++i)
		{
			const float Angle = (i + 0.3f * InkHash(i, Seed)) * 2.f * PI / Points;
			const float R = ((i % 2 == 0) ? Radius * (1.15f + 0.3f * InkHash(i + 40, Seed)) : Radius * 0.72f) + Grow;
			Ring[i] = FVector2D(CenterX + FMath::Cos(Angle) * R * 1.25f, CenterY + FMath::Sin(Angle) * R * 0.8f);
		}
		const FVector2D Center(CenterX, CenterY);
		for (int32 i = 0; i < Points; ++i) { DrawTriangle(Center, Ring[i], Ring[(i + 1) % Points], Color); }
	}
}

void APWHUD::DrawPanel(float X, float Y, float W, float H)
{
	if (bComic)
	{
		// A comic panel: a hard drop shadow and a heavy black edge.
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), X + 4.f, Y + 4.f, W, H);
		DrawRect(PR7Hex(0x0C0A0D, 0.9f), X, Y, W, H);
		DrawFrame(X - 2.f, Y - 2.f, W + 4.f, H + 4.f, InkBlack, 2.f);
		return;
	}
	DrawRounded(X, Y, W, H, PanelColor);
	DrawRounded(X, Y, W, H, PR7Hex(0x5A5060, 0.45f), true);
}

void APWHUD::DrawCaption(float X, float Y, float W, float H)
{
	// A caption box, as at the top of a comic panel: pearl with a black edge and a hard shadow.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.8f), X + 4.f, Y + 4.f, W, H);
	DrawRect(PR7Pearl, X, Y, W, H);
	DrawFrame(X - 2.f, Y - 2.f, W + 4.f, H + 4.f, InkBlack, 2.f);
}

void APWHUD::DrawImpactFrame()
{
	if (!bComic)
	{
		return;
	}
	const float Since = GetWorld()->GetTimeSeconds() - LastImpactTime;
	const float Duration = 0.16f;
	if (Since < 0.f || Since > Duration)
	{
		return;
	}
	const float T = Since / Duration;
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const FVector Screen = Canvas->Project(ImpactWhere);
	const FVector2D Center = Screen.Z > 0.f ? FVector2D(FMath::Clamp<float>(Screen.X, 0.f, W), FMath::Clamp<float>(Screen.Y, 0.f, H)) : FVector2D(W * 0.5f, H * 0.5f);
	// A mild flash (never full white) and black speed lines pointing in at the hit.
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f * (1.f - T)), 0.f, 0.f, W, H);
	const float Diag = FMath::Sqrt(W * W + H * H);
	const int32 Lines = 26;
	const FLinearColor Ink(0.f, 0.f, 0.f, 0.7f * (1.f - T));
	for (int32 i = 0; i < Lines; ++i)
	{
		const float Angle = (i + InkHash(i, ImpactCount)) * 2.f * PI / Lines;
		const float Near = Diag * (0.26f + 0.2f * InkHash(i + 50, ImpactCount)) * (0.7f + 0.5f * T);
		const float Half = 0.01f + 0.018f * InkHash(i + 90, ImpactCount);
		const FVector2D Tip = Center + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Near;
		const FVector2D A = Center + FVector2D(FMath::Cos(Angle - Half), FMath::Sin(Angle - Half)) * Diag;
		const FVector2D C = Center + FVector2D(FMath::Cos(Angle + Half), FMath::Sin(Angle + Half)) * Diag;
		DrawTriangle(Tip, A, C, Ink);
	}
}

void APWHUD::DrawDamageFlash()
{
	const float Since = GetWorld()->GetTimeSeconds() - LastHitTime;
	const float Duration = 0.35f;
	if (Since < 0.f || Since > Duration)
	{
		return;
	}
	const float Alpha = 0.22f * (1.f - Since / Duration);
	const FLinearColor Color(0.9f, 0.05f, 0.05f, Alpha);
	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;
	const float Edge = FMath::Max(14.f, H * 0.03f);
	DrawRect(Color, 0.f, 0.f, W, Edge);
	DrawRect(Color, 0.f, H - Edge, W, Edge);
	DrawRect(Color, 0.f, Edge, Edge, H - Edge * 2.f);
	DrawRect(Color, W - Edge, Edge, Edge, H - Edge * 2.f);
}

void APWHUD::DrawHelp()
{
	static const TCHAR* const Lines[][2] = {
		{ TEXT("W A S D"), TEXT("Move") },
		{ TEXT("Mouse"), TEXT("Look around") },
		{ TEXT("Tab"), TEXT("Target the nearest enemy you can see, and turn to face it") },
		{ TEXT("`"), TEXT("Target the next enemy you can see (the key left of 1)") },
		{ TEXT("Left click"), TEXT("Target the enemy under the crosshair") },
		{ TEXT("Space"), TEXT("Jump   (fly up while flying)") },
		{ TEXT("C / Ctrl"), TEXT("Fly down") },
		{ TEXT("F"), TEXT("Toggle your travel power") },
		{ TEXT("T"), TEXT("Switch travel power: Flight / Super Jump / Super Speed / Teleport") },
		{ TEXT("Shift"), TEXT("Toggle Sprint") },
		{ TEXT("P"), TEXT("Hero info: record, badges, notoriety") },
		{ TEXT("O"), TEXT("Notoriety: make villains tougher (and worth more)") },
		{ TEXT("N"), TEXT("Enhancements, and the inspiration shop (Z X V B G J there)") },
		{ TEXT("G"), TEXT("Auto-attack: power 1 fires by itself at your target") },
		{ TEXT("R"), TEXT("Rest: recover health and endurance while standing still") },
		{ TEXT("1-9 (recharging)"), TEXT("Queue the power; press again to cancel") },
		{ TEXT("Z X V B"), TEXT("Use an inspiration from the tray") },
		{ TEXT("Q"), TEXT("Use your temporary power (earned from some missions)") },
		{ TEXT("1 - 9"), TEXT("Use that power on your target") },
		{ TEXT("Y"), TEXT("Swap power tray (once you know more than nine powers)") },
		{ TEXT("M"), TEXT("City map") },
		{ TEXT("L"), TEXT("Mission journal (Enter there: police-band job)") },
		{ TEXT("U"), TEXT("Change your title (earned by level and badges)") },
		{ TEXT("I"), TEXT("Change archetype, on the hero screen (free at level 1)") },
		{ TEXT("F5"), TEXT("Change power set, on the hero screen (free at level 1)") },
		{ TEXT("F6"), TEXT("Change costume (free)") },
		{ TEXT("F7"), TEXT("Comic-book ink on or off") },
		{ TEXT("F8"), TEXT("Change the city's look (time of day)") },
		{ TEXT("K"), TEXT("Respec, on the enhancement screen (press twice)") },
		{ TEXT("-"), TEXT("Resonance: each hit adds +4% damage, up to +20%") },
		{ TEXT("J"), TEXT("Emote (press again for the next one)") },
		{ TEXT("E"), TEXT("Talk to your contact / search a mission crate") },
		{ TEXT("F1 F2 F3"), TEXT("Pick a new power when you level up") },
		{ TEXT("F10 twice"), TEXT("Erase your saved hero and start over") },
		{ TEXT("H"), TEXT("Close this panel") },
	};
	const int32 Count = UE_ARRAY_COUNT(Lines);
	// Two columns: one long list does not fit a 720-line (16:9) screen.
	const int32 Rows = (Count + 1) / 2;
	const float ColW = 600.f;
	const float KeyW = 150.f;
	const float W = FMath::Min(ColW * 2.f + 24.f, Canvas->ClipX - 16.f);
	const float RowH = 24.f;
	const float H = 56.f + Rows * RowH;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(30.f, (Canvas->ClipY - H) * 0.5f);

	DrawScreen(X, Y, W, H, TEXT("Controls"));
	for (int32 i = 0; i < Count; ++i)
	{
		const float RowY = Y + 44.f + (i % Rows) * RowH;
		const float ColX = X + 24.f + (i / Rows) * (W - 24.f) * 0.5f;
		DrawKeyed(FCString::Strcmp(Lines[i][0], TEXT("-")) == 0 ? FString(TEXT("Always on")) : FString::Printf(TEXT("[%s]"), Lines[i][0]), ColX, RowY, PR7Dim, SmallFont());
		// A description too long for its column drops to the small font rather than running into the next column.
		float TW = 0.f, TH = 0.f;
		GetTextSize(Lines[i][1], TW, TH, MediumFont(), 1.f);
		const bool bFits = TW <= (W - 24.f) * 0.5f - KeyW - 12.f;
		DrawText(Lines[i][1], FLinearColor::White, ColX + KeyW, RowY + (bFits ? -1.f : 0.f), bFits ? MediumFont() : SmallFont());
	}
}

FLinearColor APWHUD::GetConColor(int32 EnemyLevel, int32 HeroLevel)
{
	const int32 Diff = EnemyLevel - HeroLevel;
	if (Diff <= -3) { return FLinearColor(0.6f, 0.6f, 0.6f); }   // grey: trivial
	if (Diff == -2) { return FLinearColor(0.35f, 0.9f, 0.35f); } // green
	if (Diff == -1) { return FLinearColor(0.4f, 0.6f, 1.f); }    // blue
	if (Diff == 0)  { return FLinearColor::White; }              // even
	if (Diff == 1)  { return FLinearColor(1.f, 0.95f, 0.3f); }   // yellow
	if (Diff == 2)  { return FLinearColor(1.f, 0.6f, 0.15f); }   // orange
	if (Diff == 3)  { return FLinearColor(1.f, 0.25f, 0.2f); }   // red
	return FLinearColor(0.75f, 0.35f, 1.f);                      // purple: run
}

void APWHUD::DrawTargetWindow(const APWPlayerCharacter* Hero)
{
	const APWCharacterBase* Target = Hero->GetCurrentTarget();
	if (!Target)
	{
		return;
	}
	const APWEnemyCharacter* Enemy = Cast<APWEnemyCharacter>(Target);
	const float W = 320.f;
	const float H = 62.f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = 14.f;

	DrawPanel(X, Y, W, H);

	const FLinearColor Con = GetConColor(Target->GetCharacterLevel(), Hero->GetCharacterLevel());
	DrawTextCentered(Target->GetCharacterName().ToString(), X + W * 0.5f, Y + 4.f, Con, 1.f, EPWFace::Title);

	const float Meters = FVector::Dist(Target->GetActorLocation(), Hero->GetActorLocation()) / 100.f;
	FString Info = FString::Printf(TEXT("Level %d %s   %dm"), Target->GetCharacterLevel(), Enemy ? *Enemy->GetRankName() : TEXT(""), FMath::RoundToInt(Meters));
	DrawTextCentered(Info, X + W * 0.5f, Y + 26.f, FLinearColor(0.85f, 0.85f, 0.85f), 1.f, SmallFont());

	// What the target is up to, on a tab hanging under the window.
	TArray<TPair<FString, FLinearColor>> StatusTags;
	if (Target->IsAsleep())             { StatusTags.Emplace(TEXT("ASLEEP - a hit wakes it"), FLinearColor(0.6f, 0.75f, 1.f)); }
	else if (Target->IsStunned())       { StatusTags.Emplace(TEXT("HELD"), FLinearColor(0.7f, 0.6f, 1.f)); }
	if (Target->GetSlowRemaining() > 0.f) { StatusTags.Emplace(TEXT("SLOWED"), FLinearColor(1.f, 0.9f, 0.3f)); }
	if (Target->IsBurning())            { StatusTags.Emplace(TEXT("BURNING"), FLinearColor(1.f, 0.55f, 0.2f)); }
	else if (Target->IsPoisoned())      { StatusTags.Emplace(TEXT("POISONED"), FLinearColor(0.5f, 1.f, 0.3f)); }
	if (Enemy && Enemy->IsConfused())   { StatusTags.Emplace(FString::Printf(TEXT("CONFUSED %.0fs"), Enemy->GetConfuseRemaining()), FLinearColor(0.85f, 0.55f, 1.f)); }
	if (Enemy && Enemy->IsEnraged())    { StatusTags.Emplace(TEXT("ENRAGED +50% damage"), FLinearColor(1.f, 0.3f, 0.2f)); }
	if (Enemy && Enemy->GetSupportPower()) { StatusTags.Emplace(TEXT("HEALER"), FLinearColor(0.75f, 1.f, 0.45f)); }
	if (const APWEnemyAIController* AI = Enemy ? Cast<APWEnemyAIController>(Enemy->GetController()) : nullptr)
	{
		if (AI->IsFleeing()) { StatusTags.Emplace(TEXT("FLEEING"), FLinearColor(0.8f, 0.8f, 0.8f)); }
	}
	if (StatusTags.Num() > 0)
	{
		float TotalW = 0.f;
		TArray<float> Widths;
		for (const TPair<FString, FLinearColor>& Tag : StatusTags)
		{
			float TW = 0.f, TH = 0.f;
			GetTextSize(Tag.Key, TW, TH, SmallFont());
			Widths.Add(TW);
			TotalW += TW + 18.f;
		}
		const float TagY = Y + H + 2.f;
		DrawPanel(X + (W - TotalW) * 0.5f - 6.f, TagY, TotalW + 12.f - 18.f + 12.f, 20.f);
		float TagX = X + (W - TotalW) * 0.5f + 9.f - 6.f;
		for (int32 i = 0; i < StatusTags.Num(); ++i)
		{
			DrawText(StatusTags[i].Key, StatusTags[i].Value, TagX, TagY + 2.f, SmallFont());
			TagX += Widths[i] + 18.f;
		}
	}

	const float Fraction = Target->GetMaxHealth() > 0.f ? Target->GetHealth() / Target->GetMaxHealth() : 0.f;
	DrawBar(X + 10.f, Y + 45.f, W - 20.f, 10.f, Fraction, EnemyHealthColor, FString(), FString(), Trail(TEXT("Target"), Target, Fraction));
}

void APWHUD::DrawInspirations(const APWPlayerState* PS)
{
	if (!PS)
	{
		return;
	}
	static const TCHAR* const Keys[] = { TEXT("Z"), TEXT("X"), TEXT("V"), TEXT("B") };
	const TArray<EPWInspiration>& Tray = PS->GetInspirations();
	const float Size = 34.f, Gap = 6.f;
	const float X0 = 24.f;
	float Y = Canvas->ClipY - Size - 60.f;
	// On a narrow window a full hotbar reaches this corner: move the tray above it.
	const int32 Buttons = FMath::Min(PS->GetPowers().Num(), APWPlayerCharacter::TraySize) + 1;
	const float HotbarLeft = (Canvas->ClipX - (Buttons * 64.f + (Buttons - 1) * 8.f + 24.f)) * 0.5f - 10.f;
	const float TempWidth = PS->GetTempPower() != EPWTempPower::None ? 118.f : 0.f;
	if (HotbarLeft < X0 + APWPlayerState::MaxInspirations * (Size + Gap) + 8.f + TempWidth)
	{
		Y -= 112.f;
	}

	// Temporary power (a mission reward with a few uses), to the right of the tray.
	if (PS->GetTempPower() != EPWTempPower::None)
	{
		const float TX = X0 + APWPlayerState::MaxInspirations * (Size + Gap) + 10.f;
		FLinearColor Fill = APWPlayerState::GetTempPowerColor(PS->GetTempPower());
		DrawText(TEXT("TEMP POWER"), PR7Hex(0xE8E8EA, 0.8f), TX, Y - 20.f, HeadFont());
		DrawPanel(TX, Y, 104.f, Size);
		Fill.A = 0.3f;
		DrawRect(Fill, TX + 3.f, Y + 3.f, 98.f, Size - 6.f);
		Fill.A = 1.f;
		DrawFrame(TX, Y, 104.f, Size, Fill, 1.f);
		DrawIcon(APWPlayerState::GetTempPowerName(PS->GetTempPower()), Fill, TX, Y, Size);
		DrawTextCentered(FString::Printf(TEXT("%s x%d"), *APWPlayerState::GetTempPowerName(PS->GetTempPower()).LeftChop(0).Mid(0, APWPlayerState::GetTempPowerName(PS->GetTempPower()).Find(TEXT(" ")) > 0 ? APWPlayerState::GetTempPowerName(PS->GetTempPower()).Find(TEXT(" ")) : 99), PS->GetTempCharges()), TX + Size + (104.f - Size) * 0.5f, Y + 9.f, FLinearColor::White, 1.f, SmallFont());
		DrawTextCentered(TEXT("Q"), TX + 52.f, Y + Size + 1.f, FLinearColor(1.f, 1.f, 1.f, 0.7f), 1.f, SmallFont());
	}

	DrawText(TEXT("INSPIRATIONS"), PR7Hex(0xE8E8EA, 0.8f), X0, Y - 20.f, HeadFont());
	for (int32 i = 0; i < APWPlayerState::MaxInspirations; ++i)
	{
		const float X = X0 + i * (Size + Gap);
		DrawPanel(X, Y, Size, Size);
		if (Tray.IsValidIndex(i))
		{
			DrawIcon(APWPlayerState::GetInspirationName(Tray[i]), APWPlayerState::GetInspirationColor(Tray[i]), X, Y, Size);
		}
		else
		{
			DrawRounded(X + 4.f, Y + 4.f, Size - 8.f, Size - 8.f, FLinearColor(1.f, 1.f, 1.f, 0.05f), false, 5.f);
		}
		DrawTextCentered(Keys[i], X + Size * 0.5f, Y + Size + 1.f, FLinearColor(1.f, 1.f, 1.f, 0.7f), 1.f, SmallFont());
	}
}

void APWHUD::DrawObjectiveArrow(const FVector& WorldLocation)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	FVector ViewLoc;
	FRotator ViewRot;
	PC->GetPlayerViewPoint(ViewLoc, ViewRot);

	// Direction to the objective in camera space: X forward, Y right, Z up.
	const FVector Local = ViewRot.UnrotateVector(WorldLocation - ViewLoc);
	FVector2D Dir(Local.Y, -Local.Z);
	if (Dir.IsNearlyZero())
	{
		Dir = FVector2D(0.f, 1.f); // directly behind: point down
	}
	Dir.Normalize();

	const FVector2D Center(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	const float Radius = FMath::Min(Canvas->ClipX, Canvas->ClipY) * 0.36f;
	const FVector2D Tip = Center + Dir * Radius;
	const FVector2D Side(-Dir.Y, Dir.X);
	const FVector2D BaseA = Tip - Dir * 26.f + Side * 13.f;
	const FVector2D BaseB = Tip - Dir * 26.f - Side * 13.f;

	const FLinearColor Color(1.f, 0.85f, 0.2f);
	const FVector2D Notch = Tip - Dir * 18.f;
	DrawTriangle(Tip + Dir * 4.f, BaseA - Dir * 2.f + Side * 3.f, BaseB - Dir * 2.f - Side * 3.f, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	DrawTriangle(Tip, BaseA, Notch, Color);
	DrawTriangle(Tip, Notch, BaseB, FLinearColor(0.82f, 0.7f, 0.16f));
	const FString Away = FString::Printf(TEXT("%d m"), FMath::RoundToInt(FVector::Dist(WorldLocation, GetOwningPawn() ? GetOwningPawn()->GetActorLocation() : ViewLoc) / 100.f));
	float AW = 0.f, AH = 0.f;
	GetTextSize(Away, AW, AH, HeadFont());
	const FVector2D At = Tip - Dir * 46.f;
	DrawInkText(Away, At.X - AW * 0.5f, At.Y - AH * 0.5f, Color, 1.f, HeadFont(), 1.f);
}

void APWHUD::DrawEnhancements(const APWPlayerCharacter* Hero, const APWPlayerState* PS)
{
	const TArray<TSubclassOf<UPWGameplayAbility>>& Powers = PS->GetPowers();
	// One tray of powers at a time: the one the number keys drive.
	const int32 TrayFirst = FMath::Clamp(Hero->GetActiveTray(), 0, Hero->GetTrayCount() - 1) * APWPlayerCharacter::TraySize;
	const int32 TrayEnd = FMath::Min(Powers.Num(), TrayFirst + APWPlayerCharacter::TraySize);
	const float W = 640.f, RowH = 30.f;
	const float H = 274.f + RowH * FMath::Max(1, TrayEnd - TrayFirst);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(90.f, (Canvas->ClipY - H) * 0.5f - 20.f);
	const FLinearColor Gold = PR7Accent; // (name kept from the old gold chrome)

	DrawScreen(X, Y, W, H, TEXT("Enhancements"));
	DrawTextCentered(PS->GetFreeEnhancements() > 0
			? FString::Printf(TEXT("Influence: %s     Free enhancements: %d (used first)"), *FText::AsNumber(PS->GetInfluence()).ToString(), PS->GetFreeEnhancements())
			: FString::Printf(TEXT("Influence: %s"), *FText::AsNumber(PS->GetInfluence()).ToString()),
		X + W * 0.5f, Y + 40.f, FLinearColor::White, 1.f, SmallFont());

	const int32 Selected = FMath::Clamp(Hero->GetEnhanceSelection(), TrayFirst, FMath::Max(TrayFirst, TrayEnd - 1));
	if (Hero->GetTrayCount() > 1)
	{
		DrawKeyed(FString::Printf(TEXT("Tray %d of %d   [Y]"), Hero->GetActiveTray() + 1, Hero->GetTrayCount()), X + 18.f, Y + 40.f, FLinearColor(0.8f, 0.8f, 0.8f), SmallFont());
	}
	float RowY = Y + 66.f;
	for (int32 i = TrayFirst; i < TrayEnd; ++i, RowY += RowH)
	{
		if (!Powers[i])
		{
			continue;
		}
		const UPWGameplayAbility* CDO = Powers[i]->GetDefaultObject<UPWGameplayAbility>();
		if (i == Selected)
		{
			DrawRounded(X + 8.f, RowY - 4.f, W - 16.f, RowH - 2.f, PR7Hex(0x4E1016, 0.85f), false, 5.f);
		}
		DrawKeyed(FString::Printf(TEXT("[%d]  %s"), i - TrayFirst + 1, *CDO->PowerName.ToString()), X + 18.f, RowY + 1.f, i == Selected ? PR7Orange : FLinearColor::White, HeadFont());

		// Three slots.
		const TArray<EPWEnhancement>& Slots = PS->GetEnhancements(Powers[i]);
		for (int32 k = 0; k < APWPlayerState::MaxEnhancementSlots; ++k)
		{
			const float SX = X + 250.f + k * 26.f;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), SX, RowY, 20.f, 20.f);
			if (Slots.IsValidIndex(k))
			{
				DrawRect(APWPlayerState::GetEnhancementColor(Slots[k]), SX + 2.f, RowY + 2.f, 16.f, 16.f);
				DrawTextCentered(APWPlayerState::GetEnhancementName(Slots[k]).Left(1), SX + 10.f, RowY + 1.f, FLinearColor::Black, 1.f, SmallFont());
			}
			DrawFrame(SX, RowY, 20.f, 20.f, FLinearColor(1.f, 1.f, 1.f, 0.35f), 1.f);
		}

		const int32 Cost = PS->GetEnhancementCost(Powers[i]);
		const float Acc = PS->GetAccuracyBonus(Powers[i]);
		DrawText(FString::Printf(TEXT("dmg x%.2f   end %d   rech %.1fs   %s%s"),
				PS->GetDamageScale(Powers[i]), FMath::RoundToInt(CDO->EnduranceCost * PS->GetCostScale(Powers[i])), CDO->CooldownDuration * PS->GetRechargeScale(Powers[i]),
				Acc > 0.f ? *FString::Printf(TEXT("acc +%d%%   "), FMath::RoundToInt(Acc * 100.f)) : TEXT(""),
				Cost > 0 ? *FString::Printf(TEXT("next: %d"), Cost) : TEXT("full")),
			FLinearColor(0.8f, 0.8f, 0.8f), X + 340.f, RowY + 2.f, SmallFont());
	}

	RowY += 10.f;
	DrawTextCentered(TEXT("Number keys pick a power, then buy into its next free slot:"), X + W * 0.5f, RowY, FLinearColor(0.8f, 0.8f, 0.8f), 1.f, SmallFont());
	RowY += 22.f;
	const float ColW = W / 4.f;
	static const TCHAR* const Effects[] = { TEXT("+20% damage / healing"), TEXT("recharges 25% faster"), TEXT("costs 25% less end."), TEXT("+10% chance to hit") };
	for (int32 t = 0; t < 4; ++t)
	{
		const EPWEnhancement Type = static_cast<EPWEnhancement>(t);
		DrawKeyedCentered(FString::Printf(TEXT("[F%d] %s"), t + 1, *APWPlayerState::GetEnhancementName(Type)), X + ColW * (t + 0.5f), RowY, APWPlayerState::GetEnhancementColor(Type), SmallFont());
		DrawTextCentered(Effects[t], X + ColW * (t + 0.5f), RowY + 19.f, FLinearColor(0.8f, 0.8f, 0.8f), 1.f, SmallFont());
	}

	// Inspirations for sale.
	RowY += 46.f;
	DrawTextCentered(FString::Printf(TEXT("Buy inspirations (tray %d/%d):"), PS->GetInspirations().Num(), APWPlayerState::MaxInspirations), X + W * 0.5f, RowY, FLinearColor(0.8f, 0.8f, 0.8f), 1.f, SmallFont());
	RowY += 20.f;
	static const EPWInspiration ForSale[] = { EPWInspiration::SecondWind, EPWInspiration::ClearMind, EPWInspiration::Surge, EPWInspiration::BreakFree,
		EPWInspiration::LuckyBreak, EPWInspiration::IronHide };
	static const TCHAR* const SaleKeys[] = { TEXT("Z"), TEXT("X"), TEXT("V"), TEXT("B"), TEXT("G"), TEXT("J") };
	const float SaleW = W / 3.f; // two rows of three
	for (int32 t = 0; t < UE_ARRAY_COUNT(ForSale); ++t)
	{
		const int32 Price = APWPlayerState::GetInspirationPrice(ForSale[t]);
		const bool bCan = PS->GetInfluence() >= Price && PS->GetInspirations().Num() < APWPlayerState::MaxInspirations;
		FLinearColor Color = APWPlayerState::GetInspirationColor(ForSale[t]);
		Color.A = bCan ? 1.f : 0.45f;
		DrawKeyedCentered(FString::Printf(TEXT("[%s] %s  %d"), SaleKeys[t], *APWPlayerState::GetInspirationName(ForSale[t]), Price), X + SaleW * ((t % 3) + 0.5f), RowY + 21.f * (t / 3), Color, SmallFont());
	}
	{
		const int32 Picked = PS->GetPickedPowerCount();
		const bool bCan = Picked > 0 && PS->GetInfluence() >= PS->GetRespecCost();
		DrawKeyedCentered(Picked > 0 ? FString::Printf(TEXT("[K] Respec  %d   - take back your %d power picks and choose again"), PS->GetRespecCost(), Picked) : FString(TEXT("[K] Respec - nothing to take back yet")),
			X + W * 0.5f, Y + H - 44.f, bCan ? PR7Orange : PR7Dim, SmallFont());
	}
	DrawKeyedCentered(TEXT("[N] Close"), X + W * 0.5f, Y + H - 22.f, PR7Dim, SmallFont());
}

void APWHUD::AddCombatLog(const UObject* WorldContext, const FString& Text, const FLinearColor& Color)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APWHUD* HUD = PC ? Cast<APWHUD>(PC->GetHUD()) : nullptr;
	if (!HUD)
	{
		return;
	}
	FPWLogLine Line;
	Line.Text = Text;
	Line.Color = Color;
	Line.Time = World->GetTimeSeconds();
	HUD->CombatLog.Add(Line);
	if (HUD->CombatLog.Num() > 7)
	{
		HUD->CombatLog.RemoveAt(0, HUD->CombatLog.Num() - 7);
	}
}

void APWHUD::DrawCombatLog()
{
	// Lines fade out after a while so the corner is empty outside combat.
	const double Now = GetWorld()->GetTimeSeconds();
	CombatLog.RemoveAll([Now](const FPWLogLine& Line) { return Now - Line.Time > 12.0; });
	if (CombatLog.Num() == 0)
	{
		return;
	}
	const float LineH = 16.f;
	float W = 330.f;
	for (const FPWLogLine& Line : CombatLog)
	{
		float TW = 0.f, TH = 0.f;
		GetTextSize(Line.Text, TW, TH, SmallFont());
		W = FMath::Max(W, TW + 18.f);
	}
	const float H = CombatLog.Num() * LineH + 10.f;
	const float X = Canvas->ClipX - W - 24.f;
	const float Y = Canvas->ClipY - H - 124.f; // clear of a full hotbar
	DrawRounded(X, Y, W, H, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	for (int32 i = 0; i < CombatLog.Num(); ++i)
	{
		FLinearColor Color = CombatLog[i].Color;
		Color.A = FMath::Clamp(static_cast<float>(12.0 - (Now - CombatLog[i].Time)) / 3.f, 0.f, 1.f);
		DrawText(CombatLog[i].Text, Color, X + 9.f, Y + 5.f + i * LineH, SmallFont());
	}
}

void APWHUD::DrawJournal(const APWGameMode* GM, const APWPlayerState* PS)
{
	const TArray<FString>& Lines = PS->GetJournal();
	const float W = 680.f, RowH = 22.f;
	const float H = 172.f + RowH * FMath::Max(1, Lines.Num());
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(56.f, (Canvas->ClipY - H) * 0.5f - 60.f); // (a full journal still ends above the power trays)
	const FLinearColor Gold = PR7Accent; // (name kept from the old gold chrome)

	DrawScreen(X, Y, W, H, TEXT("Mission journal"));

	// What is on the hero's plate right now, then what is behind them.
	DrawText(TEXT("NOW"), Gold, X + 24.f, Y + 44.f, HeadFont());
	DrawText(GM->GetMissionObjectiveText(), FLinearColor::White, X + 90.f, Y + 44.f, SmallFont());
	{
		// One entry per arc that has been started (or is on the hero's plate right now).
		FString Arcs;
		for (int32 r = 0; r < 2; ++r)
		{
			const bool bRiftArc = r == 1;
			const int32 Parts = PS->GetArcParts(bRiftArc);
			const bool bCurrent = GM->GetMissionArcPart() > 0 && GM->IsMissionArcRift() == bRiftArc;
			if (Parts > 0 || bCurrent)
			{
				Arcs += Arcs.IsEmpty() ? TEXT("") : TEXT("     ");
				Arcs += Parts >= APWGameMode::StoryArcLength ? FString::Printf(TEXT("%s - complete"), APWGameMode::GetArcName(bRiftArc))
					: FString::Printf(TEXT("%s - part %d of %d"), APWGameMode::GetArcName(bRiftArc), bCurrent ? FMath::Max(Parts + 1, GM->GetMissionArcPart()) : Parts + 1, APWGameMode::StoryArcLength);
			}
		}
		if (!Arcs.IsEmpty())
		{
			DrawText(TEXT("ARC"), Gold, X + 24.f, Y + 61.f, HeadFont());
			DrawText(Arcs, PR7Orange, X + 90.f, Y + 61.f, SmallFont());
		}
	}
	DrawText(TEXT("DONE"), Gold, X + 24.f, Y + 78.f, HeadFont());
	float RowY = Y + 78.f;
	if (Lines.Num() == 0)
	{
		DrawText(TEXT("Nothing yet. Talk to your contact to get started."), FLinearColor(0.7f, 0.7f, 0.7f), X + 90.f, RowY, SmallFont());
	}
	for (int32 i = Lines.Num() - 1; i >= 0; --i, RowY += RowH)
	{
		// Newest first, fading a little with age.
		const float Fade = FMath::Lerp(1.f, 0.55f, static_cast<float>(Lines.Num() - 1 - i) / FMath::Max(1, APWPlayerState::MaxJournal - 1));
		DrawText(Lines[i], FLinearColor(Fade, Fade, Fade), X + 90.f, RowY, SmallFont());
	}
	{
		const bool bCan = GM->CanStartPoliceBandJob();
		DrawKeyedCentered(bCan ? TEXT("[Enter] Police band: take a street job right here (half reward, no contact needed)")
			: PS->GetMissionsCompleted() < 1 ? TEXT("Police band: opens after your first mission") : TEXT("Police band: finish your current mission first"),
			X + W * 0.5f, Y + H - 46.f, bCan ? PR7Orange : PR7Dim, SmallFont());
	}
	DrawKeyedCentered(FString::Printf(TEXT("Missions completed: %d      [L] Zone Mastery"), PS->GetMissionsCompleted()), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
}

void APWHUD::DrawArc(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	const APWStoryStage* Stage = GM->GetStoryStage();
	if (!Stage || !Stage->IsReady() || GM->IsHeroInside())
	{
		return;
	}
	const float CX = Canvas->ClipX * 0.5f;
	if (Stage->IsInScene())
	{
		// A scene: bars top and bottom, and the way out of it.
		const float Bar = Canvas->ClipY * 0.105f;
		DrawRect(FLinearColor::Black, 0.f, 0.f, Canvas->ClipX, Bar);
		DrawRect(FLinearColor::Black, 0.f, Canvas->ClipY - Bar, Canvas->ClipX, Bar);
		DrawKeyedCentered(TEXT("[E] Skip the scene"), CX, Canvas->ClipY - Bar + 10.f, PR7Dim, SmallFont());
	}
	else
	{
		for (const TPair<FString, TWeakObjectPtr<APWPedestrian>>& Person : Stage->GetNamed())
		{
			if (!Person.Value.IsValid() || Person.Value->IsHidden() || FVector::DistSquared(Person.Value->GetActorLocation(), Hero->GetActorLocation()) > FMath::Square(4500.f)) { continue; }
			const FVector Screen = Project(Person.Value->GetActorLocation() + FVector(0.f, 0.f, 120.f), true);
			if (Screen.Z > 0.f) { DrawTextCentered(Person.Key, Screen.X, Screen.Y - 10.f, FLinearColor(0.5f, 0.85f, 1.f), 1.f, SmallFont()); }
		}
		FVector Place;
		if (!Stage->IsDone() && Stage->GetGoalPlace(Place) && FVector::DistSquared(Place, Hero->GetActorLocation()) < FMath::Square(40000.f))
		{
			// Where the story is waiting, and how far.
			const FVector Screen = Project(Place + FVector(0.f, 0.f, 260.f), true);
			if (Screen.Z > 0.f)
			{
				DrawTextCentered(Stage->IsStarted() ? TEXT("v") : TEXT("Last Ferry"), Screen.X, Screen.Y - 18.f, PR7Orange, 1.f, EPWFace::Title);
				DrawTextCentered(FString::Printf(TEXT("%d m"), FMath::RoundToInt(FVector::Dist(Place, Hero->GetActorLocation()) / 100.f)), Screen.X, Screen.Y + 4.f, PR7Orange, 1.f, SmallFont());
			}
		}
		if (Stage->IsOffering(Hero)) { DrawPrompt(Stage->GetOfferPrompt(), CX, Canvas->ClipY * 0.62f, PR7Orange); }
		if (Stage->IsStarted() && !Stage->IsDone())
		{
			const FString Goal = Stage->GetMissionTitle().ToUpper() + TEXT("   ") + Stage->GetGoal();
			float GoalW = 0.f, GoalH = 0.f;
			GetTextSize(Goal, GoalW, GoalH, EPWFace::Medium);
			DrawRounded(CX - GoalW * 0.5f - 16.f, 84.f, GoalW + 32.f, GoalH + 12.f, PR7Screen(0.7f));
			DrawTextCentered(Goal, CX, 90.f, PR7Pearl, 1.f, EPWFace::Medium);
			const float Left = Stage->GetSecondsLeft();
			if (Left >= 0.f)
			{
				// The clock, with a word for when it is standing still: never the colour alone.
				const FString Clock = FString::Printf(TEXT("%d:%02d"), FMath::FloorToInt(Left / 60.f), FMath::FloorToInt(Left) % 60);
				// (Down the left side, clear of the messages that come and go under the goal.)
				const float ClockX = 92.f, ClockY = Canvas->ClipY * 0.3f;
				DrawRounded(ClockX - 70.f, ClockY, 140.f, 58.f, PR7Screen(0.85f));
				DrawTextCentered(Clock, ClockX, ClockY + 4.f, Left < 60.f ? PR7Accent : PR7Pearl, 1.f, EPWFace::Title);
				DrawTextCentered(Stage->IsClockRunning() ? TEXT("until six") : TEXT("clock held"), ClockX, ClockY + 36.f, PR7Dim, 1.f, SmallFont());
			}
		}
	}
	TArray<FString> Ways;
	Stage->GetChoices(Ways);
	FString Who, Words;
	if (Stage->GetCaption(Who, Words))
	{
		const EPWFace Face = LargeFont();
		float CharW = 0.f, CharH = 0.f;
		GetTextSize(TEXT("Wg"), CharW, CharH, Face);
		const float Step = CharH + 6.f;
		const float W = FMath::Min(760.f, Canvas->ClipX - 80.f), X = (Canvas->ClipX - W) * 0.5f;
		TArray<FString> Rows;
		WrapText(Words, Face, W - 48.f, Rows);
		const float H = 20.f + (Rows.Num() + 1) * Step, Y = Canvas->ClipY * (Ways.Num() > 0 ? 0.5f : 0.74f) - H;
		DrawRounded(X, Y, W, H, PR7Screen(0.82f));
		DrawRect(PR7Orange, X, Y + 8.f, 4.f, H - 16.f);
		DrawText(Who, PR7Orange, X + 24.f, Y + 8.f, EPWFace::Title);
		for (int32 i = 0; i < Rows.Num(); ++i) { DrawText(Rows[i], PR7Pearl, X + 24.f, Y + 10.f + (i + 1) * Step, Face); }
	}
	if (Ways.Num() > 0)
	{
		// What the hero may do here, each on its number key.
		const EPWFace Face = EPWFace::Medium;
		float CharW = 0.f, CharH = 0.f;
		GetTextSize(TEXT("Wg"), CharW, CharH, Face);
		const float Step = CharH + 10.f;
		const float W = FMath::Min(760.f, Canvas->ClipX - 80.f), X = (Canvas->ClipX - W) * 0.5f;
		const float H = 20.f + Ways.Num() * Step, Y = Canvas->ClipY * 0.74f - H;
		DrawRounded(X, Y, W, H, PR7Screen(0.9f));
		DrawRect(PR7Orange, X, Y + 8.f, 4.f, H - 16.f);
		for (int32 i = 0; i < Ways.Num(); ++i)
		{
			DrawText(FString::Printf(TEXT("[%d]"), i + 1), PR7Orange, X + 20.f, Y + 10.f + i * Step, Face);
			TArray<FString> Rows;
			WrapText(Ways[i], Face, W - 90.f, Rows);
			DrawText(Rows.Num() > 0 ? Rows[0] + (Rows.Num() > 1 ? TEXT("...") : TEXT("")) : Ways[i], PR7Pearl, X + 64.f, Y + 10.f + i * Step, Face);
		}
	}
}

void APWHUD::DrawCase(const APWGameMode* GM)
{
	const APWStoryStage* Stage = GM->GetStoryStage();
	TArray<FString> Missions, Proof;
	if (Stage) { Stage->GetCaseFile(Missions, Proof); }
	const float W = FMath::Min(820.f, Canvas->ClipX - 60.f);
	TArray<FString> Rows;
	auto Section = [this, W, &Rows](const TCHAR* Head, const TArray<FString>& Items, const TCHAR* None)
	{
		Rows.Add(FString(TEXT("#")) + Head);
		if (Items.Num() == 0) { Rows.Add(None); }
		for (const FString& Item : Items)
		{
			TArray<FString> Wrapped;
			WrapText(Item, SmallFont(), W - 64.f, Wrapped);
			for (int32 i = 0; i < Wrapped.Num(); ++i) { Rows.Add((i == 0 ? TEXT("-") : TEXT(" ")) + Wrapped[i]); }
		}
	};
	Section(TEXT("ESTABLISHED"), Missions, TEXT(" Nothing yet."));
	Section(TEXT("EVIDENCE"), Proof, TEXT(" Nothing filed yet."));
	const float H = FMath::Min(Canvas->ClipY - 80.f, 96.f + Rows.Num() * 19.f);
	const float X = (Canvas->ClipX - W) * 0.5f, Y = FMath::Max(40.f, (Canvas->ClipY - H) * 0.5f - 30.f);
	DrawScreen(X, Y, W, H, TEXT("Case File  -  The Last Crossing"));
	float RowY = Y + 46.f;
	for (const FString& Row : Rows)
	{
		if (RowY > Y + H - 50.f) { break; }
		if (Row.StartsWith(TEXT("#"))) { RowY += 6.f; DrawText(Row.RightChop(1), PR7Accent, X + 24.f, RowY, HeadFont()); RowY += 6.f; }
		else { DrawText(Row.RightChop(1), Row.StartsWith(TEXT("-")) ? PR7Pearl : PR7Dim, X + (Row.StartsWith(TEXT("-")) ? 24.f : 36.f), RowY, SmallFont()); }
		RowY += 19.f;
	}
	DrawKeyedCentered(TEXT("[L] Next"), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
}

void APWHUD::DrawMastery(const APWGameMode* GM, const APWPlayerState* PS)
{
	const UPWMasterySubsystem* Mastery = UPWMasterySubsystem::Get(this);
	const FPWMasteryZone* Zone = Mastery ? Mastery->Find(GM->GetZoneId()) : nullptr;
	const float W = 720.f, H = Zone ? 372.f : 210.f;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(56.f, (Canvas->ClipY - H) * 0.5f - 60.f);
	const FLinearColor Pearl = PR7Hex(0xE8E8EA, 1.f);
	DrawScreen(X, Y, W, H, Zone ? FString::Printf(TEXT("Zone Mastery  -  %s"), *GM->GetZoneName()) : FString(TEXT("Zone Mastery")));
	float RowY = Y + 46.f;
	int32 Mastered = 0, Logs = 0;
	if (Mastery)
	{
		for (const FPWMasteryZone& Each : Mastery->GetZones())
		{
			const FPWMasteryView Seen = UPWMasterySubsystem::View(Each, PS->GetMastery());
			Mastered += Seen.bMaster ? 1 : 0;
			Logs += PS->GetMastery().Receipts.Contains(UPWMasterySubsystem::Key(Each.Zone, TEXT("Opened"))) ? 1 : 0;
		}
	}
	if (!Zone)
	{
		DrawText(TEXT("No field log is kept for this zone yet."), PR7Dim, X + 24.f, RowY, SmallFont());
		RowY += 26.f;
		// The zones that do keep one, wherever the hero is.
		for (const FPWMasteryZone& Each : Mastery ? Mastery->GetZones() : TArray<FPWMasteryZone>())
		{
			const FPWMasteryView Seen = UPWMasterySubsystem::View(Each, PS->GetMastery());
			const bool bOpened = PS->GetMastery().Receipts.Contains(UPWMasterySubsystem::Key(Each.Zone, TEXT("Opened")));
			DrawText(Each.MasterTitle.Replace(TEXT("Master of "), TEXT("")), Pearl, X + 24.f, RowY, HeadFont());
			DrawText(!bOpened ? FString(TEXT("Not visited")) : Seen.bMaster ? FString(TEXT("Mastered")) : Seen.bAvailable ? FString(TEXT("Signature available")) : FString::Printf(TEXT("Discovering  -  %d%%"), Seen.Percent),
				bOpened ? PR7Orange : PR7Dim, X + 260.f, RowY, SmallFont());
			RowY += 22.f;
		}
	}
	else
	{
		const FPWMasteryView Seen = UPWMasterySubsystem::View(*Zone, PS->GetMastery());
		DrawText(Seen.bMaster ? FString(TEXT("MASTERED")) : Seen.bAvailable ? FString(TEXT("SIGNATURE AVAILABLE")) : FString::Printf(TEXT("DISCOVERING  -  %d%%"), Seen.Percent), PR7Accent, X + 24.f, RowY, HeadFont());
		RowY += 30.f;
		static const TCHAR* const What[] = { TEXT("Field Files read"), TEXT("Districts visited and plaques read"), TEXT("Chapters of the timeline restored"), TEXT("Regional stories finished") };
		for (int32 i = 0; i < EPWSeal::Num; ++i, RowY += 26.f)
		{
			// A word as well as a mark and a colour: never the colour alone.
			DrawText(Seen.bSeal[i] ? TEXT("[X] EARNED") : TEXT("[  ]"), Seen.bSeal[i] ? PR7Orange : PR7Dim, X + 24.f, RowY, SmallFont());
			DrawText(UPWMasterySubsystem::SealName(i), Pearl, X + 130.f, RowY, HeadFont());
			DrawText(FString::Printf(TEXT("%d / %d"), Seen.Have[i], Seen.Need[i]), Pearl, X + 280.f, RowY, SmallFont());
			DrawText(What[i], PR7Dim, X + 360.f, RowY, SmallFont());
		}
		RowY += 6.f;
		if (!Seen.Next.IsEmpty() && !Seen.bAvailable)
		{
			DrawText(TEXT("NEXT"), PR7Accent, X + 24.f, RowY, HeadFont());
			DrawText(Seen.Next, Pearl, X + 130.f, RowY, SmallFont());
		}
		RowY += 34.f;
		// The signature story, and the fifth seal that stays an outline until it is finished.
		DrawRect(PR7Hex(0xFFFFFF, 0.06f), X + 16.f, RowY - 6.f, W - 32.f, 74.f);
		DrawText(TEXT("SIGNATURE"), PR7Accent, X + 24.f, RowY, HeadFont());
		DrawText(Zone->SignatureName, Pearl, X + 130.f, RowY, HeadFont());
		const FString Door = Seen.bMaster ? FString(TEXT("Complete")) : Seen.bInProgress ? FString(TEXT("In progress  -  resume at the entrance"))
			: Seen.bAvailable ? FString(TEXT("Available  -  the entrance is open to you"))
			: Zone->IsGateLive() ? FString(TEXT("Locked  -  earn all four seals")) : FString(TEXT("Open to every hero for now: this zone's four-seal lock is not in force yet"));
		DrawText(Door, Seen.bMaster || Seen.bAvailable ? PR7Orange : PR7Dim, X + 130.f, RowY + 22.f, SmallFont());
		DrawText(Seen.bMaster ? TEXT("[X]") : TEXT("[  ]"), Seen.bMaster ? PR7Orange : PR7Dim, X + 24.f, RowY + 44.f, SmallFont());
		DrawText(Zone->MasterTitle, Seen.bMaster ? Pearl : PR7Dim, X + 130.f, RowY + 44.f, SmallFont());
		DrawText(FString::Printf(TEXT("Missed something? %s."), *Zone->Recovery), PR7Dim, X + 24.f, RowY + 80.f, SmallFont());
	}
	DrawKeyedCentered(FString::Printf(TEXT("Paragon of Worlds: %d mastered  -  %d field log%s open  -  10 planned      [L] Next"), Mastered, Logs, Logs == 1 ? TEXT("") : TEXT("s")), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
}

void APWHUD::DrawReading(const APWGameMode* GM)
{
	const FPWReading& Card = GM->GetReading();
	UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
	const FPWFieldRecord* Record = Files ? Files->FindByCanonical(Card.Record) : nullptr;
	// The portrait is muted until the file is complete. Without the picture the card is its words alone.
	UTexture2D* Face = Record ? Files->GetPortrait(*Record, Card.Level >= 5) : nullptr;
	if (UTexture2D* Whole = Record && Card.Level >= 5 ? Files->GetCard(*Record) : nullptr)
	{
		// A finished file is the collector's card itself. How they stand to the hero now is said beneath it, since the card cannot know.
		const float CardW = FMath::Min(Canvas->ClipX - 60.f, (Canvas->ClipY - 110.f) * Whole->GetSizeX() / FMath::Max(1, Whole->GetSizeY()));
		const float CardH = CardW * Whole->GetSizeY() / FMath::Max(1, Whole->GetSizeX());
		const float CardX = (Canvas->ClipX - CardW) * 0.5f, CardY = FMath::Max(20.f, (Canvas->ClipY - CardH) * 0.5f - 24.f);
		// (Over the whole screen: a collector's card is looked at, not played through.)
		DrawRect(PR7Screen(0.9f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
		DrawTexture(Whole, CardX, CardY, CardW, CardH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White);
		// The card was painted with "hostile" in its corner; whether that is so today is the line beneath, so the corner is blanked.
		DrawRect(PR7Hex(0x14161C, 1.f), CardX + CardW * 0.855f, CardY + CardH * 0.022f, CardW * 0.135f, CardH * 0.05f);
		DrawTextCentered(Card.Under, Canvas->ClipX * 0.5f, CardY + CardH + 8.f, PR7Orange, 1.f, SmallFont());
		DrawKeyedCentered(TEXT("[I] Close"), Canvas->ClipX * 0.5f, CardY + CardH + 28.f, PR7Dim, SmallFont());
		GM->NoteReadingShown();
		return;
	}
	const float FaceW = Face ? 190.f : 0.f;
	const float FaceH = Face ? FMath::Min(300.f, FaceW * Face->GetSizeY() / FMath::Max(1, Face->GetSizeX())) : 0.f;
	const float W = FMath::Min(Face ? 820.f : 640.f, Canvas->ClipX - 80.f);
	const float TextW = W - 48.f - (Face ? FaceW + 20.f : 0.f);
	// The text, broken into lines that fit: each with its colour.
	struct FRow { FString Text; FLinearColor Color; };
	TArray<FRow> Lines;
	auto Put = [this, &Lines, TextW](const FString& Text, const FLinearColor& Color, bool bGap)
	{
		if (Text.IsEmpty()) { return; }
		if (bGap && Lines.Num() > 0) { Lines.Add({ FString(), Color }); }
		TArray<FString> Wrapped;
		WrapText(Text, SmallFont(), TextW, Wrapped);
		for (const FString& Each : Wrapped) { Lines.Add({ Each, Color }); }
	};
	const FLinearColor Pearl = PR7Hex(0xE8E8EA, 1.f);
	for (const FString& Row : Card.Rows) { Put(Row, PR7Dim, false); }
	Put(Card.Body, Pearl, true);
	if (!Card.Intel.IsEmpty()) { Put(TEXT("COMBAT INTEL"), PR7Accent, true); Put(Card.Intel, Pearl, false); }
	if (!Card.Sealed.IsEmpty()) { Put(TEXT("CLASSIFIED"), PR7Accent, true); Put(Card.Sealed, Pearl, false); }
	Put(Card.Signed, PR7Orange, true);
	if (Record && Card.Level < 5) { Put(FString::Printf(TEXT("Level %d of 5. The rest of this file is not on record yet."), Card.Level), PR7Dim, true); }
	const float H = FMath::Max(104.f + Lines.Num() * 20.f, Face ? FaceH + 96.f : 0.f);
	const float X = (Canvas->ClipX - W) * 0.5f, Y = FMath::Max(30.f, Canvas->ClipY * 0.5f - H * 0.5f - 30.f);
	DrawScreen(X, Y, W, H, Card.Title);
	if (Face)
	{
		DrawRect(PR7Screen(1.f), X + 22.f, Y + 44.f, FaceW + 4.f, FaceH + 4.f);
		DrawTexture(Face, X + 24.f, Y + 46.f, FaceW, FaceH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White);
	}
	const float TextX = X + 24.f + (Face ? FaceW + 20.f : 0.f);
	// Hostile, ally and contact each have a mark and a word, not only a colour.
	DrawText(Card.Under, PR7Orange, TextX, Y + 44.f, SmallFont());
	float RowY = Y + 70.f;
	for (const FRow& Each : Lines)
	{
		if (!Each.Text.IsEmpty()) { DrawText(Each.Text, Each.Color, TextX, RowY, SmallFont()); }
		RowY += 20.f;
	}
	DrawKeyedCentered(Card.bFile ? TEXT("[I] Close") : TEXT("[E] Close"), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
	// Only now has it really been shown: this is what Zone Mastery counts.
	if (!Lines.IsEmpty() && !Card.Title.IsEmpty()) { GM->NoteReadingShown(); }
}

void APWHUD::DrawFiles(const APWPlayerState* PS, bool bZoneFiles)
{
	const UPWFieldFileSubsystem* Files = UPWFieldFileSubsystem::Get(this);
	// One page for the faction collections, one for the people a zone's mastery asks for.
	TArray<FPWFieldRecord> Records;
	for (const FPWFieldRecord& Each : Files ? Files->GetRecords() : TArray<FPWFieldRecord>())
	{
		if (Each.MasteryZone.IsNone() != bZoneFiles) { Records.Add(Each); }
	}
	const float W = FMath::Min(860.f, Canvas->ClipX - 40.f);
	const int32 PerColumn = FMath::Max(1, (Records.Num() + 1) / 2);
	const float Step = FMath::Clamp((Canvas->ClipY - 190.f) / PerColumn, 13.f, 19.f);
	const float H = 104.f + PerColumn * Step;
	const float X = (Canvas->ClipX - W) * 0.5f, Y = FMath::Max(24.f, (Canvas->ClipY - H) * 0.5f - 20.f);
	int32 Known = 0;
	for (const FPWFieldRecord& Each : Records) { Known += UPWFieldFileSubsystem::LevelOf(PS->GetMastery().Receipts, Each) > 0 ? 1 : 0; }
	DrawScreen(X, Y, W, H, FString::Printf(TEXT("%s  -  %d of %d identified"), bZoneFiles ? TEXT("Zone Files") : TEXT("Field Files"), Known, Records.Num()));
	for (int32 i = 0; i < Records.Num(); ++i)
	{
		const FPWFieldRecord& Each = Records[i];
		const int32 Level = UPWFieldFileSubsystem::LevelOf(PS->GetMastery().Receipts, Each);
		const float RowX = X + 24.f + (i / PerColumn) * (W * 0.5f - 12.f), RowY = Y + 48.f + (i % PerColumn) * Step;
		// Somebody not yet met is a number and nothing more; and where the number itself is a name, not even that.
		const bool bNamedId = !Each.MasteryZone.IsNone() && Level == 0;
		DrawText(bNamedId ? FString(TEXT("- - -")) : Each.Label.ToString(), Level > 0 ? PR7Orange : PR7Dim, RowX, RowY, SmallFont());
		const float NameX = RowX + (bZoneFiles ? 150.f : 62.f);
		DrawText(Level > 0 ? FString::Printf(TEXT("%s  -  %s"), *Each.Name, *Each.Division) : bNamedId ? FString::Printf(TEXT("%s  -  %s"), Each.Alias.IsEmpty() ? TEXT("Not yet identified") : *Each.Alias, *Each.Zone) : FString(TEXT("Not yet identified")),
			Level > 0 ? PR7Pearl : PR7Dim, NameX, RowY, SmallFont());
		if (Level > 0) { DrawText(FString::Printf(TEXT("%d / 5"), Level), PR7Dim, RowX + W * 0.5f - 90.f, RowY, SmallFont()); }
	}
	DrawKeyedCentered(bZoneFiles ? TEXT("[L] Close      Longstrike's file is with FIRST NATION's, as FN-12") : TEXT("[L] Next      Select someone and press [I] to open their file"), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
}

void APWHUD::DrawMap(const APWPlayerCharacter* Hero, const APWGameMode* GM, const APWPlayerState* PS)
{
	// What goes on the map: where the gangs hang out, the contact, the places to find, the mission, the hero.
	struct FPin
	{
		FVector Where;
		FString Label;
		FLinearColor Color;
		int32 Shape; // 0 square, 1 diamond, 2 ring
	};
	TArray<FPin> Pins;
	const FLinearColor ScrapRed(0.95f, 0.3f, 0.25f), GiltGold(1.f, 0.82f, 0.25f), HollowGreen(0.5f, 1.f, 0.3f), Quiet(0.6f, 0.6f, 0.6f);
	const FLinearColor Gold = PR7Accent; // (name kept from the old gold chrome)

	for (TActorIterator<APWEnemySpawnGroup> It(GetWorld()); It; ++It)
	{
		if (!It->HasSpawned() || It->IsIndoor())
		{
			continue;
		}
		FLinearColor Color = Quiet;
		int32 Alive = 0;
		for (const TWeakObjectPtr<APWEnemyCharacter>& M : It->GetMembers())
		{
			if (M.IsValid() && !M->IsDead())
			{
				++Alive;
				Color = M->GetFaction() == EPWFaction::Hollow ? HollowGreen : M->GetFaction() == EPWFaction::Gilt ? GiltGold : ScrapRed;
			}
		}
		const FString Place = It->GetLocationName().ToString();
		Pins.Add({ It->GetActorLocation(), Alive > 0 ? Place : (Place.IsEmpty() ? FString() : Place + TEXT(" (quiet)")), Color, 1 });
	}
	for (const TWeakObjectPtr<APWExplorationMarker>& Marker : GM->GetExplorationMarkers())
	{
		if (Marker.IsValid())
		{
			const bool bFound = PS && PS->HasPlace(Marker->GetPlaceIndex());
			Pins.Add({ Marker->GetFootLocation(), bFound ? Marker->GetPlaceName() : FString(TEXT("?")), bFound ? FLinearColor(0.4f, 0.9f, 1.f) : FLinearColor(0.4f, 0.9f, 1.f, 0.55f), 0 });
		}
	}
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		Pins.Add({ It->GetActorLocation(), It->GetContactName().ToString(), FLinearColor(0.3f, 1.f, 0.5f), 0 });
	}
	for (const TWeakObjectPtr<APWTransitStop>& Stop : GM->GetTransitStops())
	{
		if (Stop.IsValid())
		{
			Pins.Add({ Stop->GetActorLocation(), FString::Printf(TEXT("LINE TO %s"), *Stop->GetDestinationName().ToUpper()), PR7Orange, 0 });
		}
	}
	for (const FPWZoneAnchor& Spot : GM->GetZoneAnchors())
	{
		if (Spot.Kind == EPWAnchorKind::Landmark && !Spot.Label.IsEmpty())
		{
			Pins.Add({ Spot.Location, Spot.Label, FLinearColor(0.4f, 0.9f, 1.f), 0 });
		}
	}
	if (GM->HasEvent() || GM->GetEventMonster())
	{
		Pins.Add({ GM->GetEventLocation(), GM->IsRiftOpen() ? TEXT("RIFT") : GM->IsRobbery() ? TEXT("ROBBERY") : GM->IsMonsterEvent() ? TEXT("GIANT MONSTER") : TEXT("STREET EVENT"), FLinearColor(1.f, 0.55f, 0.15f), 2 });
	}
	if (const AActor* Objective = GM->GetObjectiveActor())
	{
		Pins.Add({ Objective->GetActorLocation(), TEXT("MISSION"), Gold, 2 });
	}
	LastMapMarkers = Pins.Num();

	// Fit everything, and the hero, in a square with some air around it. North (world +X) is up.
	FBox2D Bounds(ForceInit);
	Bounds += FVector2D(Hero->GetActorLocation());
	for (const FPin& Pin : Pins)
	{
		Bounds += FVector2D(Pin.Where);
	}
	const FVector2D Mid = Bounds.GetCenter();
	const float HalfSpan = FMath::Max3(static_cast<float>(Bounds.GetExtent().X), static_cast<float>(Bounds.GetExtent().Y), 2000.f) + 1200.f;

	const float Size = FMath::Min(Canvas->ClipY - 302.f, 480.f); // (ends above the second power tray on a 720-line screen)
	const float X = (Canvas->ClipX - Size) * 0.5f, Y = 78.f;
	DrawScreen(X - 12.f, Y - 42.f, Size + 24.f, Size + 88.f, GM->IsCityZone() ? FString(TEXT("City map")) : GM->GetZoneName() + TEXT(" map"));
	DrawRect(PR7Hex(0x151217), X, Y, Size, Size); // the family's widget grey

	// A faint grid every 20 m, so distances can be judged.
	const float Scale = Size / (HalfSpan * 2.f); // pixels per world unit
	for (float G = FMath::CeilToFloat((Mid.X - HalfSpan) / 2000.f) * 2000.f; G < Mid.X + HalfSpan; G += 2000.f)
	{
		const float LY = Y + Size * 0.5f - (G - Mid.X) * Scale;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.07f), X, LY, Size, 1.f);
	}
	for (float G = FMath::CeilToFloat((Mid.Y - HalfSpan) / 2000.f) * 2000.f; G < Mid.Y + HalfSpan; G += 2000.f)
	{
		const float LX = X + Size * 0.5f + (G - Mid.Y) * Scale;
		DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.07f), LX, Y, 1.f, Size);
	}
	DrawText(TEXT("N"), FLinearColor(1.f, 1.f, 1.f, 0.7f), X + Size - 16.f, Y + 4.f, SmallFont());
	DrawText(TEXT("grid: 20 m"), PR7Dim, X + 6.f, Y + Size - 18.f, SmallFont());

	auto ToMap = [&](const FVector& World)
	{
		return FVector2D(X + Size * 0.5f + (World.Y - Mid.Y) * Scale, Y + Size * 0.5f - (World.X - Mid.X) * Scale);
	};
	// Labels step down a line at a time until they are clear of the ones already placed.
	TArray<FBox2D> Taken;
	auto Label = [&](const FString& Text, float CX, float LabelY, const FLinearColor& Color)
	{
		float LW = 0.f, LH = 0.f;
		GetTextSize(Text, LW, LH, SmallFont());
		const float HalfW = LW * 0.5f + 2.f;
		for (int32 Try = 0; Try < 5; ++Try, LabelY += 13.f)
		{
			const FBox2D Box(FVector2D(CX - HalfW, LabelY), FVector2D(CX + HalfW, LabelY + 12.f));
			if (!Taken.ContainsByPredicate([&Box](const FBox2D& Other) { return Other.Intersect(Box); }))
			{
				Taken.Add(Box);
				break;
			}
		}
		DrawTextCentered(Text, CX, LabelY, Color, 1.f, SmallFont());
	};
	for (const FPin& Pin : Pins)
	{
		const FVector2D P = ToMap(Pin.Where);
		if (Pin.Shape == 2)
		{
			const float R = 12.f;
			for (int32 i = 0; i < 32; ++i)
			{
				const float A0 = 2.f * PI * i / 32, A1 = 2.f * PI * (i + 1) / 32;
				DrawLine(P.X + FMath::Cos(A0) * R, P.Y + FMath::Sin(A0) * R, P.X + FMath::Cos(A1) * R, P.Y + FMath::Sin(A1) * R, Pin.Color, 2.5f);
			}
		}
		else if (Pin.Shape == 1)
		{
			DrawDiamond(P, 6.f, Pin.Color);
		}
		else
		{
			DrawDisc(P, 5.f, Pin.Color);
		}
		if (!Pin.Label.IsEmpty())
		{
			Label(Pin.Label, P.X, P.Y + (Pin.Shape == 2 ? 14.f : 8.f), Pin.Color);
		}
	}

	// The hero: an arrowhead pointing the way they face.
	{
		const FVector2D P = ToMap(Hero->GetActorLocation());
		const float Yaw = FMath::DegreesToRadians(Hero->GetActorRotation().Yaw);
		const FVector2D Fwd(FMath::Sin(Yaw), -FMath::Cos(Yaw)); // world +X is up on the map
		const FVector2D Side(-Fwd.Y, Fwd.X);
		const FVector2D Tip = P + Fwd * 11.f, L = P - Fwd * 7.f + Side * 7.f, Rr = P - Fwd * 7.f - Side * 7.f;
		DrawTriangle(Tip, L, P - Fwd * 3.f, FLinearColor::White);
		DrawTriangle(Tip, P - Fwd * 3.f, Rr, FLinearColor(0.8f, 0.8f, 0.8f));
		Label(TEXT("YOU"), P.X, P.Y + 12.f, FLinearColor::White);
	}

	// Legend.
	const float LY = Y + Size + 8.f;
	float LX = X;
	auto Legend = [&](const FString& Text, const FLinearColor& Color)
	{
		DrawDisc(FVector2D(LX + 4.f, LY + 8.f), 4.5f, Color);
		DrawText(Text, FLinearColor(0.85f, 0.85f, 0.85f), LX + 12.f, LY, SmallFont());
		float TW = 0.f, TH = 0.f;
		GetTextSize(Text, TW, TH, SmallFont());
		LX += 24.f + TW;
	};
	Legend(TEXT("Scrap Gang"), ScrapRed);
	Legend(TEXT("Gilt Circle"), GiltGold);
	Legend(TEXT("Hollow"), HollowGreen);
	Legend(TEXT("Contact"), FLinearColor(0.3f, 1.f, 0.5f));
	Legend(TEXT("Place"), FLinearColor(0.4f, 0.9f, 1.f));
	Legend(TEXT("Mission"), Gold);
	DrawKeyedCentered(TEXT("[M] Close"), X + Size * 0.5f, LY + 18.f, PR7Dim, SmallFont());
}

void APWHUD::DrawRadar(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	const APlayerController* PC = GetOwningPlayerController();
	if (!PC || !Hero)
	{
		return;
	}
	const float R = 72.f;
	const FVector2D Center(Canvas->ClipX - 24.f - R, 100.f + R);
	const float Range = 4500.f; // world units from centre to rim
	const float Yaw = FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
	const FVector Origin = Hero->GetActorLocation();

	// World offset -> radar position, "up" on the radar = where the camera looks.
	auto ToRadar = [&](const FVector& World, bool bClampToRim, bool& bOutInside)
	{
		const FVector D = World - Origin;
		const float Fwd = D.X * FMath::Cos(Yaw) + D.Y * FMath::Sin(Yaw);
		const float Right = -D.X * FMath::Sin(Yaw) + D.Y * FMath::Cos(Yaw);
		FVector2D P(Right / Range * R, -Fwd / Range * R);
		bOutInside = P.SizeSquared() <= FMath::Square(R - 3.f);
		if (!bOutInside && bClampToRim)
		{
			P = P.GetSafeNormal() * (R - 3.f);
		}
		return Center + P;
	};
	auto Dot = [this](const FVector2D& P, float Size, const FLinearColor& Color)
	{
		DrawDisc(P, Size * 0.5f + 1.5f, FLinearColor(0.f, 0.f, 0.f, 0.7f));
		DrawDisc(P, Size * 0.5f + 0.5f, Color);
	};

	// Disc and rim, a ring at half range, the way the camera looks, and north.
	DrawDisc(Center, R, PR7Hex(0x0C0A0D, 0.72f));
	DrawDisc(Center, R * 0.5f, FLinearColor(1.f, 1.f, 1.f, 0.12f), true);
	DrawTriangle(Center, Center + FVector2D(-0.42f, -0.88f) * R, Center + FVector2D(0.42f, -0.88f) * R, FLinearColor(1.f, 1.f, 1.f, 0.06f));
	DrawDisc(Center, R, bComic ? InkBlack : PR7Hex(0xB8B8BE, 0.75f), true);
	{
		const FVector2D North = Center + FVector2D(-FMath::Sin(Yaw), -FMath::Cos(Yaw)) * (R - 9.f);
		float NW = 0.f, NH = 0.f;
		GetTextSize(TEXT("N"), NW, NH, HeadFont());
		DrawText(TEXT("N"), PR7Orange, North.X - NW * 0.5f, North.Y - NH * 0.5f, HeadFont());
	}

	bool bInside = false;
	const int32 HeroLevel = Hero->GetCharacterLevel();
	const APWCharacterBase* Target = Hero->GetCurrentTarget();
	for (TActorIterator<APWEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		const FVector2D P = ToRadar(It->GetActorLocation(), false, bInside);
		if (bInside)
		{
			const bool bBig = It->GetRank() != EPWEnemyRank::MeleeMinion && It->GetRank() != EPWEnemyRank::RangedMinion;
			// Allies (a familiar, a turned villain) show as friendly blue, not as a threat.
			Dot(P, bBig ? 7.f : 4.f, (It->IsSummoned() || It->IsConfused()) ? FLinearColor(0.4f, 0.8f, 1.f) : GetConColor(It->GetCharacterLevel(), HeroLevel));
			if (*It == Target)
			{
				DrawFrame(P.X - 7.f, P.Y - 7.f, 14.f, 14.f, FLinearColor(1.f, 1.f, 0.4f), 1.f);
			}
		}
	}
	for (TActorIterator<APWContactNPC> It(GetWorld()); It; ++It)
	{
		Dot(ToRadar(It->GetActorLocation(), true, bInside), 6.f, FLinearColor(0.4f, 1.f, 0.5f));
	}
	if (const AActor* Objective = GM ? GM->GetObjectiveActor() : nullptr)
	{
		const FVector2D P = ToRadar(Objective->GetActorLocation(), true, bInside);
		DrawDiamond(P, 5.f, FLinearColor(1.f, 0.85f, 0.2f));
	}

	if (GM && GM->HasEvent())
	{
		const FVector2D P = ToRadar(GM->GetEventLocation(), true, bInside);
		DrawDiamond(P, 6.f, GM->IsMonsterEvent() ? FLinearColor(1.f, 0.35f, 0.15f) : FLinearColor(1.f, 0.6f, 0.2f));
	}

	// The hero: a small arrowhead pointing up.
	DrawTriangle(Center + FVector2D(0.f, -7.f), Center + FVector2D(5.f, 5.f), Center + FVector2D(0.f, 2.f), FLinearColor(0.85f, 0.85f, 0.85f));
	DrawTriangle(Center + FVector2D(0.f, -7.f), Center + FVector2D(0.f, 2.f), Center + FVector2D(-5.f, 5.f), FLinearColor::White);
}

void APWHUD::DrawCreate(const APWPlayerState* PS)
{
	// On the left, clear of the hero in the middle of the screen: the costume has to be seen while it is chosen.
	const float W = 470.f;
	const float X = 24.f;
	const float Y = 186.f;
	const FLinearColor Grey(0.8f, 0.8f, 0.8f);
	struct FChoice { const TCHAR* Key; const TCHAR* Label; FString Value; FString Note; };
	const FChoice Choices[] = {
		{ TEXT("I"), TEXT("Archetype"), APWPlayerState::GetArchetypeName(PS->GetArchetype()), APWPlayerState::GetArchetypeSummary(PS->GetArchetype()) },
		{ TEXT("F5"), TEXT("Power set"), APWPlayerState::GetPowerSetName(PS->GetPowerSet()), APWPlayerState::GetPowerSetSummary(PS->GetPowerSet()) },
		{ TEXT("F6"), TEXT("Costume"), FString::Printf(TEXT("%s  (%d of %d)"), *APWPlayerState::GetCostumeName(PS->GetCostume()), PS->GetCostume() + 1, APWPlayerState::GetNumCostumes()),
			FString(TEXT("turn the camera with the mouse to look at your hero")) },
	};
	// Measure first: the notes wrap, so the panel's height depends on the choices.
	TArray<TArray<FString>> Notes;
	float H = 50.f;
	for (const FChoice& Choice : Choices)
	{
		TArray<FString>& Rows = Notes.AddDefaulted_GetRef();
		WrapText(Choice.Note, SmallFont(), W - 84.f, Rows);
		H += 26.f + 18.f * Rows.Num() + 10.f;
	}
	const FString Footer = TEXT("You can change all of this later on the hero screen (P). Archetype and power set are free only at level 1.");
	TArray<FString> FooterRows;
	WrapText(Footer, SmallFont(), W - 40.f, FooterRows);
	H += 30.f + 18.f * FooterRows.Num() + 10.f;

	DrawScreen(X, Y, W, H, TEXT("Create your hero"));
	float RowY = Y + 48.f;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Choices); ++i)
	{
		DrawKeyed(FString::Printf(TEXT("[%s]"), Choices[i].Key), X + 20.f, RowY, PR7Orange, HeadFont());
		DrawText(Choices[i].Label, PR7Dim, X + 64.f, RowY + 1.f, MediumFont());
		DrawText(Choices[i].Value, FLinearColor::White, X + 156.f, RowY, HeadFont());
		RowY += 26.f;
		for (const FString& Row : Notes[i])
		{
			DrawText(Row, Grey, X + 64.f, RowY, SmallFont());
			RowY += 18.f;
		}
		RowY += 10.f;
	}
	DrawKeyed(TEXT("[Enter]"), X + 20.f, RowY, PR7Orange, HeadFont());
	DrawText(TEXT("Start"), PR7Pearl, X + 100.f, RowY, MediumFont());
	RowY += 30.f;
	for (const FString& Row : FooterRows)
	{
		DrawText(Row, PR7Dim, X + 20.f, RowY, SmallFont());
		RowY += 18.f;
	}
}

void APWHUD::DrawInfo(const APWPlayerCharacter* Hero, const APWPlayerState* PS)
{
	// What can be changed on the left, the record on the right, badges in two columns underneath.
	const float W = 860.f;
	const bool bCostumes = APWPlayerState::GetNumCostumes() > 1;
	const int32 BadgeRows = (APWPlayerState::NumBadges + 1) / 2;
	const float RowB = 20.f;
	// The longest descriptions take a second line, and the panel grows by it.
	const float NoteW = W - 264.f - 152.f - 10.f;
	TArray<FString> Notes[2];
	WrapText(APWPlayerState::GetArchetypeSummary(PS->GetArchetype()), SmallFont(), NoteW, Notes[0]);
	WrapText(APWPlayerState::GetPowerSetSummary(PS->GetPowerSet()), SmallFont(), NoteW, Notes[1]);
	const float Extra = 16.f * (FMath::Max(0, Notes[0].Num() - 1) + FMath::Max(0, Notes[1].Num() - 1));
	const float H = 322.f + Extra + RowB * BadgeRows;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(36.f, (Canvas->ClipY - H) * 0.5f - 20.f); // (under the one message line at the top)
	const FLinearColor Grey(0.8f, 0.8f, 0.8f);

	DrawScreen(X, Y, W, H, FString::Printf(TEXT("%s  -  Level %d"), *PS->GetTitledName(Hero->GetCharacterName().ToString()), PS->GetHeroLevel()));

	// Left: the choices, each with its key.
	float RowY = Y + 50.f;
	auto Choice = [&](const TCHAR* Key, const TCHAR* Label, const FString& Value, const TArray<FString>& Note)
	{
		DrawKeyed(FString::Printf(TEXT("[%s]"), Key), X + 24.f, RowY, PR7Dim, HeadFont());
		DrawText(Label, PR7Dim, X + 62.f, RowY + 1.f, MediumFont());
		DrawText(Value, FLinearColor::White, X + 152.f, RowY, HeadFont());
		for (int32 i = 0; i < Note.Num(); ++i) { DrawText(Note[i], Grey, X + 152.f, RowY + 19.f + 16.f * i, SmallFont()); }
		RowY += 30.f + 16.f * Note.Num();
	};
	const int32 Cost = PS->GetArchetypeChangeCost();
	const FString Price = Cost > 0 ? FString::Printf(TEXT("   (a change costs %s)"), *FText::AsNumber(Cost).ToString()) : FString();
	Choice(TEXT("I"), TEXT("Archetype"), APWPlayerState::GetArchetypeName(PS->GetArchetype()) + Price, Notes[0]);
	Choice(TEXT("F5"), TEXT("Power set"), APWPlayerState::GetPowerSetName(PS->GetPowerSet()) + Price, Notes[1]);
	if (bCostumes)
	{
		Choice(TEXT("F6"), TEXT("Costume"), FString::Printf(TEXT("%s  (%d of %d)"), *APWPlayerState::GetCostumeName(PS->GetCostume()), PS->GetCostume() + 1, APWPlayerState::GetNumCostumes()), {});
	}
	{
		int32 Earned = 0;
		for (int32 i = 1; i < APWPlayerState::NumTitles; ++i) { Earned += PS->HasTitle(i) ? 1 : 0; }
		const FString Title = PS->GetTitle() == 0 ? FString(TEXT("None")) : FString(APWPlayerState::GetTitleName(PS->GetTitle()));
		Choice(TEXT("U"), TEXT("Title"), FString::Printf(TEXT("%s  (%d of %d earned)"), *Title, Earned, APWPlayerState::NumTitles - 1), {});
		const int32 N = PS->GetNotoriety();
		const int32 Lv = APWPlayerState::GetNotorietyLevelBonus(N), Ex = APWPlayerState::GetNotorietyExtraMinions(N);
		Choice(TEXT("O"), TEXT("Notoriety"), APWPlayerState::GetNotorietyName(N), { FString::Printf(TEXT("villains +%d level%s, +%d per group"), Lv, Lv == 1 ? TEXT("") : TEXT("s"), Ex) });
	}

	// Right: the record.
	const float SX = X + W - 264.f, SW = 240.f;
	float StatY = Y + 48.f;
	auto Stat = [&](const TCHAR* Label, int32 Number)
	{
		const FString Value = FText::AsNumber(Number).ToString();
		float VW = 0.f, VH = 0.f;
		GetTextSize(Value, VW, VH, HeadFont());
		DrawText(Label, Grey, SX + 12.f, StatY + 8.f, SmallFont());
		DrawText(Value, FLinearColor::White, SX + SW - 12.f - VW, StatY + 7.f, HeadFont());
		StatY += 27.f;
	};
	DrawRounded(SX, StatY - 2.f, SW, 6 * 27.f + 10.f, PR7Hex(0x1D1820, 0.9f));
	Stat(TEXT("Villains defeated"), PS->GetDefeats());
	Stat(TEXT("Bosses defeated"), PS->GetBossDefeats());
	Stat(TEXT("Missions completed"), PS->GetMissionsCompleted());
	Stat(TEXT("Influence"), PS->GetInfluence());
	Stat(TEXT("XP debt"), PS->GetXPDebt());
	Stat(TEXT("Patrol XP (+50% until used)"), PS->GetPatrolXP());

	RowY = Y + 262.f + Extra;
	DrawText(FString::Printf(TEXT("BADGES  %d / %d"), PS->GetBadgeCount(), APWPlayerState::NumBadges), PR7Accent, X + 24.f, RowY, HeadFont());
	RowY += 24.f;
	for (int32 i = 0; i < APWPlayerState::NumBadges; ++i)
	{
		const bool bHas = PS->HasBadge(i);
		const float BX = X + 24.f + (i / BadgeRows) * (W - 24.f) * 0.5f;
		const float BY = RowY + (i % BadgeRows) * RowB;
		if (bHas) { DrawDiamond(FVector2D(BX + 7.f, BY + 8.f), 6.f, PR7Accent); }
		else { DrawDisc(FVector2D(BX + 7.f, BY + 8.f), 4.f, FLinearColor(1.f, 1.f, 1.f, 0.16f)); }
		DrawText(APWPlayerState::GetBadgeName(i), bHas ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f), BX + 24.f, BY, SmallFont());
		DrawText(APWPlayerState::GetBadgeRequirement(i), bHas ? Grey : FLinearColor(0.5f, 0.5f, 0.5f), BX + 140.f, BY, SmallFont());
	}
	DrawKeyedCentered(TEXT("[P] Close"), X + W * 0.5f, Y + H - 24.f, PR7Dim, SmallFont());
}
