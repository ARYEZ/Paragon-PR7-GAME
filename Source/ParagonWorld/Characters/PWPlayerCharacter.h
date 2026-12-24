#pragma once

#include "CoreMinimal.h"
#include "Characters/PWCharacterBase.h"
#include "InputActionValue.h"
#include "PWPlayerCharacter.generated.h"

/** What the hero's own animation player is doing (see APWPlayerCharacter::PlayHeroSequence). */
enum class EPWHeroAnim : uint8 { None, Cast, Flinch, Stun, Knock, Gesture, Death, Fly };

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UPWGameplayAbility;
class APWPlayerState;

/**
 * The hero. Input is built in C++ at runtime (no input assets):
 *   WASD move, mouse look, Space jump / fly up, C or Ctrl fly down,
 *   1-9 hotbar powers, F flight, E talk to contact, F1-F3 pick level-up power,
 *   Tab / left click target, Shift sprint toggle, R rest, T switch travel power, N enhancements, G auto-attack, P hero info, O notoriety, Z X V B inspirations,
 *   H controls help, F10 twice to start a new hero.
 */
UCLASS()
class APWPlayerCharacter : public APWCharacterBase
{
	GENERATED_BODY()

public:
	APWPlayerCharacter();

	bool HasAjaxMetaHuman() const;
	void SetAjaxComparison(bool bUseAjax);
	void PrepareAjaxMetaHuman();
	TWeakObjectPtr<class UChildActorComponent> AjaxVisual;
	TWeakObjectPtr<class USkeletalMeshComponent> AjaxBody;
	bool bAjaxVisible = false;

	virtual void PossessedBy(AController* NewController) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual FVector GetAimPoint() const override;
	/** Living enemy under (or very near) the crosshair, if any. */
	APWCharacterBase* GetAimedEnemy() const;

	// --- Target selection (Tab takes the nearest enemy in sight, ` goes through them all, left click picks the one under the crosshair) ---
	virtual APWCharacterBase* GetPowerTarget() const override;
	virtual bool IsPlayerHero() const override { return true; }
	virtual float GetPowerDamageScale(const UClass* AbilityClass) const override;
	virtual float GetPowerCostScale(const UClass* AbilityClass) const override;
	virtual float GetInnateResistance() const override;
	virtual float GetInnateDamageScale() const override;
	virtual float GetCriticalChance() const override;
	virtual float GetControlDurationScale() const override;
	virtual float GetReflectFraction() const override;
	virtual bool DrawsAggro() const override;
	virtual float GetPowerAccuracyBonus(const UClass* AbilityClass) const override;
	virtual float GetPowerRechargeScale(const UClass* AbilityClass) const override;

	/** Enhancement screen (N): number keys pick a power, F1/F2/F3 buy Damage/Recharge/Endurance. */
	bool IsEnhanceScreenOpen() const { return bEnhanceScreen; }
	int32 GetEnhanceSelection() const { return EnhanceSelection; }
	void SetEnhanceScreenOpen(bool bOpen) { bEnhanceScreen = bOpen; }
	/** Emotes (J): plays the next gesture from the asset settings. Moving or using a power cuts it short. */
	bool PlayEmote(int32 Index);
	/** How many people are not drawn right now because the camera is inside them. */
	int32 GetNumCameraHidden() const { return NumCameraHidden; }
	bool IsEmoting() const;

