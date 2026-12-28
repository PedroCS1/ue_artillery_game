#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

/** How much damage its owner can still take. Only the server changes it, and everyone sees it. */
UCLASS()
class UHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHealthComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server only. Returns the health that was actually lost. */
	float ApplyDamage(float Damage);

	/** Server only: back to full health. */
	void Restore();

	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }

	/** Health left, from 0 to 1. */
	float GetFraction() const { return Health / MaxHealth; }

	bool IsDead() const { return Health <= 0.0f; }

protected:
	virtual void InitializeComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Health", meta = (ClampMin = 1))
	float MaxHealth = 100.0f;

private:
	UPROPERTY(Replicated)
	float Health = 100.0f;
};
