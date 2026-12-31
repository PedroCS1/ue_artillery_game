#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ArtilleryPlayerController.generated.h"

class AArtilleryCameraManager;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS()
class AArtilleryPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AArtilleryPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	/** Seconds until this player goes back to the menu after a match. */
	float GetTimeUntilMenu() const;

	UFUNCTION()
	void ToggleTerrainView();
	bool IsTerrainCutaway() const { return bTerrainCutaway; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> TankMappingContext;

	/** Shows the player's own tank while held. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraFocusAction;

	/** Moves the view with the mouse while held. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraDragAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CameraZoomAction;

	/** How long the result of a match stays on screen. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1, Units = "s"))
	float ResultTime = 10.0f;

private:
	bool bTerrainCutaway = false;

	/** Only entries this controller added to HiddenActors for the cutaway. */
	TArray<TWeakObjectPtr<AActor>> CutawayHiddenActors;

	void OnFocusPressed();
	void OnFocusReleased();
	void OnDragStarted();
	void OnDragged();
	void OnDragEnded();
	void OnZoom(const FInputActionValue& Value);

	AArtilleryCameraManager* GetSideCamera() const;

	/** Where the cursor was when the view last moved, in viewport pixels. */
	FVector2D DragPosition = FVector2D::ZeroVector;

	/** 0 while the match is being played. */
	double MenuTime = 0.0;
	bool bLeaving = false;
};
