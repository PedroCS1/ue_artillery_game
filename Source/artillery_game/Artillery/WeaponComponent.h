#pragma once

#include "CoreMinimal.h"
#include "ProjectileBase.h"
#include "ArtilleryPlayerState.h"
#include "Components/ActorComponent.h"
#include "WeaponComponent.generated.h"

class USoundBase;

UENUM()
enum class EWeaponState : uint8
{
	Ready,
	Charging,
	/** The turn's shot has been taken, or it is not this tank's turn. */
	Locked
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnShotFired, AProjectileBase&, FOnProjectileFinished*);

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

	/** Owning client: starts filling the power bar. It fires by itself on reaching the given power. */
	void StartCharge(float FireAtPower = 1.0f);

	/** Owning client: fires with the power charged so far. */
	void ReleaseCharge();

	/** Allows another shot. Called on the server and the owning client when a turn starts. */
	void ResetForTurn();

	/** Prevents shooting until the next turn and cancels a charge. Called on the server and the owning client when a turn ends. */
	void Lock();

	EWeaponState GetState() const { return State; }

	/** How full the power bar is, from 0 to 1. Stays at the fired power until the tank's next turn. */
	float GetPower() const { return Power; }

	float GetChargeTime() const { return ChargeTime; }

	/** Launch speed for a power from 0 to 1. */
	float GetLaunchSpeed(float AtPower) const { return FMath::Lerp(MinLaunchSpeed, MaxLaunchSpeed, AtPower); }

	/** Power for a launch speed. Outside 0 to 1 if the weapon cannot reach that speed. */
	float GetPowerForSpeed(float Speed) const { return (Speed - MinLaunchSpeed) / (MaxLaunchSpeed - MinLaunchSpeed); }

	float GetShellRadius() const;
	float GetShellGravityScale() const;

	void ToggleDual() { ToggleItem(EShotItem::Dual); }
	void ToggleSpade() { ToggleItem(EShotItem::Spade); }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void ToggleItem(EShotItem Item);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	EShotItem GetSelectedItem() const { return SelectedItem; }

	/** The second completion event is present only when a follow-up is queued. */
	FOnShotFired OnShotFired;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ShotSound;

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

	UPROPERTY(EditDefaultsOnly, Category = "Inventory", meta = (ClampMin = "1.0"))
	float SpadeAreaMultiplier = 5.0f;

	/** Relative to this tank's normal crater depth, independent of footprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory", meta = (ClampMin = "1.0"))
	float SpadeDepthMultiplier = 5.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory", meta = (ClampMin = "0.05", ClampMax = "1.0", Units = "s"))
	float DualShotInterval = 0.25f;

private:
	UFUNCTION(Server, Reliable)
	void ServerStartCharge();

	UFUNCTION(Server, Reliable)
	void ServerFire(float FiredPower, EShotItem RequestedItem);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayShotSound(FVector_NetQuantize Location);

	EShotItem SelectedItem = EShotItem::None;

	EWeaponState State = EWeaponState::Locked;
	float Power = 0.0f;
	float ChargeLimit = 1.0f;
};
