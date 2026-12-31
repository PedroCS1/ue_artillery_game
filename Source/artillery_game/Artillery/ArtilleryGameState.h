#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "MatchTypes.h"
#include "ArtilleryGameState.generated.h"

class ASceneController;
class UWindComponent;

UENUM(BlueprintType)
enum class ETurnPhase : uint8
{
	/** Between turns, or nobody can play. */
	Waiting,
	/** The player can drive, aim and shoot until the time runs out. */
	Acting,
	/** The player has shot and the shell is still in the air. */
	ShotFlying
};

USTRUCT(BlueprintType)
struct FTurnInfo
{
	GENERATED_BODY()

	/** Whose turn it is, or whose turn has just ended. */
	UPROPERTY(BlueprintReadOnly, Category = "Turn")
	TObjectPtr<APlayerState> Player;

	UPROPERTY(BlueprintReadOnly, Category = "Turn")
	ETurnPhase Phase = ETurnPhase::Waiting;

	/** Server time when the player's time runs out. Only used while they are acting. */
	UPROPERTY(BlueprintReadOnly, Category = "Turn")
	double EndTime = 0.0;

	/** One rotation, starting with the current player. Smaller teams can play more than once. */
	UPROPERTY()
	TArray<TObjectPtr<AArtilleryPlayerState>> Order;
};

/** Match state every player can see. */
UCLASS()
class AArtilleryGameState : public AGameState
{
	GENERATED_BODY()

public:
	AArtilleryGameState();

	/** Registered locally by the level when play starts. */
	TWeakObjectPtr<ASceneController> SceneController;

	UWindComponent* GetWind() const { return Wind; }

	const FTurnInfo& GetTurn() const { return Turn; }

	/** Server only. */
	void SetTurn(const FTurnInfo& NewTurn);

	const FMatchInfo& GetMatch() const { return Match; }

	/** Server only. */
	void SetMatch(const FMatchInfo& NewMatch);

	/** Players and bots of a team that are still in the match. */
	int32 CountPlayersLeft(ETeam Team) const;

	/** Seconds the current player has left to act. 0 outside of the acting phase. */
	UFUNCTION(BlueprintPure, Category = "Turn")
	float GetTurnTimeLeft() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind")
	TObjectPtr<UWindComponent> Wind;

private:
	UPROPERTY(Replicated)
	FTurnInfo Turn;

	UPROPERTY(Replicated)
	FMatchInfo Match;
};
