#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProjectileBase.generated.h"

class UAudioComponent;
class UParticleSystem;
class UParticleSystemComponent;
class UShellMovementComponent;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;
struct FVehicleStats;

DECLARE_MULTICAST_DELEGATE(FOnProjectileFinished);

/**
 * Everything that decides a shell's path, so every client flies exactly the server's one.
 * Wind is fixed at launch: a change while the shell is in the air does not affect it.
 */
USTRUCT()
struct FProjectileLaunch
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY()
	FVector Wind = FVector::ZeroVector;

	/** Follow the same arc without colliding with the newly excavated ground. */
	UPROPERTY()
	bool bFollowUp = false;
};

/**
 * A shell. The server decides what it hits. Clients fly their own copy from the same launch,
 * then wait for the server's impact point.
 */
UCLASS()
class AProjectileBase : public AActor
{
	GENERATED_BODY()

public:
	AProjectileBase();

	/** Server only. Call between deferred spawn and FinishSpawning. */
	void Launch(const FProjectileLaunch& NewLaunch);

	/** Server only: makes this shell as strong as the vehicle that fires it. Call once, before FinishSpawning. */
	void ApplyStats(const FVehicleStats& Stats, float RadiusScale = 1.0f, float DepthScale = 1.0f);

	/** Queue a real second launch and return its completion event for turn tracking. */
	FOnProjectileFinished& QueueFollowUp(const FTransform& Muzzle, float Interval, FSimpleDelegate PlaySound);

	/** Server only. Fires once: when the shell hits something, or when it is removed without a hit, by MaxFlightTime or by leaving the map. */
	FOnProjectileFinished OnFinished;

	/** Server only. What the shell hit, or null while it flies. */
	AActor* GetHitActor() const { return HitActor.Get(); }

	/** Damage to a tank whose nearest side is this far from the center of the explosion. Nothing from BlastRadius on. */
	float GetDamageAt(float Distance) const;

	float GetMaxDamage() const { return MaxDamage; }
	float GetCraterRadius() const { return CraterRadius; }
	float GetCraterDepth() const { return CraterDepth; }

	bool HasImpacted() const { return bHasImpacted; }

	float GetRadius() const;
	float GetGravityScale() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UShellMovementComponent> Movement;

	/** Runs while the shell flies. The particles already in the air fade out after the impact. */
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UParticleSystemComponent> Trail;

	/** Plays while the shell flies. */
	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UAudioComponent> FlightSound;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TObjectPtr<UParticleSystem> ImpactEffect;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TObjectPtr<USoundBase> ImpactSound;

	/** Damage at the center of the explosion. A direct hit does slightly less, because the shell explodes just outside the tank. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 0))
	float MaxDamage = 40.0f;

	/** Tanks closer than this are hurt, the shooter and their team included. The damage fades evenly with distance. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 1, Units = "cm"))
	float BlastRadius = 250.0f;

	/** Distance from the middle of the crater to its rim. The rim is uneven, so this is the average. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 0, Units = "cm"))
	float CraterRadius = 130.0f;

	/** How deep the crater is in the middle. The deeper it is for its radius, the steeper its walls, and tanks get stuck in steep craters. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 0, Units = "cm"))
	float CraterDepth = 45.0f;

	/** How long the impact stays in view before the shell is removed. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 0.1, Units = "s"))
	float ImpactViewTime = 1.0f;

	/** The shell destroys itself after this long without hitting anything. The next turn waits for it. */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = 1, Units = "s"))
	float MaxFlightTime = 20.0f;

private:
	UFUNCTION()
	void HandleStop(const FHitResult& Hit);

	UFUNCTION()
	void OnRep_LaunchState();

	void ApplyLaunch();

	/** Server only. */
	void DamageTanks();

	UFUNCTION()
	void OnRep_Impact();

	UPROPERTY(ReplicatedUsing = OnRep_LaunchState)
	FProjectileLaunch LaunchState;

	UPROPERTY(Replicated)
	FVector ImpactLocation = FVector::ZeroVector;

	UPROPERTY(ReplicatedUsing = OnRep_Impact)
	bool bHasImpacted = false;

	TWeakObjectPtr<AActor> HitActor;

	/** Server only. Kept because the shooter's tank may be gone before the shell lands. */
	TWeakObjectPtr<AController> Shooter;

	void FinishFollowUp(const FHitResult* Hit);
	TSharedPtr<struct FDualFollowUp> FollowUp;

	FTimerHandle FlightTimer;
};
