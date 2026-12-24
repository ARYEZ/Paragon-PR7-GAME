#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PWHUD.generated.h"

class APWPlayerCharacter;
class APWPlayerState;
class APWGameMode;
class UPWGameplayAbility;
class UFont;

/** The lettering of the HUD. Drawn from outlines at the exact size of the screen, so it is sharp at every resolution. */
enum class EPWFace : uint8
{
	Small,  // details and lists
	Medium, // names, messages
	Large,  // what people say
	Head,   // labels and names: bold and condensed
	Title   // the name of a screen
};

/**
 * Canvas HUD (pure C++, no widget assets): vitals + XP, hotbar with
 * endurance cost and cooldown sweep, crosshair, enemy nameplates,
 * mission tracker, messages and the level-up power choice panel.
 * Can be replaced with UMG later without touching gameplay code.
 */
UCLASS()
class APWHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	void ToggleHelp() { bShowHelp = !bShowHelp; }

	/** For the self-test: every icon the HUD can draw, on one sheet over the screen. */
	static bool bShowIconSheet;
	int32 GetIconCount() const { return ArtCache.Num(); }
	bool IsHelpShown() const { return bShowHelp; }

	/** Floating combat text (damage / healing numbers) that rises from a world position. */
	/** One line in the combat log (bottom right). */
	static void AddCombatLog(const UObject* WorldContext, const FString& Text, const FLinearColor& Color);

	/** A short line of speech shown over Speaker's head for a few seconds. */
	static void AddSpeech(const AActor* Speaker, const FString& Text, float Duration = 3.f);
	int32 GetSpeechCount() const { return Speeches.Num(); }

	/** A big hit, comic style: a sound-effect word in a burst and a split-second of speed lines. Only while the comic ink is on. */
	static void AddImpact(const UObject* WorldContext, const FVector& WorldLocation);
	int32 GetImpactCount() const { return ImpactCount; }
	/** True while the comic ink (F7) is on: the HUD letters and frames itself like a comic page. */
	bool IsComic() const;

	static void AddFloatingText(const UObject* WorldContext, const FVector& WorldLocation, const FString& Text, const FLinearColor& Color, float Scale = 1.f);

	/** Brief red flash around the screen edge when the hero is hit. */
	static void FlashDamage(const UObject* WorldContext);

	/** The name of a place, large across the screen for a few seconds, as the hero arrives there. */
	/** Villains near enough for a name plate whose plate was left out last frame, because a wall is in the way (indoors only). */
	int32 GetNumPlatesBehindWalls() const { return NumPlatesBehindWalls; }
	static void ShowPlaceCard(const UObject* WorldContext, const FString& Title, const FString& Under);
	bool IsPlaceCardShown() const;
	const FString& GetPlaceCardTitle() const { return CardTitle; }

protected:
	void DrawVitals(const APWPlayerCharacter* Hero, const APWPlayerState* PS);
	void DrawHotbar(const APWPlayerCharacter* Hero, const APWPlayerState* PS);
	void DrawPowerButton(const APWPlayerCharacter* Hero, TSubclassOf<UPWGameplayAbility> Power, const FString& Key, float X, float Y, float Size);
	void DrawCrosshair(bool bOnEnemy);
	void DrawHelp();
	void DrawCombatLog();
	void DrawInfo(const APWPlayerCharacter* Hero, const APWPlayerState* PS);
	void DrawCreate(const APWPlayerState* PS);
	void DrawRadar(const APWPlayerCharacter* Hero, const APWGameMode* GM);
	void DrawMap(const APWPlayerCharacter* Hero, const APWGameMode* GM, const APWPlayerState* PS);
	void DrawJournal(const APWGameMode* GM, const APWPlayerState* PS);
	/** The journal's second page: the zone's four seals, what is missing and its signature story. */
	void DrawMastery(const APWGameMode* GM, const APWPlayerState* PS);
	/** A plaque's text or a Field File, in the middle of the screen. */
	void DrawReading(const APWGameMode* GM);

public:
	/** How many things the city map showed the last time it was drawn (for the self-test). */
	int32 GetLastMapMarkers() const { return LastMapMarkers; }

