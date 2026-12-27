#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WeaponComponent.generated.h"

class AProjectileBase;

UENUM()
enum class EWeaponState : uint8
{
	Ready,
	Charging,
	/** The turn's shot has been taken. */
	Fired
};

DECLARE_MULTICAST_DELEGATE(FOnShotFinished);

/**
 * Hold to charge, release to fire. Each of the owning client and the server tracks its own state,
 * so the bar responds instantly and the server can still refuse shots that are out of order.
 */
UCLASS()
class UWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWeaponComponent();

	/** Owning client: starts filling the power bar. */
	void StartCharge();

	/** Owning client: fires with the power charged so far. */
	void ReleaseCharge();

	/** Allows another shot. Called on the server and the owning client when a turn starts. */
	void ResetForTurn();

	EWeaponState GetState() const { return State; }

	/** How full the power bar is, from 0 to 1. Stays at the fired power until the next turn. */
	float GetPower() const { return Power; }

	/** Server only: the shot has landed or left the map. */
	FOnShotFinished OnShotFinished;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TSubclassOf<AProjectileBase> ProjectileClass;

	/** Time to fill the power bar. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = 0.1, Units = "s"))
	float ChargeTime = 2.0f;

	/** Launch speed with an empty bar. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = 1, Units = "CentimetersPerSecond"))
	float MinLaunchSpeed = 300.0f;

	/** Launch speed with a full bar. */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon", meta = (ClampMin = 1, Units = "CentimetersPerSecond"))
	float MaxLaunchSpeed = 2500.0f;

private:
	UFUNCTION(Server, Reliable)
	void ServerStartCharge();

	UFUNCTION(Server, Reliable)
	void ServerFire(float FiredPower);

	void SpawnProjectile();

	EWeaponState State = EWeaponState::Ready;
	float Power = 0.0f;
};
