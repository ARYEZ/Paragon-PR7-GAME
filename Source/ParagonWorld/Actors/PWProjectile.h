#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PWProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

/** Simple energy bolt. Damages the first hostile character it touches, dies on world hits. */
UCLASS()
class APWProjectile : public AActor
{
	GENERATED_BODY()

public:
	APWProjectile();

	/** With a HomingTarget the bolt steers to that character and only affects it (City of Heroes style: attacks go to the target). */
	/** Optional particle effects (see APWPowerVisual::SpawnEffect): a trail that follows the bolt and bursts where it lands. */
	void SetEffects(FName Trail, FName Impact, FName WorldHit);
	FName ImpactEffect;
	FName WorldHitEffect;

	/** Optional: whoever this hits is slowed. */
	float SlowFraction = 0.f;
	float SlowDuration = 0.f;
	/** Optional burn left on whoever the projectile hits. */
	float BurnPerSecond = 0.f;
	int32 BurnSeconds = 0;

	void InitProjectile(AActor* InSource, float InDamage, float Speed, const FVector& Direction, const FLinearColor& Color, AActor* InHomingTarget = nullptr);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void OnOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Visual;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<class UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	TWeakObjectPtr<AActor> Source;
	TWeakObjectPtr<AActor> HomingTarget;
	bool bHoming = false;
	float HomingSpeed = 0.f;
	float Damage = 0.f;
	bool bConsumed = false;
};
