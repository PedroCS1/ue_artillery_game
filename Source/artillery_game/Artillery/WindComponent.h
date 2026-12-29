#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WindComponent.generated.h"

/**
 * The server can pick a new direction and strength only at turn start.
 * World axes: +X is right on screen, +Z is up, and +Y is towards the camera.
 */
UCLASS()
class UWindComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWindComponent();

	/** Constant acceleration on shells, in cm/s². Compare with gravity, which is 980. */
	UFUNCTION(BlueprintPure, Category = "Wind")
	FVector GetWind() const { return Wind; }

	/** Wind strength from 0 (calm) to 1 (strongest). */
	float GetStrengthFraction() const { return Wind.Size() / MaxStrength; }

	/** Server only. Pick the initial wind or roll once to change it on later turns. */
	void UpdateWindForTurn();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** Strongest possible wind, in cm/s². */
	UPROPERTY(EditDefaultsOnly, Category = "Wind", meta = (ClampMin = 1))
	float MaxStrength = 400.0f;

	/** Percentage chance of new wind at each turn start after the first. */
	UPROPERTY(EditDefaultsOnly, Category = "Wind", meta = (ClampMin = 0, ClampMax = 100))
	int32 ChangeChancePercent = 30;

	/** Lets the wind also blow towards and away from the camera. Shells then leave the side-view plane. */
	UPROPERTY(EditDefaultsOnly, Category = "Wind")
	bool bAllowDepthWind = false;

private:
	void SetWind(const FVector& NewWind);

	UFUNCTION()
	void OnRep_Wind();

	UPROPERTY(EditDefaultsOnly, Category = "Wind")
	TObjectPtr<class USoundBase> WindChangeSound;

	UPROPERTY(ReplicatedUsing = OnRep_Wind)
	FVector Wind = FVector::ZeroVector;

	bool bHasInitialWind = false;
};
