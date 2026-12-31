#pragma once

#include "CoreMinimal.h"
#include "ProjectileBase.h"
#include "BotTypes.h"
#include "GameFramework/GameMode.h"
#include "MatchTypes.h"
#include "ArtilleryGameMode.generated.h"

class AArtilleryPlayerState;
class ATankPawn;
enum class ETurnPhase : uint8;

/**
 * Server-side match rules: turns, scores and who wins. See EMatchMode for the two modes.
 * They can be chosen with the options ?Mode=Deathmatch and ?Mode=Score?Rounds=10.
 *
 * One tank plays at a time. Its turn ends when its time runs out or when it shoots. After a shot, the next turn
 * waits until the shell has hit something or destroyed itself, and then for NextTurnDelay.
 * Bots can be added at match start with the options ?EasyBots=1?MediumBots=1?HardBots=1.
 * A room chooses their teams as well, with ?RedBots=Easy,Hard?BlueBots=Medium. The other bot options are then ignored.
 * A bot's vehicle can follow its level, as in Hard-2. The number is its place in the room settings, from 0.
 */
UCLASS()
class AArtilleryGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArtilleryGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;

	/** Server only: changes the rules and starts counting again. A Score match with 0 rounds never ends. */
	void SetRules(EMatchMode NewMode, int32 NewRounds);

	/** A tank is about to be destroyed. Killer is null if nobody else had a part in it. */
	void HandleTankDeath(const ATankPawn& Tank, const AController* Killer);

	/** Adds one bot. False if the match is full. In the host's console: AddBot Hard */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	bool AddBot(EBotDifficulty Difficulty);

	/** The same, in a vehicle from the room settings, counted from 0. In the host's console: AddBotInVehicle Hard 2 */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	bool AddBotInVehicle(EBotDifficulty Difficulty, int32 VehicleIndex);

	/** Fills every empty place with bots. In the host's console: FillWithBots Medium */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	void FillWithBots(EBotDifficulty Difficulty);

	const FBotSettings& GetBotSettings(EBotDifficulty Difficulty) const;

	float GetTurnDuration() const { return TurnDuration; }
	float GetNextTurnDelay() const { return NextTurnDelay; }

protected:
	virtual void HandleMatchHasStarted() override;

	/** Waits until everyone who comes from the lobby has loaded the map. */
	virtual bool ReadyToStartMatch_Implementation() override;

	/** The vehicle chosen in the lobby, if there was one. */
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings EasyBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings MediumBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings HardBot;

	/** How many bots of each level join when the match starts. The match options replace these numbers. */
	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TMap<EBotDifficulty, int32> StartingBots;

	UPROPERTY(EditDefaultsOnly, Category = "Match")
	EMatchMode Mode = EMatchMode::Score;

	/** Length of a Score match. 0 for no end. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 0))
	int32 Rounds = 10;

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

	/** Ends the match if its mode says so. */
	bool TryEndMatch();

	/** In a Deathmatch, one team has nobody left. */
	bool IsTeamOut() const;

	/** Turns in a round: the same number for both teams, enough for everyone in the larger one. */
	int32 GetTurnsPerRound() const;

	/** Whether to keep waiting for tanks that may be falling off the map. */
	bool ShouldWaitForFalls() const;

	/** Stops the active tank from acting. Safe to call when no tank is active. */
	void EndTurn(ETurnPhase NextPhase);

	void HandleTurnTimeout();
	int32 PendingShells = 0;
	void HandleShotFired(AProjectileBase& First, FOnProjectileFinished* FollowUp);
	void HandleShotFinished();

	/** The active tank fell off the map or its player left. */
	UFUNCTION()
	void HandleActiveTankDestroyed(AActor* Tank);

	/** The same selection rules drive the actual next turn and the HUD preview. */
	TArray<TObjectPtr<AArtilleryPlayerState>> BuildTurnOrder(bool bIncludeCurrent,
		const AController* Leaving = nullptr, AArtilleryPlayerState** OutSkipped = nullptr) const;
	void RefreshTurnOrder(const AController* Leaving = nullptr);

	/** The tank that can act now. Null once it has shot or run out of time. */
	TWeakObjectPtr<ATankPawn> ActiveTank;

	/** The turn's time limit, or the wait before the next turn. Never both at once. */
	FTimerHandle TurnTimer;

	int32 TurnNumber = 0;
	int32 TurnsThisRound = 0;

	/** When to stop waiting for falling tanks. */
	double FallWaitEnd = 0.0;

	/** Somebody can only win once there has been somebody to play against. */
	bool bHadBothTeams = false;

	ETeam GetSmallerTeam() const;

	/** False if the match is full. An unknown vehicle becomes the default one. */
	bool SpawnBot(EBotDifficulty Difficulty, ETeam Team, int32 VehicleIndex = INDEX_NONE);
	void SpawnRoomBots(const FString& Option, ETeam Team);
};