	// The hero's own animations (Project Settings > Hero Anims), played over the Animation Blueprint.
	virtual void PlayMontageByKey(FName Key) override;
	virtual void OnKnockedBack(float Strength, float UpStrength) override;
	class UAnimMontage* PlayHeroSequence(class UAnimSequence* Sequence, float BlendIn, float BlendOut, int32 Loops, float MaxSeconds, EPWHeroAnim Kind, float StartAt = 0.f);
	/** A flourish that gives way to anything else: walking off, a power, a hit. */
	bool PlayGesture(FName Key, float MaxSeconds = 2.5f, bool bEvenOverMontage = false);
	/** Plays the gesture as soon as the hero can (on the ground, model ready), giving up after Window seconds. */
	void QueueGesture(FName Key, float Window = 1.5f) { QueuedGesture = Key; QueuedGestureUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Window : 0.0; }
	void StopHeroAnim(float BlendOut = 0.2f);
	class UAnimSequence* FindHeroAnim(FName Key) const;
	/** True if the key has an animation to play: one of the hero's own, or a pack montage. */
	bool HasPowerAnimation(FName Key) const;
	FName GetPowerAnimationName(FName Key) const;
	/** What is playing now (None once it has finished or is fading out). */
	EPWHeroAnim GetHeroAnimKind() const;
	FName GetHeroAnimPlaying() const;
	EPWHeroAnim GetLastHeroAnimKind() const { return HeroAnimKind; }
	FName GetLastHeroAnimName() const { return HeroAnimName; }
	static bool HasFullBodyCurve(const class UAnimSequence* Sequence);
	static int32 GetEmoteCount();
	static FString GetEmoteName(int32 Index);

	/** Mission journal (L). */
	bool IsJournalOpen() const { return bJournalScreen; }
	void SetJournalOpen(bool bOpen);
	/** The journal has two pages: missions, then Zone Mastery. L turns the page, then closes. */
	int32 GetJournalPage() const { return JournalPage; }
	void SetJournalPage(int32 Page) { JournalPage = Page; }

	/** City map (M). */
	bool IsMapOpen() const { return bMapScreen; }
	void SetMapOpen(bool bOpen);
	/** Auto-attack (G): the first hotbar power fires by itself on your selected target whenever it is ready. */
	bool IsAutoAttacking() const { return bAutoAttack; }

	/** Power trays: the number keys drive nine powers at a time. Tray 0 is powers 1-9, tray 1 is 10-18. */
	static const int32 TraySize = 9;
	int32 GetActiveTray() const { return ActiveTray; }
	int32 GetTrayCount() const;
	void SwapTray();

	/** Tips: the hint on screen now (-1 for none). Off in the scripted tests except for their own check. */
	static bool bTipsEnabled;
	static constexpr float TipDuration = 12.f;
	int32 GetCurrentTip() const { return GetTipRemaining() > 0.f ? CurrentTip : -1; }
	float GetTipRemaining() const { return GetWorld() ? FMath::Max(0.f, static_cast<float>(TipUntil - GetWorld()->GetTimeSeconds())) : 0.f; }
	void ClearTip() { TipUntil = 0.0; NextTipCheck = 0.0; }
	/** Respec: these powers are taken off the hero (switched off first if they are toggles). */
	void ForgetPowers(const TArray<TSubclassOf<UPWGameplayAbility>>& Removed);
	/** What number key KeyIndex + 1 does right now (also used by the self-test). */
	void PressPowerKey(int32 KeyIndex) { OnPowerSlot(KeyIndex); }
	void OnInteractForTest() { OnInteract(); }
	void SetAutoAttack(bool bEnable) { bAutoAttack = bEnable; }

	/** Hero info screen (P): record, badges and notoriety. */
	/** Puts on the costume the player state has chosen (same skeleton, so the animation carries on). */
	void ApplyCostume();
	/** The mesh for a costume; null for the standard look or if the asset is missing. */
	static USkeletalMesh* GetCostumeMesh(int32 Index);
	/** How many parts of the model the costume in use recoloured (for the self-test). */
	int32 GetCostumePaintedParts() const { return CostumePaintedParts; }
	int32 CostumePaintedParts = 0;
	/** True while the hero wears a costume with a skeleton and animations of its own. */
	bool HasOwnBody() const { return bOwnBody; }
	bool bOwnBody = false;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> OwnAirAnim;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> OwnEmoteAnim;
	/** "Create your hero": shown once to a brand-new hero. I, F5 and F6 make the choices, Enter closes it. */
	bool IsCreateScreenOpen() const { return bCreateScreen; }
	void SetCreateScreenOpen(bool bOpen) { bCreateScreen = bOpen; }
	bool IsInfoScreenOpen() const { return bInfoScreen; }
	void SetInfoScreenOpen(bool bOpen) { bInfoScreen = bOpen; }

