#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ArtilleryCameraManager.generated.h"

/** Fixed-angle side camera that smoothly follows the player's shot, or the view target when there is none. World X is right on screen. */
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

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 10, ClampMax = 120, Units = "deg"))
	float FieldOfView = 55.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0))
	float FollowSpeed = 5.0f;

private:
	/** The shell this player fired, while it exists. */
	const AActor* FindOwnShot() const;

	FVector FollowLocation = FVector::ZeroVector;
	bool bHasFollowLocation = false;
};
