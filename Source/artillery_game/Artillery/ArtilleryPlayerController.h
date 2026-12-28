#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ArtilleryPlayerController.generated.h"

class UInputMappingContext;

UCLASS()
class AArtilleryPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AArtilleryPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	/** Seconds until this player goes back to the menu after a match. */
	float GetTimeUntilMenu() const;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> TankMappingContext;

	/** How long the result of a match stays on screen. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 1, Units = "s"))
	float ResultTime = 10.0f;

private:
	/** 0 while the match is being played. */
	double MenuTime = 0.0;
	bool bLeaving = false;
};