	/** Same as pressing F1/F2/F3. */
	void UseChoiceKey(int32 ChoiceIndex);
	/** Z X V B: uses that tray slot, or buys an inspiration while the enhancement screen is open. */
	void UseInspirationKey(int32 Slot);
	/** The self-test presses the shop's G (4) and J (5) through the same handlers the keys use. */
	void OnShopKeyForTest(int32 Item) { if (Item == 4) { OnToggleAutoAttack(); } else if (Item == 5) { OnEmote(); } }
	APWCharacterBase* GetCurrentTarget() const;
	void SetCurrentTarget(APWCharacterBase* NewTarget);
	/** Selects the enemy nearest the hero that the hero can see, and turns the hero to it. */
	void TargetNearest();
	/** Selects the next enemy the hero can see, nearest first, going round again after the farthest. */
	void CycleTarget();
	/** Every living enemy within targeting range with nothing solid between it and the hero, nearest first. */
	TArray<APWCharacterBase*> GetSightedEnemies() const;

	virtual void Tick(float DeltaSeconds) override;

	// --- Talking: the view goes to a close-up of the speaker, with their words along the bottom. ---
	void StartTalk(class APWContactNPC* Who, const FString& Name, const FString& Line);
	void EndTalk();
	bool IsTalking() const { return bTalking; }
	/** Nobody picks a fight with a hero in the middle of a conversation. */
	virtual float GetNoticeScale() const override { return bTalking ? 0.f : Super::GetNoticeScale(); }
	const FString& GetTalkName() const { return TalkName; }
	const FString& GetTalkLine() const { return TalkLine; }
	float GetTalkTime() const { return TalkTime; }
	float GetTalkLength() const { return TalkLength; }
	/** Where the close-up is taken from (for the self-test). */
	const class ACameraActor* GetTalkCamera() const { return TalkCamera; }

	/** Same as pressing a hotbar key. A power that is still recharging is queued and fires when ready. */
	void UsePowerSlot(int32 SlotIndex);
	TSubclassOf<UPWGameplayAbility> GetQueuedPower() const { return QueuedPower; }

	/** Rest (R): stand still to recover health and endurance quickly. Moving, acting or being hit ends it. */
	bool IsResting() const { return bResting; }
	void SetResting(bool bEnable);
	virtual void OnDamaged(float Amount, AActor* DamageInstigator) override;

	/** T: switch between Flight, Super Jump and Super Speed. F toggles whichever is selected. */
	void CycleTravelPower();
	/** Set by Super Speed; 0 = normal running. */
	void SetTravelSpeed(float Speed) { TravelSpeed = Speed; }

	bool IsSprinting() const { return bSprinting; }
	void SetSprinting(bool bEnable);
	virtual void HandleDeath(AActor* Killer) override;
	virtual void Landed(const FHitResult& Hit) override;

	/** 0..1. The strongest shake wins: many small hits at once never add up to an earthquake. */
	void ShakeCamera(float Strength) { CameraShake = FMath::Max(CameraShake, FMath::Clamp(Strength, 0.f, 1.f)); }
	float GetCameraShake() const { return CameraShake; }
	/** 0..1. One shove of the view, back and wide, that is over in a fifth of a second: the recoil of a big shot. */
	void KickCamera(float Strength) { CameraKick = FMath::Max(CameraKick, FMath::Clamp(Strength, 0.f, 1.f)); }
	float GetCameraKick() const { return CameraKick; }
	float GetViewWidth() const;
	/** 0 at a sprint or slower, 1 at full flight or Super Speed. */
	float GetRush() const;

