#include "UI/PWHUD.h"
#include "Actors/PWHostage.h"
#include "GAS/PWPlayerPowers.h"
#include "AI/PWEnemyAIController.h"
#include "Actors/PWMissionObject.h"
#include "Actors/PWExplorationMarker.h"
#include "Characters/PWAllyCharacter.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "AI/PWEnemySpawnGroup.h"
#include "Characters/PWEnemyCharacter.h"
#include "Characters/PWPlayerCharacter.h"
#include "Game/PWContactNPC.h"
#include "Game/PWGameMode.h"
#include "Game/PWPlayerState.h"
#include "GAS/PWGameplayAbility.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "UI/PWHUDArt.h"
#include "Actors/PWCityLook.h"
#include "CanvasItem.h"
#include "TextureResource.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"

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
	const FLinearColor PanelColor = PR7Hex(0x0C0A0D, 0.72f); // small HUD panels
	const FLinearColor InkBlack(0.f, 0.f, 0.f, 1.f);          // comic outlines
	const FLinearColor PR7Onyx = PR7Hex(0x0C0A0D);           // text on pearl caption boxes
	float InkHash(int32 I, int32 Seed) { return FMath::Frac(FMath::Sin(I * 12.9898f + Seed * 78.233f) * 43758.5453f); }
	const FLinearColor HealthColor(0.15f, 0.8f, 0.25f);
	const FLinearColor EnduranceColor(0.2f, 0.45f, 1.f);
	const FLinearColor XPColor(0.85f, 0.7f, 0.15f);
	const FLinearColor EnemyHealthColor(0.85f, 0.15f, 0.15f);
}

UFont* APWHUD::SmallFont() const { return GEngine->GetSmallFont(); }
UFont* APWHUD::MediumFont() const { return GEngine->GetMediumFont(); }
UFont* APWHUD::LargeFont() const { return GEngine->GetLargeFont(); }

void APWHUD::DrawHUD()
{
	Super::DrawHUD();
	bComic = IsComic();
	if (!Canvas)
	{
		return;
	}

	// Everything below is laid out for 1280x720. On a smaller viewport draw through a scale transform and
	// pretend the canvas is that big, so nothing overlaps. On a much bigger one (1440p, 4K) draw two or three
	// times as large, so the text does not shrink to nothing; in between (1080p) the HUD is drawn as it is,
	// which keeps the text sharp.
	const float RealClipX = Canvas->ClipX, RealClipY = Canvas->ClipY;
	const float Fit = FMath::Min(RealClipX / 1280.f, RealClipY / 720.f);
	HudScale = Fit < 1.f ? FMath::Max(Fit, 0.4f) : (Fit >= 1.75f ? FMath::Min(FMath::FloorToFloat(Fit + 0.25f), 3.f) : 1.f);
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
		DrawNameplates(Hero);
		DrawFloatingText(RenderDelta);
		if (!Hero->IsDead())
		{
			DrawCrosshair(Hero->GetAimedEnemy() != nullptr);
		}
		DrawTargetWindow(Hero);
		DrawVitals(Hero, PS);
		DrawHotbar(Hero, PS);
		DrawInspirations(PS);
		DrawCombatLog();
		DrawRadar(Hero, GM);
		DrawInteractPrompt(Hero, GM);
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
		DrawJournal(GM, PS);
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
		DrawText(TEXT("H - controls"), PR7Hex(0xE8E8EA, 0.8f), 24.f, Canvas->ClipY - 28.f, SmallFont());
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

void APWHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill, const FString& Label)
{
	DrawRect(PanelColor, X, Y, W, H);
	const float FillW = (W - 4.f) * FMath::Clamp(Fraction, 0.f, 1.f);
	if (UTexture2D* Art = GetBarArt())
	{
		// The empty part keeps a faint trace of the bar's colour, so its full length reads at a glance.
		DrawRect(FLinearColor(Fill.R * 0.12f, Fill.G * 0.12f, Fill.B * 0.12f, 0.8f), X + 2.f, Y + 2.f, W - 4.f, H - 4.f);
		if (FillW > 0.f) { DrawTexture(Art, X + 2.f, Y + 2.f, FillW, H - 4.f, 0.f, 0.f, 1.f, 1.f, Fill); }
		if (FillW > 2.f && Fraction < 0.995f) { DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.55f), X + 2.f + FillW - 1.5f, Y + 2.f, 1.5f, H - 4.f); }
		DrawFrame(X, Y, W, H, PR7Hex(0x3A343E, 0.9f), 1.f);
	}
	else
	{
		DrawRect(Fill, X + 2.f, Y + 2.f, FillW, H - 4.f);
	}
	if (!Label.IsEmpty())
	{
		if (H >= 18.f) { DrawText(Label, FLinearColor(0.f, 0.f, 0.f, 0.7f), X + 7.f, Y + (H - 12.f) * 0.5f + 1.f, SmallFont()); }
		DrawText(Label, FLinearColor::White, X + 6.f, Y + (H - 12.f) * 0.5f, SmallFont());
	}
}

