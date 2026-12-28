#pragma once

#include "CoreMinimal.h"
#include "BotTypes.h"
#include "GameFramework/GameMode.h"
#include "ArtilleryGameMode.generated.h"

class AArtilleryPlayerState;
class AProjectileBase;
class ATankPawn;
enum class ETurnPhase : uint8;

/**
 * Server-side match rules. Win conditions will be added here.
 *
 * One tank plays at a time. Its turn ends when its time runs out or when it shoots. After a shot, the next turn
 * waits until the shell has hit something or destroyed itself, and then for NextTurnDelay.
 * Bots can be added at match start with the options ?EasyBots=1?MediumBots=1?HardBots=1.
 */
UCLASS()
class AArtilleryGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArtilleryGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Adds one bot. False if the match is full. In the host's console: AddBot Hard */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	bool AddBot(EBotDifficulty Difficulty);

	/** Fills every empty place with bots. In the host's console: FillWithBots Medium */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	void FillWithBots(EBotDifficulty Difficulty);

	const FBotSettings& GetBotSettings(EBotDifficulty Difficulty) const;

	float GetTurnDuration() const { return TurnDuration; }
	float GetNextTurnDelay() const { return NextTurnDelay; }

protected:
	virtual void HandleMatchHasStarted() override;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings EasyBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings MediumBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings HardBot;

	/** How many bots of each level join when the match starts. The match options replace these numbers. */
	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TMap<EBotDifficulty, int32> StartingBots;

	/** Most tanks in a match, players and bots together. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 2))
	int32 MaxTanks = 8;

	/** How long a player has to drive, aim and shoot. */
	UPROPERTY(EditDefaultsOnly, Category = "Turns", meta = (ClampMin = 1, Units = "s"))
	float TurnDuration = 25.0f;

	/** Pause between a shell hitting something, or destroying itself, and the next turn. */
	UPROPERTY(EditDefaultsOnly, Category = "Turns", meta = (ClampMin = 0, Units = "s"))
	float NextTurnDelay = 1.0f;

private:
	void StartNextTurn();
	void ScheduleNextTurn(float Delay);

	/** Stops the active tank from acting. Safe to call when no tank is active. */
	void EndTurn(ETurnPhase NextPhase);

	void HandleTurnTimeout();
	void HandleShotFired(AProjectileBase& Projectile);
	void HandleShotFinished();

	/** The active tank fell off the map or its player left. */
	UFUNCTION()
	void HandleActiveTankDestroyed(AActor* Tank);

	/** Teams alternate, and within a team whoever has waited longest is next. Null if nobody has a tank. */
	AArtilleryPlayerState* FindNextPlayer() const;

	/** The tank that can act now. Null once it has shot or run out of time. */
	TWeakObjectPtr<ATankPawn> ActiveTank;

	/** The turn's time limit, or the wait before the next turn. Never both at once. */
	FTimerHandle TurnTimer;

	int32 TurnNumber = 0;

	/** Puts a player or bot in the smaller team. */
	void AssignTeam(const AController& Controller);
};
