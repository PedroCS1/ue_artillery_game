#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ArtilleryCameraManager.generated.h"

/**
 * Fixed-angle side camera. World X is right on screen.
 * It shows the same thing to everyone: the tank whose turn it is, then its shell once it shoots.
 * It stays on the impact until the next turn starts.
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

private:
	/** What the current turn is about: the acting tank or the shell in the air. Null between turns. */
	const AActor* FindSubject() const;

	/** Where the camera is heading. Kept between turns, so that it stays on the last impact. */
	FVector TargetLocation = FVector::ZeroVector;

	/** Where it has got to. */
	FVector FollowLocation = FVector::ZeroVector;
	bool bHasFollowLocation = false;
};
