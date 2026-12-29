#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "ArtilleryCameraManager.generated.h"

/**
 * Fixed-angle side camera. World X is right on screen.
 * It shows the same thing to everyone: the tank whose turn it is, then its shell once it shoots.
 * It stays on the impact until the next turn starts.
 * The player can look at their own tank, drag the view and zoom. This only changes their own view.
 */
UCLASS()
class AArtilleryCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	/** Shows the player's own tank for as long as this is on. Wins over dragging. */
	void SetFocusingPlayer(bool bFocus);

	/** While this is on, only Drag moves the view. */
	void SetDragging(bool bDrag);

	/** Moves the view so that the point under the cursor stays under it. In viewport pixels. */
	void Drag(const FVector2D& From, const FVector2D& To);

	/** Positive zooms in. */
	void AddZoom(float Notches);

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

	/** Seconds to wait after releasing manual camera control before following the action again. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0, Units = "s"))
	float ReturnDelay = 2.0f;

	/** Used while following a shell. High, so that a fast fall does not leave the screen. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0))
	float ShotFollowSpeed = 15.0f;

	/** How much one wheel notch changes the distance. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 1.01))
	float ZoomStep = 1.15f;

	/** Multiplies the distance. Below 1 is closer. */
	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0.1))
	float MinZoom = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 1))
	float MaxZoom = 2.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Side Camera", meta = (ClampMin = 0))
	float ZoomSpeed = 10.0f;

private:
	/** What the current turn is about: the acting tank or the shell in the air. Null between turns. */
	const AActor* FindSubject() const;

	/**
	 * Where the camera is heading by default. Kept between turns, so that it stays on the last impact.
	 * Also kept up to date while the player looks elsewhere, so that the camera knows where to go back to.
	 */
	FVector TargetLocation = FVector::ZeroVector;

	/** Where it has got to. */
	FVector FollowLocation = FVector::ZeroVector;
	bool bHasFollowLocation = false;

	bool bFocusingPlayer = false;
	bool bDragging = false;

	/** Game time at which automatic camera following can resume. */
	double ResumeFollowTime = 0.0;

	float TargetZoom = 1.0f;
	float Zoom = 1.0f;
};
