#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WindComponent.generated.h"

/**
 * The world's wind. The server picks a new direction and strength at random intervals.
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

	/** Server only: seconds until the wind changes by itself. */
	float GetTimeUntilChange() const;

	/** Server only. Removes the depth part if depth wind is off, and limits the strength. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Wind")
	void SetWind(const FVector& NewWind);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** Strongest possible wind, in cm/s². */
	UPROPERTY(EditDefaultsOnly, Category = "Wind", meta = (ClampMin = 1))
	float MaxStrength = 400.0f;

	/** Shortest and longest time between changes, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Wind", meta = (ClampMin = 1))
	FVector2D ChangeInterval = FVector2D(15.0, 30.0);

	/** Lets the wind also blow towards and away from the camera. Shells then leave the side-view plane. */
	UPROPERTY(EditDefaultsOnly, Category = "Wind")
	bool bAllowDepthWind = false;

private:
	void ChangeWind();

	UPROPERTY(Replicated)
	FVector Wind = FVector::ZeroVector;

	FTimerHandle ChangeTimer;
};
