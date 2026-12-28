#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ArtilleryCameraManager.generated.h"

/**
 * Fixed-angle side camera. World X is right on screen.
 * When the player shoots, it leaves their tank and follows the shell until it lands.
 * While they are idle, it follows other tanks' shells too, and returns as soon as they do something.
 */
UCLASS()
class AArtilleryCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

protected:
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

	/** Distance from the gameplay plane. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 100, Units = "cm"))
	float Distance = 1600.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (Units = "cm"))
	float HeightOffset = 200.0f;

	/** How far the camera tilts down, so that craters and the tanks in them stay visible. 0 is a flat side view. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0, ClampMax = 80, Units = "deg"))
	float DownwardTilt = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 10, ClampMax = 120, Units = "deg"))
	float FieldOfView = 55.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0))
	float FollowSpeed = 5.0f;

	/** Used while following a shell. High, so that a fast fall does not leave the screen. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0))
	float ShotFollowSpeed = 15.0f;

	/** How long the player must do nothing before the camera follows other tanks' shells. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0, Units = "s"))
	float IdleTimeToWatchOthers = 1.5f;

private:
	/** The player's own shell if there is one. Otherwise, while they are idle, one other shell until it is gone. */
	const AActor* FindShotToFollow(float DeltaTime);

	/** Whether the player is driving, aiming or charging. */
	bool IsPlayerActing();

	TWeakObjectPtr<const AActor> WatchedShot;
	float IdleTime = 0.0f;
	float LastAimAngle = 0.0f;

	FVector FollowLocation = FVector::ZeroVector;
	bool bHasFollowLocation = false;
};