	/** Grants any powers the player state owns that this pawn does not have yet. */
	void SyncPowersFromPlayerState();
	/** Recomputes max health/endurance for the current hero level. */
	void ApplyLevelStats(bool bRefill);

	APWPlayerState* GetPWPlayerState() const;

	UFUNCTION(BlueprintPure, Category = "Powers")
	TSubclassOf<UPWGameplayAbility> GetTravelPower() const { return TravelPower; }

	bool IsFlying() const;
	FString GetCameraDebugString() const;

protected:
	virtual void BeginPlay() override;

	void BuildInput();

	void OnMove(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnAscendStarted();
	void OnAscendHeld();
	void OnAscendReleased();
	void OnDescendHeld();
	void OnPowerSlot(int32 SlotIndex);
	int32 ActiveTray = 0;
	void UpdateTips();
	int32 CurrentTip = -1;
	double TipUntil = 0.0;
	double NextTipCheck = 0.0;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SwapTrayAction;
	void OnToggleFlight();
	void OnInteract();
	void OnChoosePower(int32 ChoiceIndex);
	void OnToggleHelp();
	void OnToggleEnhance();
	void OnToggleMap();
	void OnToggleJournal();
	void OnCycleTitle();
	void OnRespec();
	void OnCycleArchetype();
	void OnCyclePowerSet();

	/** Safety net: a hero who ends up below the city or under the terrain is put back on the last solid ground they stood on. */
	void UpdateSafeGround();
	float SafeGroundTimer = 0.f;
	FVector LastSafeGround = FVector::ZeroVector;
	bool bHasSafeGround = false;
	UPROPERTY(Transient) TObjectPtr<UInputAction> TitleAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RespecAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ArchetypeAction;
	double ArchetypeArmedUntil = 0.0;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PowerSetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CostumeAction;
	void OnCycleCostume();
	void OnCycleCityLook();
	void OnToggleInk();
	UPROPERTY(Transient) TObjectPtr<UInputAction> CityLookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InkAction;
	double PowerSetArmedUntil = 0.0;
	double RespecArmedUntil = 0.0;
	bool bJournalScreen = false;
	int32 JournalPage = 0;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JournalAction;
	void OnEmote();
	void StopEmote();
	int32 NextEmote = 0;
	UPROPERTY(Transient) TObjectPtr<UInputAction> EmoteAction;
	UPROPERTY(Transient) TObjectPtr<class UAnimMontage> EmoteMontage;
	UPROPERTY(Transient) TObjectPtr<class UAnimMontage> HeroAnimMontage;
	EPWHeroAnim HeroAnimKind = EPWHeroAnim::None;
	FName HeroAnimName;
	FTimerHandle HeroAnimTimer;
	double LastHeroFlinch = -100.0;
	FName QueuedGesture;
	double QueuedGestureUntil = 0.0;
	bool bDiedOnGround = false;
	mutable FName CachedPowerSlot;
	FName GetPowerSlot() const;
	void UpdateHeroAnimation();
	virtual void PlayHitReaction(const AActor* From) override;
	virtual bool PlayDeathAnimation() override;
	virtual FRotator GetWantedLean(float DeltaSeconds, float& OutAboutMiddle) override;
	virtual FVector GetModelDrift() const override;
	virtual float GetDustStride() const override;
	void UpdateCameraFeel(float DeltaSeconds);
	void UpdateWind(float DeltaSeconds);
	virtual void OnJumped_Implementation() override;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> WindLoop;
	float WindLoudness = 0.f;
	float CameraShake = 0.f;
	float CameraKick = 0.f;
	/** Until the next look at who the camera is standing inside of, and how many that was. */
	float CameraHideTime = 0.f;
	int32 NumCameraHidden = 0;
	float CameraBaseView = 90.f;
	/** The moment of the "FlyPose" animation that is held in fast flight. */
	UPROPERTY(EditDefaultsOnly, Category = "Animation") float FlyPoseTime = 1.9f;
	bool bCracksWarm = false;
	float CameraDip = 0.f;
	float CameraDipSpeed = 0.f;
	float LastFacing = 0.f;
	float TurnRate = 0.f;
	bool bMapScreen = false;
	bool bCreateScreen = false;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ConfirmAction;
	void OnConfirm();
	UPROPERTY(Transient) TObjectPtr<UInputAction> MapAction;
	void OnToggleInfo();
	void OnToggleAutoAttack();
	void OnCycleNotoriety();
	void OnNextTarget();
	void OnCycleTarget();
	void OnToggleSprint();
	void OnToggleRest();
	void OnCycleTravel();
	void OnUseInspiration(int32 Slot);
	void OnSelectTarget();
	void OnNewHero();

	/** Computes the crosshair ray result: scenery point and the enemy under the crosshair. */
	FVector TraceAim(APWCharacterBase*& OutEnemy) const;

	double LastNewHeroPress = -100.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	void UpdateTalk(float DeltaSeconds);
	/** A villain close by is after somebody: no time for a close-up. */
	bool IsFightNear() const;
	bool bTalking = false;
	float TalkTime = 0.f;
	float TalkLength = 0.f;
	FString TalkName;
	FString TalkLine;
	TWeakObjectPtr<class APWContactNPC> TalkWith;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> TalkCamera;
	UPROPERTY(Transient) TObjectPtr<class USpotLightComponent> TalkLamp;

	UPROPERTY(EditDefaultsOnly, Category = "Powers")
	TSubclassOf<UPWGameplayAbility> TravelPower;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> InputContext;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AscendAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DescendAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FlightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HelpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NextTargetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CycleTargetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SelectTargetAction;

	UPROPERTY(Transient) TObjectPtr<UInputAction> SprintAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RestAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> TempPowerAction;
	void OnUseTempPower();

	UPROPERTY(Transient) TSubclassOf<UPWGameplayAbility> QueuedPower;
	bool bResting = false;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CycleTravelAction;
	UPROPERTY(Transient) TArray<TSubclassOf<UPWGameplayAbility>> TravelPowers;
	float TravelSpeed = 0.f;
	UPROPERTY(Transient) TObjectPtr<UInputAction> EnhanceAction;
	bool bEnhanceScreen = false;
	UPROPERTY(Transient) TObjectPtr<UInputAction> InfoAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NotorietyAction;
	bool bInfoScreen = false;
	UPROPERTY(Transient) TObjectPtr<UInputAction> AutoAttackAction;
	bool bAutoAttack = false;
	int32 EnhanceSelection = 0;
	/** Fraction of maximum health / endurance recovered per second while resting. */
	UPROPERTY(EditDefaultsOnly, Category = "Rest") float RestHealthPerSecond = 0.06f;
	UPROPERTY(EditDefaultsOnly, Category = "Rest") float RestEndurancePerSecond = 0.08f;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> InspirationActions;

	TWeakObjectPtr<APWCharacterBase> CurrentTarget;
	/** A target picked by key: the hero turns to it for a moment, and the view too when it was off screen. */
	void FaceNewTarget();
	double FaceTargetUntil = 0.0;
	bool bFaceWithView = false;

	/** Sprint is a toggle (Shift): faster on foot, slows endurance recovery while moving. */
	bool bSprinting = false;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float WalkSpeed = 600.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float SprintSpeed = 950.f;
	UPROPERTY(EditDefaultsOnly, Category = "Movement") float SprintEndurancePerSecond = 3.f;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NewHeroAction;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> PowerActions;
	UPROPERTY(Transient) TArray<TObjectPtr<UInputAction>> ChoiceActions;
};