void APWHUD::DrawTextCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale, UFont* Font)
{
	UFont* UseFont = Font ? Font : MediumFont();
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, UseFont, Scale);
	DrawText(Text, Color, CenterX - W * 0.5f, Y, UseFont, Scale);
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
	float Y = 24.f;

	const int32 Level = PS ? PS->GetHeroLevel() : 1;
	const FString HeroName = PS ? PS->GetTitledName(Hero->GetCharacterName().ToString()) : Hero->GetCharacterName().ToString();
	const FString NameLine = FString::Printf(TEXT("%s   Level %d"), *HeroName, Level);
	DrawText(NameLine, FLinearColor::White, X, Y, MediumFont());
	if (PS)
	{
		const FString Wealth = FString::Printf(TEXT("Influence %s   Badges %d/%d"), *FText::AsNumber(PS->GetInfluence()).ToString(), PS->GetBadgeCount(), APWPlayerState::NumBadges);
		float TW = 0.f, TH = 0.f, NameW = 0.f, NameH = 0.f;
		GetTextSize(Wealth, TW, TH, SmallFont());
		GetTextSize(NameLine, NameW, NameH, MediumFont());
		// Right-aligned over the bars, unless a long title needs the room: then it follows the name.
		DrawText(Wealth, FLinearColor(1.f, 0.85f, 0.4f), FMath::Max(X + W - TW, X + NameW + 18.f), Y + 4.f, SmallFont());
	}
	Y += 26.f;

	DrawBar(X, Y, W, 22.f, Hero->GetMaxHealth() > 0.f ? Hero->GetHealth() / Hero->GetMaxHealth() : 0.f, HealthColor,
		FString::Printf(TEXT("Health %d / %d"), FMath::RoundToInt(Hero->GetHealth()), FMath::RoundToInt(Hero->GetMaxHealth())));
	Y += 26.f;

	DrawBar(X, Y, W, 22.f, Hero->GetMaxEndurance() > 0.f ? Hero->GetEndurance() / Hero->GetMaxEndurance() : 0.f, EnduranceColor,
		FString::Printf(TEXT("Endurance %d / %d"), FMath::RoundToInt(Hero->GetEndurance()), FMath::RoundToInt(Hero->GetMaxEndurance())));
	Y += 26.f;

	if (PS)
	{
		const bool bMax = PS->IsMaxLevel();
		const float Fraction = bMax ? 1.f : static_cast<float>(PS->GetXP()) / FMath::Max(1, PS->GetXPForNextLevel());
		DrawBar(X, Y, W, 14.f, Fraction, XPColor,
			bMax ? FString(TEXT("MAX LEVEL"))
				: (PS->GetXPDebt() > 0
					? FString::Printf(TEXT("XP %d / %d   (debt %d)"), PS->GetXP(), PS->GetXPForNextLevel(), PS->GetXPDebt())
					: PS->GetPatrolXP() > 0
						? FString::Printf(TEXT("XP %d / %d   (patrol +%d)"), PS->GetXP(), PS->GetXPForNextLevel(), PS->GetPatrolXP())
						: FString::Printf(TEXT("XP %d / %d"), PS->GetXP(), PS->GetXPForNextLevel())));
	}

	Y += 22.f;
	if (Hero->IsFlying())
	{
		DrawText(TEXT("FLYING  (Space up / C down)"), FLinearColor(0.4f, 0.9f, 1.f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsStunned())
	{
		DrawText(TEXT("HELD - you cannot move or act"), FLinearColor(1.f, 0.9f, 0.3f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsPoisonImmune())
	{
		DrawText(FString::Printf(TEXT("PURGED  poison protection  (%.0fs)"), Hero->GetPoisonImmunityLeft()), FLinearColor(0.2f, 0.9f, 0.8f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsPoisoned())
	{
		DrawText(FString::Printf(TEXT("POISONED  losing health  (%ds)"), Hero->GetPoisonSecondsLeft()), FLinearColor(0.5f, 1.f, 0.3f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsVeiled())
	{
		DrawText(TEXT("VEILED  next hit is an ambush"), FLinearColor(0.8f, 0.7f, 1.f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsPowerActive(UPWAbility_MindfireAura::StaticClass()))
	{
		DrawText(TEXT("MINDFIRE AURA  burning nearby villains"), FLinearColor(1.f, 0.55f, 0.9f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetSlowRemaining() > 0.f)
	{
		DrawText(FString::Printf(TEXT("SLOWED  -%d%% speed  (%ds)"), FMath::RoundToInt((1.f - Hero->GetSlowFactor()) * 100.f), FMath::CeilToInt(Hero->GetSlowRemaining())), FLinearColor(1.f, 0.9f, 0.3f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetStunImmunityRemaining() > 0.f)
	{
		DrawText(FString::Printf(TEXT("BREAK FREE  hold protection  (%ds)"), FMath::CeilToInt(Hero->GetStunImmunityRemaining())), FLinearColor(1.f, 0.9f, 0.3f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetDodgeRemaining() > 0.f)
	{
		DrawText(FString::Printf(TEXT("LUCKY BREAK  villains miss more  (%ds)"), FMath::CeilToInt(Hero->GetDodgeRemaining())), FLinearColor(0.72f, 0.5f, 1.f), X, Y, SmallFont());
		Y += 18.f;
	}
	for (TActorIterator<APWAllyCharacter> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead() && It->GetAllyOwner() == Hero)
		{
			DrawText(FString::Printf(TEXT("PSIONIC ECHO  %d%% health  (%ds)"), FMath::RoundToInt(100.f * It->GetHealth() / FMath::Max(1.f, It->GetMaxHealth())), FMath::CeilToInt(It->GetTimeRemaining())),
				FLinearColor(0.6f, 0.5f, 1.f), X, Y, SmallFont());
			Y += 18.f;
		}
	}
	if (Hero->IsResting())
	{
		DrawText(TEXT("RESTING  (recovering - move or R to stop)"), FLinearColor(0.5f, 1.f, 0.6f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->IsSprinting() && !Hero->IsFlying())
	{
		DrawText(TEXT("SPRINT  (Shift to stop)"), FLinearColor(1.f, 0.9f, 0.5f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetDamageBoostRemaining() > 0.f)
	{
		DrawText(FString::Printf(TEXT("DAMAGE BOOST  +%d%%  (%ds)"), FMath::RoundToInt((Hero->GetDamageMultiplier() / (1.f + APWCharacterBase::ResonancePerStack * Hero->GetResonanceStacks()) - 1.f) * 100.f), FMath::CeilToInt(Hero->GetDamageBoostRemaining())),
			FLinearColor(1.f, 0.4f, 0.3f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetResonanceStacks() > 0)
	{
		DrawText(FString::Printf(TEXT("RESONANCE  +%d%% damage  x%d  (%ds)"), FMath::RoundToInt(APWCharacterBase::ResonancePerStack * Hero->GetResonanceStacks() * 100.f), Hero->GetResonanceStacks(), FMath::CeilToInt(Hero->GetResonanceRemaining())),
			FLinearColor(1.f, 0.55f, 0.35f), X, Y, SmallFont());
		Y += 18.f;
	}
	if (Hero->GetDamageResistanceRemaining() > 0.f)
	{
		const bool bFull = Hero->GetDamageResistance() >= 0.99f;
		DrawText(bFull
				? FString::Printf(TEXT("PROTECTED  no damage  (%ds)"), FMath::CeilToInt(Hero->GetDamageResistanceRemaining()))
				: FString::Printf(TEXT("%s  -%d%% damage  (%ds)"), Hero->bResistanceFromInspiration ? TEXT("IRON HIDE") : TEXT("PSI BARRIER"), FMath::RoundToInt(Hero->GetDamageResistance() * 100.f), FMath::CeilToInt(Hero->GetDamageResistanceRemaining())),
			FLinearColor(0.3f, 0.9f, 0.9f), X, Y, SmallFont());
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
			DrawText(FString::Printf(TEXT("Tray %d  -  Y swaps"), Tray + 1), FLinearColor(1.f, 1.f, 1.f, 0.7f), RX + 6.f, RowY + 12.f, SmallFont());
			RowY -= Small + 30.f;
		}
		// Which tray the number keys drive, above the travel button where the stacked rows do not reach.
		DrawText(FString::Printf(TEXT("Tray %d"), Active + 1), PR7Accent, X + 8.f, Y - 30.f, SmallFont());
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
		DrawTextCentered(FString::Printf(TEXT("%.1f"), Remaining), X + Size * 0.5f + 1.f, Y + Size * 0.5f - 9.f, FLinearColor(0.f, 0.f, 0.f, 0.8f), 1.f, MediumFont());
		DrawTextCentered(FString::Printf(TEXT("%.1f"), Remaining), X + Size * 0.5f, Y + Size * 0.5f - 10.f, FLinearColor::White, 1.f, MediumFont());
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
		GetTextSize(Key, KW, KH, SmallFont());
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X + 2.f, Y + 2.f, KW + 5.f, 14.f);
		DrawText(Key, FLinearColor(1.f, 0.9f, 0.4f), X + 4.f, Y + 2.f, SmallFont());
	}
	if (CDO->EnduranceCost > 0.f)
	{
		const FString Cost = FString::Printf(TEXT("%d"), FMath::RoundToInt(PowerCost));
		float W = 0.f, H = 0.f;
		GetTextSize(Cost, W, H, SmallFont());
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X + Size - W - 7.f, Y + 2.f, W + 5.f, 14.f);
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
	const FLinearColor C = bOnEnemy ? FLinearColor(1.f, 0.25f, 0.2f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.8f);
	DrawRect(C, CX - 10.f, CY - 1.f, 7.f, 2.f);
	DrawRect(C, CX + 3.f, CY - 1.f, 7.f, 2.f);
	DrawRect(C, CX - 1.f, CY - 10.f, 2.f, 7.f);
	DrawRect(C, CX - 1.f, CY + 3.f, 2.f, 7.f);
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
		DrawTextCentered(Label, X, Y - 18.f, NameColor, 1.f, SmallFont());
		DrawPanel(X - W * 0.5f, Y, W, H);
		DrawRect(EnemyHealthColor, X - W * 0.5f + 1.f, Y + 1.f, (W - 2.f) * Fraction, H - 2.f);
	}
}

void APWHUD::DrawMission(const APWPlayerCharacter* Hero, const APWGameMode* GM)
{
	const float W = 380.f;
	const float X = Canvas->ClipX - W - 24.f;
	const float Y = 24.f;

	if (bComic) { DrawCaption(X, Y, W, 58.f); } else { DrawRect(PanelColor, X, Y, W, 58.f); }
	DrawText(TEXT("MISSION"), PR7Accent, X + 10.f, Y + 6.f, SmallFont());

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
			DrawTextCentered(TEXT("v"), Screen.X, Screen.Y, FLinearColor(1.f, 0.85f, 0.2f), 1.5f, MediumFont());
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
	DrawText(Objective, bUrgent ? FLinearColor(1.f, 0.3f, 0.2f) : bComic ? PR7Onyx : FLinearColor::White, X + 10.f, Y + 26.f, MediumFont());

	// Street event, under the radar.
	if (GM->HasEvent())
	{
		const FLinearColor Orange = GM->IsRiftOpen() ? FLinearColor(0.5f, 1.f, 0.3f) : GM->IsMonsterEvent() ? FLinearColor(1.f, 0.35f, 0.15f) : FLinearColor(1.f, 0.6f, 0.2f);
		const float EW = 300.f;
		const float EX = Canvas->ClipX - EW - 24.f;
		const float EY = 256.f;
		DrawPanel(EX, EY, EW, 46.f);
		DrawText(GM->IsRiftOpen() ? TEXT("RIFT") : GM->IsRobbery() ? TEXT("ROBBERY") : GM->IsMonsterEvent() ? TEXT("CITY ALERT") : TEXT("STREET EVENT"), Orange, EX + 10.f, EY + 4.f, SmallFont());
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
		DrawText(Line, FLinearColor::White, EX + 10.f, EY + 22.f, SmallFont());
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
			DrawRect(PR7Screen(0.85f * Color.A), Canvas->ClipX * 0.5f - TW * 0.5f - 12.f, Y - 3.f, TW + 24.f, TH + 6.f);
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
	UFont* Words = LargeFont();
	const float Big = Canvas->ClipY >= 1000.f ? 1.5f : 1.1f; // (the HUD is not enlarged at 1080p)
	float CharW = 0.f, CharH = 0.f;
	GetTextSize(TEXT("Wg"), CharW, CharH, Words, Big);
	const float Step = CharH + 8.f;
	const float W = FMath::Min(CharH * 46.f, Canvas->ClipX - 80.f), X = (Canvas->ClipX - W) * 0.5f;
	TArray<FString> Rows;
	WrapText(Hero->GetTalkLine(), Words, (W - 48.f) / Big, Rows);
	const float H = 22.f + (Rows.Num() + 1) * Step, Y = Canvas->ClipY - 58.f - 18.f - H;
	DrawRect(PR7Screen(0.86f), X, Y, W, H);
	DrawRect(PR7Orange, X, Y, 4.f, H);
	DrawText(Hero->GetTalkName(), PR7Orange, X + 24.f, Y + 12.f, Words, Big);
	// The words come at the pace of speech.
	int32 Show = FMath::FloorToInt((Time - 0.3f) * 60.f);
	for (int32 i = 0; i < Rows.Num() && Show > 0; ++i)
	{
		DrawText(Rows[i].Left(Show), PR7Pearl, X + 24.f, Y + 12.f + (i + 1) * Step, Words, Big);
		Show -= Rows[i].Len();
	}
	DrawTextCentered(TEXT("[E] Carry on"), Canvas->ClipX * 0.5f, Canvas->ClipY - 38.f, PR7Hex(0xE8E8EA, 0.8f), 1.f, SmallFont());
}

void APWHUD::WrapText(const FString& Text, UFont* Font, float MaxW, TArray<FString>& OutRows)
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
	DrawRect(PR7Hex(0x0C0A0D, 0.88f * Alpha), X, Y, W, H);
	DrawRect(PR7Hex(0xF4353A, Alpha), X, Y, 3.f, H);
	DrawText(TEXT("TIP"), PR7Hex(0xF4353A, Alpha), X + 16.f, Y + 7.f, SmallFont());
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
			WrapText(FString::Printf(TEXT("%s   (End %d, Recharge %.0fs)"), *CDO->Description.ToString(), FMath::RoundToInt(CDO->EnduranceCost), CDO->CooldownDuration), SmallFont(), W - 74.f, Lines);
		}
		RowsH += 38.f + 18.f * FMath::Max(1, Lines.Num());
	}
	const float H = 50.f + RowsH;
	// Left side, under the status lines: the middle of the screen stays clear for the fight.
	const float X = 24.f;
	// (Below the message stack, which can reach down to about y = 290.)
	// Its bottom stays above the inspiration tray and its label (the top 236 lines up from the bottom edge).
	const float Y = FMath::Max(120.f, FMath::Min(305.f, Canvas->ClipY - H - 240.f));

	DrawRect(PR7Screen(0.85f), X, Y, W, H);
	DrawFrame(X, Y, W, H, PR7Accent, 2.f);
	DrawTextCentered(TEXT("NEW POWER AVAILABLE - choose one"), X + W * 0.5f, Y + 12.f, PR7Accent, 1.f, MediumFont());

	float RowY = Y + 44.f;
	for (int32 i = 0; i < Choices.Num(); ++i)
	{
		const float RowH = 38.f + 18.f * FMath::Max(1, Wrapped[i].Num());
		if (Choices[i])
		{
			const UPWGameplayAbility* CDO = Choices[i]->GetDefaultObject<UPWGameplayAbility>();
			DrawIcon(CDO->ShortName, CDO->PowerColor, X + 10.f, RowY + 2.f, 36.f);
			DrawText(FString::Printf(TEXT("[F%d]  %s"), i + 1, *CDO->PowerName.ToString()), FLinearColor::White, X + 56.f, RowY, MediumFont());
			for (int32 Line = 0; Line < Wrapped[i].Num(); ++Line)
			{
				DrawText(Wrapped[i][Line], FLinearColor(0.8f, 0.8f, 0.8f), X + 56.f, RowY + 24.f + 18.f * Line, SmallFont());
			}
		}
		RowY += RowH;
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
			DrawTextCentered(Captors > 0 ? FString::Printf(TEXT("Defeat the captors first  (%d left)"), Captors) : FString::Printf(TEXT("[E] Free %s"), *Taken->GetHostageName()),
				Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, Captors > 0 ? FLinearColor(1.f, 0.7f, 0.4f) : PR7Orange, 1.f, MediumFont());
			return;
		}
	}
	if (const APWMissionObject* Crate = (GM->GetMissionState() == EPWMissionState::Active && GM->IsObjectMission()) ? GM->FindObjectInRange(Hero) : nullptr)
	{
		const float CX = Canvas->ClipX * 0.5f, CY = Canvas->ClipY * 0.62f;
		const FLinearColor Gold = Crate->IsBomb() ? FLinearColor(1.f, 0.4f, 0.3f) : PR7Orange;
		if (Crate->IsBeingSearched())
		{
			DrawTextCentered(Crate->IsBomb() ? TEXT("Defusing...") : TEXT("Searching..."), CX, CY, Gold, 1.f, MediumFont());
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CX - 110.f, CY + 30.f, 220.f, 12.f);
			DrawRect(Gold, CX - 108.f, CY + 32.f, 216.f * Crate->GetSearchProgress(), 8.f);
		}
		else
		{
			DrawTextCentered(Crate->IsBomb() ? TEXT("[E] Defuse the bomb") : TEXT("[E] Search the stolen crate"), CX, CY, Gold, 1.f, MediumFont());
		}
		return;
	}
	if (const APWContactNPC* Contact = GM->FindContactInRange(Hero))
	{
		DrawTextCentered(FString::Printf(TEXT("[E] Talk to %s"), *Contact->GetContactName().ToString()),
			Canvas->ClipX * 0.5f, Canvas->ClipY * 0.62f, FLinearColor(0.6f, 1.f, 0.7f), 1.f, MediumFont());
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
		Canvas->StrLen(SmallFont(), Entry.Text, TW, TH);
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
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Screen.X - TW * 0.5f - 8.f, BY - 3.f, TW + 16.f, TH + 6.f);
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
		DrawTextCentered(Entry.Text, Screen.X + Entry.Drift * T, Screen.Y - 70.f * T, Color, Entry.Scale, MediumFont());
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

void APWHUD::DrawInkText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, UFont* Font, float Outline)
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
	DrawRect(PanelColor, X, Y, W, H);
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
		{ TEXT("Tab"), TEXT("Target the next enemy") },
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
		{ TEXT("-"), TEXT("Resonance (always on): each hit adds +4% damage, up to +20%") },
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

	DrawRect(PR7Screen(0.88f), X, Y, W, H);
	DrawFrame(X, Y, W, H, PR7Accent, 2.f);
	DrawTextCentered(TEXT("CONTROLS"), X + W * 0.5f, Y + 10.f, PR7Accent, 1.f, MediumFont());
	for (int32 i = 0; i < Count; ++i)
	{
		const float RowY = Y + 44.f + (i % Rows) * RowH;
		const float ColX = X + 24.f + (i / Rows) * (W - 24.f) * 0.5f;
		DrawText(Lines[i][0], PR7Orange, ColX, RowY, MediumFont());
		// A description too long for its column drops to the small font rather than running into the next column.
		float TW = 0.f, TH = 0.f;
		GetTextSize(Lines[i][1], TW, TH, MediumFont(), 1.f);
		const bool bFits = TW <= (W - 24.f) * 0.5f - KeyW - 12.f;
		DrawText(Lines[i][1], FLinearColor::White, ColX + KeyW, RowY + (bFits ? 0.f : 2.f), bFits ? MediumFont() : SmallFont());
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
	const float Y = 20.f;

	DrawPanel(X, Y, W, H);
	DrawFrame(X, Y, W, H, PR7Edge, 1.f);

	const FLinearColor Con = GetConColor(Target->GetCharacterLevel(), Hero->GetCharacterLevel());
	DrawTextCentered(Target->GetCharacterName().ToString(), X + W * 0.5f, Y + 4.f, Con, 1.f, MediumFont());

	const float Meters = FVector::Dist(Target->GetActorLocation(), Hero->GetActorLocation()) / 100.f;
	FString Info = FString::Printf(TEXT("Level %d %s   %dm"), Target->GetCharacterLevel(), Enemy ? *Enemy->GetRankName() : TEXT(""), FMath::RoundToInt(Meters));
	DrawTextCentered(Info, X + W * 0.5f, Y + 24.f, FLinearColor(0.85f, 0.85f, 0.85f), 1.f, SmallFont());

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
			Canvas->StrLen(SmallFont(), Tag.Key, TW, TH);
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
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X + 10.f, Y + 44.f, W - 20.f, 10.f);
	DrawRect(EnemyHealthColor, X + 11.f, Y + 45.f, (W - 22.f) * Fraction, 8.f);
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
		DrawText(TEXT("TEMP POWER"), PR7Hex(0xE8E8EA, 0.8f), TX, Y - 18.f, SmallFont());
		DrawPanel(TX, Y, 104.f, Size);
		Fill.A = 0.3f;
		DrawRect(Fill, TX + 3.f, Y + 3.f, 98.f, Size - 6.f);
		Fill.A = 1.f;
		DrawFrame(TX, Y, 104.f, Size, Fill, 1.f);
		DrawIcon(APWPlayerState::GetTempPowerName(PS->GetTempPower()), Fill, TX, Y, Size);
		DrawTextCentered(FString::Printf(TEXT("%s x%d"), *APWPlayerState::GetTempPowerName(PS->GetTempPower()).LeftChop(0).Mid(0, APWPlayerState::GetTempPowerName(PS->GetTempPower()).Find(TEXT(" ")) > 0 ? APWPlayerState::GetTempPowerName(PS->GetTempPower()).Find(TEXT(" ")) : 99), PS->GetTempCharges()), TX + Size + (104.f - Size) * 0.5f, Y + 9.f, FLinearColor::White, 1.f, SmallFont());
		DrawTextCentered(TEXT("Q"), TX + 52.f, Y + Size + 1.f, FLinearColor(1.f, 1.f, 1.f, 0.7f), 1.f, SmallFont());
	}

	DrawText(TEXT("INSPIRATIONS"), PR7Hex(0xE8E8EA, 0.8f), X0, Y - 18.f, SmallFont());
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
			DrawFrame(X, Y, Size, Size, FLinearColor(1.f, 1.f, 1.f, 0.22f), 1.f);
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
	DrawLine(Tip.X, Tip.Y, BaseA.X, BaseA.Y, Color, 3.f);
	DrawLine(Tip.X, Tip.Y, BaseB.X, BaseB.Y, Color, 3.f);
	DrawLine(BaseA.X, BaseA.Y, BaseB.X, BaseB.Y, Color, 3.f);
}

void APWHUD::DrawEnhancements(const APWPlayerCharacter* Hero, const APWPlayerState* PS)
{
	const TArray<TSubclassOf<UPWGameplayAbility>>& Powers = PS->GetPowers();
	// One tray of powers at a time: the one the number keys drive.
	const int32 TrayFirst = FMath::Clamp(Hero->GetActiveTray(), 0, Hero->GetTrayCount() - 1) * APWPlayerCharacter::TraySize;
	const int32 TrayEnd = FMath::Min(Powers.Num(), TrayFirst + APWPlayerCharacter::TraySize);
	const float W = 640.f, RowH = 30.f;
	const float H = 264.f + RowH * FMath::Max(1, TrayEnd - TrayFirst);
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(90.f, (Canvas->ClipY - H) * 0.5f - 20.f);
	const FLinearColor Gold = PR7Accent; // (name kept from the old gold chrome)

	DrawRect(PR7Screen(0.92f), X, Y, W, H);
	DrawFrame(X, Y, W, H, Gold, 2.f);
	DrawTextCentered(TEXT("ENHANCEMENTS"), X + W * 0.5f, Y + 10.f, Gold, 1.f, MediumFont());
	DrawTextCentered(PS->GetFreeEnhancements() > 0
			? FString::Printf(TEXT("Influence: %s     Free enhancements: %d (used first)"), *FText::AsNumber(PS->GetInfluence()).ToString(), PS->GetFreeEnhancements())
			: FString::Printf(TEXT("Influence: %s"), *FText::AsNumber(PS->GetInfluence()).ToString()),
		X + W * 0.5f, Y + 34.f, FLinearColor::White, 1.f, SmallFont());

	const int32 Selected = FMath::Clamp(Hero->GetEnhanceSelection(), TrayFirst, FMath::Max(TrayFirst, TrayEnd - 1));
	if (Hero->GetTrayCount() > 1)
	{
		DrawText(FString::Printf(TEXT("Tray %d of %d  -  Y for the other"), Hero->GetActiveTray() + 1, Hero->GetTrayCount()), FLinearColor(0.8f, 0.8f, 0.8f), X + 18.f, Y + 34.f, SmallFont());
	}
	float RowY = Y + 62.f;
	for (int32 i = TrayFirst; i < TrayEnd; ++i, RowY += RowH)
	{
		if (!Powers[i])
		{
			continue;
		}
		const UPWGameplayAbility* CDO = Powers[i]->GetDefaultObject<UPWGameplayAbility>();
		if (i == Selected)
		{
			DrawRect(PR7Hex(0x4E1016, 0.85f), X + 8.f, RowY - 3.f, W - 16.f, RowH - 2.f);
		}
		DrawText(FString::Printf(TEXT("[%d]  %s"), i - TrayFirst + 1, *CDO->PowerName.ToString()), i == Selected ? Gold : FLinearColor::White, X + 18.f, RowY, SmallFont());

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
			FLinearColor(0.8f, 0.8f, 0.8f), X + 340.f, RowY, SmallFont());
	}

	RowY += 10.f;
	DrawTextCentered(TEXT("Number keys pick a power, then buy into its next free slot:"), X + W * 0.5f, RowY, FLinearColor(0.8f, 0.8f, 0.8f), 1.f, SmallFont());
	RowY += 22.f;
	const float ColW = W / 4.f;
	static const TCHAR* const Effects[] = { TEXT("+20% damage / healing"), TEXT("recharges 25% faster"), TEXT("costs 25% less end."), TEXT("+10% chance to hit") };
	for (int32 t = 0; t < 4; ++t)
	{
		const EPWEnhancement Type = static_cast<EPWEnhancement>(t);
		DrawTextCentered(FString::Printf(TEXT("[F%d] %s"), t + 1, *APWPlayerState::GetEnhancementName(Type)), X + ColW * (t + 0.5f), RowY, APWPlayerState::GetEnhancementColor(Type), 1.f, SmallFont());
		DrawTextCentered(Effects[t], X + ColW * (t + 0.5f), RowY + 17.f, FLinearColor(0.8f, 0.8f, 0.8f), 1.f, SmallFont());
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
		DrawTextCentered(FString::Printf(TEXT("[%s] %s  %d"), SaleKeys[t], *APWPlayerState::GetInspirationName(ForSale[t]), Price), X + SaleW * ((t % 3) + 0.5f), RowY + 20.f * (t / 3), Color, 1.f, SmallFont());
	}
	{
		const int32 Picked = PS->GetPickedPowerCount();
		const bool bCan = Picked > 0 && PS->GetInfluence() >= PS->GetRespecCost();
		DrawTextCentered(Picked > 0 ? FString::Printf(TEXT("[K] Respec  %d   - take back your %d power picks and choose again"), PS->GetRespecCost(), Picked) : FString(TEXT("[K] Respec - nothing to take back yet")),
			X + W * 0.5f, Y + H - 44.f, bCan ? PR7Orange : PR7Dim, 1.f, SmallFont());
	}
	DrawTextCentered(TEXT("N - close"), X + W * 0.5f, Y + H - 20.f, PR7Dim, 1.f, SmallFont());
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
	const float W = 330.f, LineH = 16.f;
	const float H = CombatLog.Num() * LineH + 10.f;
	const float X = Canvas->ClipX - W - 24.f;
	const float Y = Canvas->ClipY - H - 124.f; // clear of a full hotbar
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.35f), X, Y, W, H);
	for (int32 i = 0; i < CombatLog.Num(); ++i)
	{
		FLinearColor Color = CombatLog[i].Color;
		Color.A = FMath::Clamp(static_cast<float>(12.0 - (Now - CombatLog[i].Time)) / 3.f, 0.f, 1.f);
		DrawText(CombatLog[i].Text, Color, X + 6.f, Y + 5.f + i * LineH, SmallFont());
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

	DrawRect(PR7Screen(0.93f), X, Y, W, H);
	DrawFrame(X, Y, W, H, Gold, 2.f);
	DrawTextCentered(TEXT("MISSION JOURNAL"), X + W * 0.5f, Y + 10.f, Gold, 1.f, MediumFont());

	// What is on the hero's plate right now, then what is behind them.
	DrawText(TEXT("NOW"), Gold, X + 24.f, Y + 44.f, SmallFont());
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
			DrawText(TEXT("ARC"), Gold, X + 24.f, Y + 61.f, SmallFont());
			DrawText(Arcs, PR7Orange, X + 90.f, Y + 61.f, SmallFont());
		}
	}
	DrawText(TEXT("DONE"), Gold, X + 24.f, Y + 78.f, SmallFont());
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
		DrawTextCentered(bCan ? TEXT("[Enter] Police band: take a street job right here (half reward, no contact needed)")
			: PS->GetMissionsCompleted() < 1 ? TEXT("Police band: opens after your first mission") : TEXT("Police band: finish your current mission first"),
			X + W * 0.5f, Y + H - 46.f, bCan ? PR7Orange : PR7Dim, 1.f, SmallFont());
	}
	DrawTextCentered(FString::Printf(TEXT("Missions completed: %d      L - close"), PS->GetMissionsCompleted()), X + W * 0.5f, Y + H - 24.f, PR7Dim, 1.f, SmallFont());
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
		if (!It->HasSpawned())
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

	const float Size = FMath::Min(Canvas->ClipY - 294.f, 480.f); // (ends above the second power tray on a 720-line screen)
	const float X = (Canvas->ClipX - Size) * 0.5f, Y = 70.f;
	DrawRect(PR7Screen(0.93f), X - 12.f, Y - 34.f, Size + 24.f, Size + 78.f);
	DrawFrame(X - 12.f, Y - 34.f, Size + 24.f, Size + 78.f, Gold, 2.f);
	DrawTextCentered(TEXT("CITY MAP"), X + Size * 0.5f, Y - 28.f, Gold, 1.f, MediumFont());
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
		const float HalfW = Text.Len() * 3.4f + 2.f;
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
			const float R = 11.f;
			for (int32 i = 0; i < 16; ++i)
			{
				const float A0 = 2.f * PI * i / 16, A1 = 2.f * PI * (i + 1) / 16;
				DrawLine(P.X + FMath::Cos(A0) * R, P.Y + FMath::Sin(A0) * R, P.X + FMath::Cos(A1) * R, P.Y + FMath::Sin(A1) * R, Pin.Color, 2.f);
			}
		}
		else if (Pin.Shape == 1)
		{
			const float R = 6.f;
			DrawLine(P.X, P.Y - R, P.X + R, P.Y, Pin.Color, 2.f);
			DrawLine(P.X + R, P.Y, P.X, P.Y + R, Pin.Color, 2.f);
			DrawLine(P.X, P.Y + R, P.X - R, P.Y, Pin.Color, 2.f);
			DrawLine(P.X - R, P.Y, P.X, P.Y - R, Pin.Color, 2.f);
		}
		else
		{
			DrawRect(Pin.Color, P.X - 4.f, P.Y - 4.f, 8.f, 8.f);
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
		DrawLine(Tip.X, Tip.Y, L.X, L.Y, FLinearColor::White, 2.5f);
		DrawLine(Tip.X, Tip.Y, Rr.X, Rr.Y, FLinearColor::White, 2.5f);
		DrawLine(L.X, L.Y, Rr.X, Rr.Y, FLinearColor::White, 2.5f);
		Label(TEXT("YOU"), P.X, P.Y + 12.f, FLinearColor::White);
	}

	// Legend.
	const float LY = Y + Size + 8.f;
	float LX = X;
	auto Legend = [&](const FString& Text, const FLinearColor& Color)
	{
		DrawRect(Color, LX, LY + 4.f, 8.f, 8.f);
		DrawText(Text, FLinearColor(0.85f, 0.85f, 0.85f), LX + 12.f, LY, SmallFont());
		LX += 22.f + Text.Len() * 6.6f;
	};
	Legend(TEXT("Scrap Gang"), ScrapRed);
	Legend(TEXT("Gilt Circle"), GiltGold);
	Legend(TEXT("Hollow"), HollowGreen);
	Legend(TEXT("Contact"), FLinearColor(0.3f, 1.f, 0.5f));
	Legend(TEXT("Place"), FLinearColor(0.4f, 0.9f, 1.f));
	Legend(TEXT("Mission"), Gold);
	DrawTextCentered(TEXT("M - close"), X + Size * 0.5f, LY + 20.f, PR7Dim, 1.f, SmallFont());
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
		DrawRect(Color, P.X - Size * 0.5f, P.Y - Size * 0.5f, Size, Size);
	};

	// Disc and rim.
	const int32 Segments = 28;
	for (int32 i = 0; i < Segments; ++i)
	{
		const float A0 = 2.f * PI * i / Segments, A1 = 2.f * PI * (i + 1) / Segments;
		DrawLine(Center.X + FMath::Cos(A0) * R, Center.Y + FMath::Sin(A0) * R, Center.X + FMath::Cos(A1) * R, Center.Y + FMath::Sin(A1) * R, FLinearColor(1.f, 1.f, 1.f, 0.45f), 1.5f);
	}
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.3f), Center.X - R * 0.7f, Center.Y - R * 0.7f, R * 1.4f, R * 1.4f);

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
				DrawFrame(P.X - 6.f, P.Y - 6.f, 12.f, 12.f, FLinearColor(1.f, 1.f, 0.4f), 1.f);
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
		DrawFrame(P.X - 5.f, P.Y - 5.f, 10.f, 10.f, FLinearColor(1.f, 0.85f, 0.2f), 2.f);
	}

	if (GM && GM->HasEvent())
	{
		const FVector2D P = ToRadar(GM->GetEventLocation(), true, bInside);
		DrawFrame(P.X - 6.f, P.Y - 6.f, 12.f, 12.f, GM->IsMonsterEvent() ? FLinearColor(1.f, 0.35f, 0.15f) : FLinearColor(1.f, 0.6f, 0.2f), 2.f);
	}

	// The hero: a small arrowhead pointing up.
	DrawLine(Center.X, Center.Y - 6.f, Center.X - 4.f, Center.Y + 4.f, FLinearColor::White, 2.f);
	DrawLine(Center.X, Center.Y - 6.f, Center.X + 4.f, Center.Y + 4.f, FLinearColor::White, 2.f);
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
	float H = 44.f;
	for (const FChoice& Choice : Choices)
	{
		TArray<FString>& Rows = Notes.AddDefaulted_GetRef();
		WrapText(Choice.Note, SmallFont(), W - 64.f, Rows);
		H += 26.f + 18.f * Rows.Num() + 10.f;
	}
	const FString Footer = TEXT("You can change all of this later on the hero screen (P). Archetype and power set are free only at level 1.");
	TArray<FString> FooterRows;
	WrapText(Footer, SmallFont(), W - 40.f, FooterRows);
	H += 30.f + 18.f * FooterRows.Num() + 10.f;

	DrawRect(PR7Screen(0.92f), X, Y, W, H);
	DrawFrame(X, Y, W, H, PR7Accent, 2.f);
	DrawTextCentered(TEXT("CREATE YOUR HERO"), X + W * 0.5f, Y + 12.f, PR7Accent, 1.f, MediumFont());
	float RowY = Y + 44.f;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Choices); ++i)
	{
		DrawText(FString::Printf(TEXT("[%s]"), Choices[i].Key), PR7Orange, X + 20.f, RowY, MediumFont());
		DrawText(Choices[i].Label, PR7Pearl, X + 70.f, RowY, MediumFont());
		DrawText(Choices[i].Value, FLinearColor::White, X + 190.f, RowY, MediumFont());
		RowY += 26.f;
		for (const FString& Row : Notes[i])
		{
			DrawText(Row, Grey, X + 44.f, RowY, SmallFont());
			RowY += 18.f;
		}
		RowY += 10.f;
	}
	DrawText(TEXT("[Enter]"), PR7Orange, X + 20.f, RowY, MediumFont());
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
	// Badges go in two columns, so the panel stays inside a 720-line screen as more are added.
	const float W = 820.f;
	const int32 BadgeRows = (APWPlayerState::NumBadges + 1) / 2;
	const float H = 374.f + (APWPlayerState::GetNumCostumes() > 1 ? 20.f : 0.f) + 18.f * BadgeRows;
	const float X = (Canvas->ClipX - W) * 0.5f;
	const float Y = FMath::Max(30.f, (Canvas->ClipY - H) * 0.5f); // (the panel must fit a 720-line screen, under the one message line at the top)
	const FLinearColor Gold = PR7Accent; // (name kept from the old gold chrome)
	const FLinearColor Grey(0.8f, 0.8f, 0.8f);

	DrawRect(PR7Screen(0.92f), X, Y, W, H);
	DrawFrame(X, Y, W, H, Gold, 2.f);
	DrawTextCentered(FString::Printf(TEXT("%s  -  Level %d"), *PS->GetTitledName(Hero->GetCharacterName().ToString()), PS->GetHeroLevel()), X + W * 0.5f, Y + 10.f, Gold, 1.f, MediumFont());

	float RowY = Y + 46.f;
	auto Row = [&](const FString& Label, const FString& Value)
	{
		DrawText(Label, Grey, X + 24.f, RowY, SmallFont());
		DrawText(Value, FLinearColor::White, X + 230.f, RowY, SmallFont());
		RowY += 20.f;
	};
	{
		const int32 Cost = PS->GetArchetypeChangeCost();
		Row(Cost > 0 ? FString::Printf(TEXT("Archetype  [I: change, %d]"), Cost) : FString(TEXT("Archetype  [I to change]")), APWPlayerState::GetArchetypeName(PS->GetArchetype()));
		DrawText(APWPlayerState::GetArchetypeSummary(PS->GetArchetype()), Grey, X + 44.f, RowY, SmallFont());
		RowY += 22.f;
		Row(Cost > 0 ? FString::Printf(TEXT("Power set  [F5: change, %d]"), Cost) : FString(TEXT("Power set  [F5 to change]")), APWPlayerState::GetPowerSetName(PS->GetPowerSet()));
		DrawText(APWPlayerState::GetPowerSetSummary(PS->GetPowerSet()), Grey, X + 44.f, RowY, SmallFont());
		RowY += 22.f;
		if (APWPlayerState::GetNumCostumes() > 1)
		{
			Row(TEXT("Costume  [F6, any time]"), FString::Printf(TEXT("%s  (%d of %d)"), *APWPlayerState::GetCostumeName(PS->GetCostume()), PS->GetCostume() + 1, APWPlayerState::GetNumCostumes()));
		}
	}
	Row(TEXT("Villains defeated"), FString::FromInt(PS->GetDefeats()));
	Row(TEXT("Bosses defeated"), FString::FromInt(PS->GetBossDefeats()));
	Row(TEXT("Missions completed"), FString::FromInt(PS->GetMissionsCompleted()));
	Row(TEXT("Influence"), FText::AsNumber(PS->GetInfluence()).ToString());
	Row(TEXT("XP debt"), FString::FromInt(PS->GetXPDebt()));
	{
		int32 Earned = 0;
		for (int32 i = 1; i < APWPlayerState::NumTitles; ++i) { Earned += PS->HasTitle(i) ? 1 : 0; }
		Row(TEXT("Title  [U to change]"), FString::Printf(TEXT("%s   (%d of %d earned)"), PS->GetTitle() == 0 ? TEXT("none") : *APWPlayerState::GetTitleName(PS->GetTitle()), Earned, APWPlayerState::NumTitles - 1));
	}
	Row(TEXT("Patrol XP"), PS->GetPatrolXP() > 0 ? FString::Printf(TEXT("%d   (+50%% XP until used up)"), PS->GetPatrolXP()) : FString(TEXT("0   (builds while you are away)")));
	{
		const int32 N = PS->GetNotoriety();
		const int32 Lv = APWPlayerState::GetNotorietyLevelBonus(N), Ex = APWPlayerState::GetNotorietyExtraMinions(N);
		Row(TEXT("Notoriety  [O to change]"), FString::Printf(TEXT("%s   (+%d level%s, +%d per group)"), *APWPlayerState::GetNotorietyName(N), Lv, Lv == 1 ? TEXT("") : TEXT("s"), Ex));
	}

	RowY += 12.f;
	DrawText(FString::Printf(TEXT("BADGES  %d / %d"), PS->GetBadgeCount(), APWPlayerState::NumBadges), Gold, X + 24.f, RowY, SmallFont());
	RowY += 24.f;
	for (int32 i = 0; i < APWPlayerState::NumBadges; ++i)
	{
		const bool bHas = PS->HasBadge(i);
		const float BX = X + 24.f + (i / BadgeRows) * (W - 24.f) * 0.5f;
		const float BY = RowY + (i % BadgeRows) * 18.f;
		DrawRect(bHas ? Gold : FLinearColor(0.f, 0.f, 0.f, 0.6f), BX, BY + 2.f, 14.f, 14.f);
		DrawFrame(BX, BY + 2.f, 14.f, 14.f, FLinearColor(1.f, 1.f, 1.f, 0.4f), 1.f);
		DrawText(APWPlayerState::GetBadgeName(i), bHas ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.55f), BX + 24.f, BY, SmallFont());
		DrawText(APWPlayerState::GetBadgeRequirement(i), bHas ? Grey : FLinearColor(0.5f, 0.5f, 0.5f), BX + 150.f, BY, SmallFont());
	}
	DrawTextCentered(TEXT("P - close"), X + W * 0.5f, Y + H - 22.f, PR7Dim, 1.f, SmallFont());
}
