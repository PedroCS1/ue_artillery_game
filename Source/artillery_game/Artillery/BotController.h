#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "BallisticSolver.h"
#include "BotTypes.h"
#include "BotController.generated.h"

class ATankPawn;

/** Plays a tank through the same functions as a player. Exists only on the server. */
UCLASS()
class ABotController : public AAIController
{
	GENERATED_BODY()

public:
	ABotController();

	void SetSettings(const FBotSettings& NewSettings) { Settings = NewSettings; }

	virtual void Tick(float DeltaSeconds) override;

private:
	void BeginTurn();
	ATankPawn* FindClosestEnemy(const ATankPawn& Tank) const;

	/** Chooses this turn's shot. Returns false if the bot should drive closer first. */
	bool MakePlan(const ATankPawn& Tank, const ATankPawn& Target);

	FBotSettings Settings;

	/** The chosen shot, and what it was worked out for. */
	TOptional<FBallisticShot> Plan;
	FVector PlannedWind = FVector::ZeroVector;
	FVector PlannedTarget = FVector::ZeroVector;

	bool bTurnStarted = false;
	bool bWillMiss = false;
	int32 DriveStepsLeft = 0;
	double ThinkUntil = 0.0;
	double DriveUntil = 0.0;
};