protected:
	int32 LastMapMarkers = 0;

	struct FPWLogLine { FString Text; FLinearColor Color; double Time = 0.0; };
	TArray<FPWLogLine> CombatLog;
	void DrawEnhancements(const APWPlayerCharacter* Hero, const APWPlayerState* PS);
	void DrawInspirations(const APWPlayerState* PS);
	void DrawObjectiveArrow(const FVector& WorldLocation);
	void DrawTargetWindow(const APWPlayerCharacter* Hero);
	/** City-of-Heroes style difficulty colour from the level gap. */
	static FLinearColor GetConColor(int32 EnemyLevel, int32 HeroLevel);
	void DrawNameplates(const APWPlayerCharacter* Hero);
	void DrawMission(const APWPlayerCharacter* Hero, const APWGameMode* GM);
	void DrawMessages(const APWGameMode* GM, bool bScreenOpen);
	void DrawPowerChoice(const APWPlayerState* PS);
	void DrawTalk(const APWPlayerCharacter* Hero);
	void DrawTip(const class APWPlayerCharacter* Hero);
	/** Splits Text into rows no wider than MaxW. */
	void WrapText(const FString& Text, EPWFace Font, float MaxW, TArray<FString>& OutRows);
	void DrawFloatingText(float DeltaSeconds);
	void DrawDamageFlash();
	void DrawPlaceCard();
	void DrawImpactFrame();
	void DrawPanel(float X, float Y, float W, float H);
	void DrawCaption(float X, float Y, float W, float H);
	void DrawInkText(const FString& Text, float X, float Y, const FLinearColor& Color, float Scale, EPWFace Font, float Outline = 2.f);
	void DrawBurst(float CenterX, float CenterY, float Radius, float Alpha, int32 Seed);
	void DrawTriangle(const FVector2D& A, const FVector2D& B, const FVector2D& C, const FLinearColor& Color);
	void DrawInteractPrompt(const APWPlayerCharacter* Hero, const APWGameMode* GM);
	/** The Infinite Archive: who is speaking, what to do, what can be used. */
	void DrawStory(const APWPlayerCharacter* Hero, const APWGameMode* GM);
	/** A story arc staged in the zone: its goal, clock, spoken lines, choices and scenes. */
	void DrawArc(const APWPlayerCharacter* Hero, const APWGameMode* GM);
	/** The journal's third page: what the zone's story has established, and the evidence filed. */
	void DrawCase(const APWGameMode* GM);
	/** The journal's last page: the 48 collectible Field Files and how far this hero has each. */
	void DrawFiles(const APWPlayerState* PS, bool bZoneFiles);

	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Fill, const FString& Label, const FString& Value = FString(), float Ghost = 0.f);
	void DrawTextCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, float Scale = 1.f, EPWFace Font = EPWFace::Medium);
	void DrawFrame(float X, float Y, float W, float H, const FLinearColor& Color, float Thickness = 2.f);

	struct FFloatingText
	{
		FVector WorldLocation = FVector::ZeroVector;
		FString Text;
		FLinearColor Color = FLinearColor::White;
		float Scale = 1.f;
		float Age = 0.f;
		float Drift = 0.f;
		bool bBurst = false;
		int32 Seed = 0;
	};
	bool bComic = false;
	float LastImpactTime = -100.f;
	FVector ImpactWhere = FVector::ZeroVector;
	int32 ImpactCount = 0;
	mutable TWeakObjectPtr<class APWCityLook> CityLook;
	TArray<FFloatingText> FloatingTexts;

	struct FSpeech
	{
		TWeakObjectPtr<const AActor> Speaker;
		FString Text;
		double ExpireTime = 0.0;
	};
	TArray<FSpeech> Speeches;
	float LastHitTime = -100.f;
	FString CardTitle;
	FString CardUnder;
	float CardTime = -100.f;
	int32 NumPlatesBehindWalls = 0;
	bool bShowHelp = false;

	/** The HUD is laid out for at least 1280x720 and drawn larger or smaller as a whole. */
	float HudScale = 1.f;

	static EPWFace SmallFont() { return EPWFace::Small; }
	static EPWFace MediumFont() { return EPWFace::Medium; }
	static EPWFace LargeFont() { return EPWFace::Large; }
	static EPWFace HeadFont() { return EPWFace::Head; }

	/** These take the place of AHUD's own, which draw a fixed-size picture font. */
	void DrawText(const FString& Text, const FLinearColor& Color, float X, float Y, EPWFace Font = EPWFace::Medium, float Scale = 1.f);
	void GetTextSize(const FString& Text, float& OutW, float& OutH, EPWFace Font = EPWFace::Medium, float Scale = 1.f) const;
	struct FSlateFontInfo MakeFont(EPWFace Face, float Scale, float& OutDrawScale) const;
	UPROPERTY(Transient)
	mutable TObjectPtr<UFont> Letters;

	/** Text in which "[E]" is drawn as a key cap. Returns its width; bDraw false only measures. */
	float DrawKeyed(const FString& Text, float X, float Y, const FLinearColor& Color, EPWFace Font = EPWFace::Medium, bool bDraw = true);
	void DrawKeyedCentered(const FString& Text, float CenterX, float Y, const FLinearColor& Color, EPWFace Font = EPWFace::Medium);
	/** The same on a small panel of its own, for prompts over the street. */
	void DrawPrompt(const FString& Text, float CenterX, float Y, const FLinearColor& Color);
	/** A full screen's panel: rounded, with its title on top. */
	void DrawScreen(float X, float Y, float W, float H, const FString& Title);
	void DrawRounded(float X, float Y, float W, float H, const FLinearColor& Color, bool bEdge = false, float Corner = 7.f);
	void DrawDisc(const FVector2D& Center, float Radius, const FLinearColor& Color, bool bRing = false);
	void DrawDiamond(const FVector2D& Center, float Radius, const FLinearColor& Color);
	class UTexture2D* GetShape(const TCHAR* Name);
	/** A health bar's pale trail: what the last blows took drains away after them. */
	float Trail(FName Bar, const UObject* Whose, float Fraction);
	struct FTrail { TWeakObjectPtr<const UObject> Whose; float Value = 1.f; };
	TMap<FName, FTrail> Trails;

public:
	/** For the self-test: the HUD's own lettering was found, and how large the display is drawn. */
	bool HasLetters() const { return Letters != nullptr; }
	float GetHudScale() const { return HudScale; }
	static float PickHudScale(float ViewW, float ViewH, float Size);
	float MeasureForTest(const FString& Text, int32 Face) const { float W = 0.f, H = 0.f; GetTextSize(Text, W, H, static_cast<EPWFace>(Face)); return W; }

protected:

	// --- Pictures (made in code on first use, see PWHUDArt) ---
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<class UTexture2D>> ArtCache;

	class UTexture2D* GetIcon(const FString& Glyph, const FLinearColor& Color, float DrawSize);
	class UTexture2D* GetFrameArt();
	class UTexture2D* GetBarArt();
	/** A glyph button at X, Y. Tint darkens or reddens it without making a new picture. */
	void DrawIcon(const FString& Glyph, const FLinearColor& Color, float X, float Y, float Size, const FLinearColor& Tint = FLinearColor::White);
	/** The glowing rounded frame round a button of that size. */
	void DrawIconFrame(float X, float Y, float Size, const FLinearColor& Color);
	void DrawIconSheet();
};
