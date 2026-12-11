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

	void InitProjectile(AActor* InSource, float InDamage, float Speed, const FVector& Direction, const FLinearColor& Color);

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
	float Damage = 0.f;
	bool bConsumed = false;
};
